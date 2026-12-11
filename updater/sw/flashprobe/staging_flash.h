#ifndef TEI0009_STAGING_FLASH_H
#define TEI0009_STAGING_FLASH_H

#define STAGING_FLASH_BYTES        0x01000000u
#define STAGING_FLASH_PAGE_BYTES   256u
#define STAGING_FLASH_SECTOR_BYTES 4096u
#define STAGING_FLASH_BLOCK_BYTES  65536u

typedef enum {
    STAGING_FLASH_OK = 0,
    STAGING_FLASH_ERR_ARGUMENT,
    STAGING_FLASH_ERR_SPI_TIMEOUT,
    STAGING_FLASH_ERR_DEVICE_TIMEOUT,
    STAGING_FLASH_ERR_ID,
    STAGING_FLASH_ERR_WRITE_ENABLE
} staging_flash_result_t;

staging_flash_result_t staging_flash_init(unsigned char id[3]);
staging_flash_result_t staging_flash_read(unsigned int addr,
                                          unsigned char *buf,
                                          unsigned int length);
staging_flash_result_t staging_flash_erase(unsigned int addr,
                                           unsigned int length);
staging_flash_result_t staging_flash_program(unsigned int addr,
                                             const unsigned char *buf,
                                             unsigned int length);
const char *staging_flash_result_string(staging_flash_result_t result);

unsigned int staging_flash_erase_attempts(void);
unsigned int staging_flash_program_attempts(void);

#endif
