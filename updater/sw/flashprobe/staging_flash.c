#include "staging_flash.h"

#include <stdint.h>

#include "altera_avalon_spi_regs.h"
#include "intel_niosv.h"
#include "system.h"

#define CMD_READ_ID       0x9fu
#define CMD_READ_STATUS   0x05u
#define CMD_WRITE_ENABLE  0x06u
#define CMD_READ           0x03u
#define CMD_PAGE_PROGRAM   0x02u
#define CMD_ERASE_SECTOR   0x20u
#define CMD_ERASE_BLOCK    0xd8u

#define STATUS_BUSY        0x01u
#define STATUS_WEL         0x02u

#define SPI_ERROR_MASK (ALTERA_AVALON_SPI_STATUS_ROE_MSK | \
                        ALTERA_AVALON_SPI_STATUS_TOE_MSK)
#define SPI_TRANSACTION_TIMEOUT_CYCLES (ALT_CPU_CPU_FREQ / 10u)
#define PROGRAM_TIMEOUT_CYCLES         (ALT_CPU_CPU_FREQ / 5u)
#define SECTOR_TIMEOUT_CYCLES          (ALT_CPU_CPU_FREQ * 2u)
#define BLOCK_TIMEOUT_CYCLES           (ALT_CPU_CPU_FREQ * 5u)

static unsigned int erase_attempt_count;
static unsigned int program_attempt_count;

static int elapsed(uint64_t start, uint64_t limit)
{
    return (alt_niosv_mtime_get() - start) >= limit;
}

/* One outstanding byte prevents RX overrun and gives every wait a deadline.
   Chip select remains asserted across command, address and returned bytes. */
static staging_flash_result_t spi_transaction(const unsigned char *prefix,
                                               unsigned int prefix_length,
                                               unsigned char *read_data,
                                               unsigned int read_length)
{
    unsigned int total = prefix_length + read_length;
    unsigned int i;
    uint64_t start = alt_niosv_mtime_get();
    staging_flash_result_t result = STAGING_FLASH_OK;

    IOWR_ALTERA_AVALON_SPI_CONTROL(STAGING_SPI_BASE, 0u);
    while (IORD_ALTERA_AVALON_SPI_STATUS(STAGING_SPI_BASE) &
           ALTERA_AVALON_SPI_STATUS_RRDY_MSK) {
        (void)IORD_ALTERA_AVALON_SPI_RXDATA(STAGING_SPI_BASE);
        if (elapsed(start, SPI_TRANSACTION_TIMEOUT_CYCLES)) {
            return STAGING_FLASH_ERR_SPI_TIMEOUT;
        }
    }
    IOWR_ALTERA_AVALON_SPI_STATUS(STAGING_SPI_BASE, 0u);
    IOWR_ALTERA_AVALON_SPI_SLAVE_SEL(STAGING_SPI_BASE, 1u);
    IOWR_ALTERA_AVALON_SPI_CONTROL(
        STAGING_SPI_BASE, ALTERA_AVALON_SPI_CONTROL_SSO_MSK);

    for (i = 0u; i < total; i++) {
        unsigned int status;
        unsigned int byte;

        do {
            status = IORD_ALTERA_AVALON_SPI_STATUS(STAGING_SPI_BASE);
            if (status & SPI_ERROR_MASK) {
                result = STAGING_FLASH_ERR_SPI_TIMEOUT;
                goto release;
            }
            if (elapsed(start, SPI_TRANSACTION_TIMEOUT_CYCLES)) {
                result = STAGING_FLASH_ERR_SPI_TIMEOUT;
                goto release;
            }
        } while ((status & ALTERA_AVALON_SPI_STATUS_TRDY_MSK) == 0u);

        byte = (i < prefix_length) ? prefix[i] : 0u;
        IOWR_ALTERA_AVALON_SPI_TXDATA(STAGING_SPI_BASE, byte);

        do {
            status = IORD_ALTERA_AVALON_SPI_STATUS(STAGING_SPI_BASE);
            if (status & SPI_ERROR_MASK) {
                result = STAGING_FLASH_ERR_SPI_TIMEOUT;
                goto release;
            }
            if (elapsed(start, SPI_TRANSACTION_TIMEOUT_CYCLES)) {
                result = STAGING_FLASH_ERR_SPI_TIMEOUT;
                goto release;
            }
        } while ((status & ALTERA_AVALON_SPI_STATUS_RRDY_MSK) == 0u);

        byte = IORD_ALTERA_AVALON_SPI_RXDATA(STAGING_SPI_BASE);
        if (i >= prefix_length) {
            read_data[i - prefix_length] = (unsigned char)byte;
        }
    }

    while ((IORD_ALTERA_AVALON_SPI_STATUS(STAGING_SPI_BASE) &
            ALTERA_AVALON_SPI_STATUS_TMT_MSK) == 0u) {
        if (elapsed(start, SPI_TRANSACTION_TIMEOUT_CYCLES)) {
            result = STAGING_FLASH_ERR_SPI_TIMEOUT;
            break;
        }
    }

release:
    IOWR_ALTERA_AVALON_SPI_CONTROL(STAGING_SPI_BASE, 0u);
    return result;
}

static staging_flash_result_t read_status(unsigned char *status)
{
    const unsigned char command = CMD_READ_STATUS;

    return spi_transaction(&command, 1u, status, 1u);
}

static staging_flash_result_t wait_ready(uint64_t timeout)
{
    uint64_t start = alt_niosv_mtime_get();

    for (;;) {
        unsigned char status;
        staging_flash_result_t result = read_status(&status);

        if (result != STAGING_FLASH_OK) {
            return result;
        }
        if ((status & STATUS_BUSY) == 0u) {
            return STAGING_FLASH_OK;
        }
        if (elapsed(start, timeout)) {
            return STAGING_FLASH_ERR_DEVICE_TIMEOUT;
        }
    }
}

static staging_flash_result_t write_enable(void)
{
    const unsigned char command = CMD_WRITE_ENABLE;
    unsigned char status;
    staging_flash_result_t result;

    result = spi_transaction(&command, 1u, 0, 0u);
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    result = read_status(&status);
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    return (status & STATUS_WEL) ? STAGING_FLASH_OK
                                 : STAGING_FLASH_ERR_WRITE_ENABLE;
}

static int range_valid(unsigned int addr, unsigned int length)
{
    return length <= STAGING_FLASH_BYTES &&
           addr <= STAGING_FLASH_BYTES - length;
}

staging_flash_result_t staging_flash_init(unsigned char id[3])
{
    const unsigned char command = CMD_READ_ID;
    staging_flash_result_t result;

    if (id == 0) {
        return STAGING_FLASH_ERR_ARGUMENT;
    }
    result = spi_transaction(&command, 1u, id, 3u);
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    if (id[0] != 0x9du || id[1] != 0x60u || id[2] != 0x18u) {
        return STAGING_FLASH_ERR_ID;
    }
    return wait_ready(PROGRAM_TIMEOUT_CYCLES);
}

staging_flash_result_t staging_flash_read(unsigned int addr,
                                          unsigned char *buf,
                                          unsigned int length)
{
    unsigned char prefix[4];

    if ((length != 0u && buf == 0) || !range_valid(addr, length)) {
        return STAGING_FLASH_ERR_ARGUMENT;
    }
    if (length == 0u) {
        return STAGING_FLASH_OK;
    }
    prefix[0] = CMD_READ;
    prefix[1] = (unsigned char)(addr >> 16);
    prefix[2] = (unsigned char)(addr >> 8);
    prefix[3] = (unsigned char)addr;
    return spi_transaction(prefix, sizeof(prefix), buf, length);
}

static staging_flash_result_t erase_one(unsigned int addr,
                                        unsigned char command,
                                        uint64_t timeout)
{
    unsigned char request[4];
    staging_flash_result_t result;

    erase_attempt_count++;
    result = write_enable();
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    request[0] = command;
    request[1] = (unsigned char)(addr >> 16);
    request[2] = (unsigned char)(addr >> 8);
    request[3] = (unsigned char)addr;
    result = spi_transaction(request, sizeof(request), 0, 0u);
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    return wait_ready(timeout);
}

staging_flash_result_t staging_flash_erase(unsigned int addr,
                                           unsigned int length)
{
    unsigned int span;

    if (length == 0u || (addr % STAGING_FLASH_SECTOR_BYTES) != 0u ||
        !range_valid(addr, length)) {
        return STAGING_FLASH_ERR_ARGUMENT;
    }
    span = (length + STAGING_FLASH_SECTOR_BYTES - 1u) &
           ~(STAGING_FLASH_SECTOR_BYTES - 1u);
    if (!range_valid(addr, span)) {
        return STAGING_FLASH_ERR_ARGUMENT;
    }

    while (span != 0u) {
        staging_flash_result_t result;

        if ((addr % STAGING_FLASH_BLOCK_BYTES) == 0u &&
            span >= STAGING_FLASH_BLOCK_BYTES) {
            result = erase_one(addr, CMD_ERASE_BLOCK, BLOCK_TIMEOUT_CYCLES);
            if (result != STAGING_FLASH_OK) {
                return result;
            }
            addr += STAGING_FLASH_BLOCK_BYTES;
            span -= STAGING_FLASH_BLOCK_BYTES;
        } else {
            result = erase_one(addr, CMD_ERASE_SECTOR, SECTOR_TIMEOUT_CYCLES);
            if (result != STAGING_FLASH_OK) {
                return result;
            }
            addr += STAGING_FLASH_SECTOR_BYTES;
            span -= STAGING_FLASH_SECTOR_BYTES;
        }
    }
    return STAGING_FLASH_OK;
}

static staging_flash_result_t program_page(unsigned int addr,
                                            const unsigned char *buf,
                                            unsigned int length)
{
    unsigned char request[4u + STAGING_FLASH_PAGE_BYTES];
    unsigned int i;
    staging_flash_result_t result;

    if (length == 0u || length > STAGING_FLASH_PAGE_BYTES ||
        (addr / STAGING_FLASH_PAGE_BYTES) !=
        ((addr + length - 1u) / STAGING_FLASH_PAGE_BYTES)) {
        return STAGING_FLASH_ERR_ARGUMENT;
    }
    program_attempt_count++;
    result = write_enable();
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    request[0] = CMD_PAGE_PROGRAM;
    request[1] = (unsigned char)(addr >> 16);
    request[2] = (unsigned char)(addr >> 8);
    request[3] = (unsigned char)addr;
    for (i = 0u; i < length; i++) {
        request[4u + i] = buf[i];
    }
    result = spi_transaction(request, 4u + length, 0, 0u);
    if (result != STAGING_FLASH_OK) {
        return result;
    }
    return wait_ready(PROGRAM_TIMEOUT_CYCLES);
}

staging_flash_result_t staging_flash_program(unsigned int addr,
                                             const unsigned char *buf,
                                             unsigned int length)
{
    if ((length != 0u && buf == 0) || !range_valid(addr, length)) {
        return STAGING_FLASH_ERR_ARGUMENT;
    }
    while (length != 0u) {
        unsigned int chunk = STAGING_FLASH_PAGE_BYTES -
                             (addr % STAGING_FLASH_PAGE_BYTES);
        staging_flash_result_t result;

        if (chunk > length) {
            chunk = length;
        }
        result = program_page(addr, buf, chunk);
        if (result != STAGING_FLASH_OK) {
            return result;
        }
        addr += chunk;
        buf += chunk;
        length -= chunk;
    }
    return STAGING_FLASH_OK;
}

const char *staging_flash_result_string(staging_flash_result_t result)
{
    switch (result) {
        case STAGING_FLASH_OK:                 return "ok";
        case STAGING_FLASH_ERR_ARGUMENT:       return "invalid range or alignment";
        case STAGING_FLASH_ERR_SPI_TIMEOUT:    return "SPI controller timeout";
        case STAGING_FLASH_ERR_DEVICE_TIMEOUT: return "flash operation timeout";
        case STAGING_FLASH_ERR_ID:             return "unexpected JEDEC identity";
        case STAGING_FLASH_ERR_WRITE_ENABLE:   return "write-enable was not accepted";
        default:                               return "unknown staging-flash error";
    }
}

unsigned int staging_flash_erase_attempts(void)
{
    return erase_attempt_count;
}

unsigned int staging_flash_program_attempts(void)
{
    return program_attempt_count;
}
