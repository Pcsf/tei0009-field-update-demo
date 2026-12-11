#include <stdio.h>
#include <string.h>
#include "bootstate.h"

static unsigned char flash_record[16];
static unsigned int failures;
static unsigned int checks;

int asmi_read(unsigned int address, unsigned char *data, unsigned int length)
{
    (void)address;
    memcpy(data, flash_record, length);
    return 0;
}

int asmi_erase(unsigned int address)
{
    (void)address;
    memset(flash_record, 0xff, sizeof(flash_record));
    return 0;
}

int asmi_write(unsigned int address, const unsigned char *data,
               unsigned int length)
{
    (void)address;
    memcpy(flash_record, data, length);
    return 0;
}

static void expect_status(const char *name, boot_state_status_t expected)
{
    boot_state_t state;
    boot_state_status_t actual = bootstate_read(&state);

    checks++;
    if (actual != expected) {
        printf("FAIL %-30s expected %d, got %d\n", name, expected, actual);
        failures++;
    } else {
        printf("pass %-30s\n", name);
    }
}

int main(void)
{
    boot_state_t written = {
        BOOT_SLOT_APPLICATION, 2u, BOOT_REASON_NONE, 0x00020001u
    };
    boot_state_t readback;

    memset(flash_record, 0xff, sizeof(flash_record));
    expect_status("erased is absent", BOOT_STATE_ABSENT);

    checks++;
    if (bootstate_write(&written) != 0 ||
        bootstate_read(&readback) != BOOT_STATE_OK ||
        readback.slot != written.slot ||
        readback.attempts != written.attempts ||
        readback.reason != written.reason ||
        readback.installed_version != written.installed_version) {
        puts("FAIL current format round trip");
        failures++;
    } else {
        puts("pass current format round trip");
    }

    (void)bootstate_write_format(&written, 2u);
    expect_status("valid format 2 is older", BOOT_STATE_OLDER_FORMAT);

    (void)bootstate_write(&written);
    flash_record[0] ^= 1u;
    expect_status("damaged magic is corrupt", BOOT_STATE_CORRUPT);

    (void)bootstate_write(&written);
    flash_record[4] = 2u;
    expect_status("damaged format is corrupt", BOOT_STATE_CORRUPT);

    (void)bootstate_write_format(&written, 4u);
    expect_status("valid format 4 is future", BOOT_STATE_FUTURE_FORMAT);

    printf("%u/%u passed\n", checks - failures, checks);
    return failures != 0u;
}
