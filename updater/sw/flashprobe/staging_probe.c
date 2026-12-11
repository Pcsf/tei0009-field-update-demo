#include "staging_probe.h"

#include <stdio.h>
#include <string.h>

#include "staging_flash.h"

#define GUARD_SECTOR 0x00ffe000u
#define TEST_SECTOR  0x00fff000u
#define GUARD_ADDR   0x00ffeff0u
#define TEST_ADDR    0x00fff000u

static const unsigned char guard_pattern[16] = {
    0x47u, 0x55u, 0x41u, 0x52u, 0x44u, 0x2du, 0x49u, 0x53u,
    0x32u, 0x35u, 0x2du, 0x34u, 0x4bu, 0x00u, 0xa5u, 0x5au
};

static const unsigned char test_pattern[32] = {
    0x53u, 0x54u, 0x41u, 0x47u, 0x49u, 0x4eu, 0x47u, 0x2du,
    0x50u, 0x41u, 0x47u, 0x45u, 0x2du, 0x50u, 0x52u, 0x4fu,
    0x47u, 0x52u, 0x41u, 0x4du, 0x2du, 0x52u, 0x45u, 0x41u,
    0x44u, 0x42u, 0x41u, 0x43u, 0x4bu, 0xa5u, 0x5au, 0x00u
};

static int erased(const unsigned char *buf, unsigned int length)
{
    unsigned int i;

    for (i = 0u; i < length; i++) {
        if (buf[i] != 0xffu) {
            return 0;
        }
    }
    return 1;
}

static int fail(const char *operation, staging_flash_result_t result)
{
    printf("staging probe: %s failed: %s\n", operation,
           staging_flash_result_string(result));
    return -1;
}

int staging_probe_run(void)
{
    unsigned char id[3] = {0u, 0u, 0u};
    unsigned char back[sizeof(test_pattern)];
    staging_flash_result_t result;

    result = staging_flash_init(id);
    printf("staging flash: JEDEC %02x:%02x:%02x, %s\n",
           id[0], id[1], id[2], staging_flash_result_string(result));
    if (result != STAGING_FLASH_OK) {
        return -1;
    }

    /* The last two sectors are non-bootable scratch. First establish known
       programmed bytes on each side of the boundary. */
    result = staging_flash_erase(GUARD_SECTOR, 2u * STAGING_FLASH_SECTOR_BYTES);
    if (result != STAGING_FLASH_OK) {
        return fail("initial erase", result);
    }
    result = staging_flash_program(GUARD_ADDR, guard_pattern,
                                   sizeof(guard_pattern));
    if (result != STAGING_FLASH_OK) {
        return fail("guard program", result);
    }
    result = staging_flash_program(TEST_ADDR, test_pattern,
                                   sizeof(test_pattern));
    if (result != STAGING_FLASH_OK) {
        return fail("test program", result);
    }

    result = staging_flash_read(GUARD_ADDR, back, sizeof(guard_pattern));
    if (result != STAGING_FLASH_OK ||
        memcmp(back, guard_pattern, sizeof(guard_pattern)) != 0) {
        return fail("guard read-back", result);
    }
    result = staging_flash_read(TEST_ADDR, back, sizeof(test_pattern));
    if (result != STAGING_FLASH_OK ||
        memcmp(back, test_pattern, sizeof(test_pattern)) != 0) {
        return fail("test read-back", result);
    }

    /* Erasing 0xFFF000 must erase that 4 KiB sector and no byte below it. */
    result = staging_flash_erase(TEST_SECTOR, STAGING_FLASH_SECTOR_BYTES);
    if (result != STAGING_FLASH_OK) {
        return fail("boundary erase", result);
    }
    result = staging_flash_read(GUARD_ADDR, back, sizeof(guard_pattern));
    if (result != STAGING_FLASH_OK ||
        memcmp(back, guard_pattern, sizeof(guard_pattern)) != 0) {
        return fail("lower-sector guard", result);
    }
    result = staging_flash_read(TEST_ADDR, back, sizeof(test_pattern));
    if (result != STAGING_FLASH_OK || !erased(back, sizeof(test_pattern))) {
        return fail("erased-sector read-back", result);
    }

    result = staging_flash_program(TEST_ADDR, test_pattern,
                                   sizeof(test_pattern));
    if (result != STAGING_FLASH_OK) {
        return fail("final program", result);
    }
    result = staging_flash_read(TEST_ADDR, back, sizeof(test_pattern));
    if (result != STAGING_FLASH_OK ||
        memcmp(back, test_pattern, sizeof(test_pattern)) != 0) {
        return fail("final read-back", result);
    }

    printf("staging probe: 4 KiB erase boundary and page program verified; "
           "erase attempts %u, program attempts %u\n",
           staging_flash_erase_attempts(),
           staging_flash_program_attempts());
    return 0;
}
