#include <stdio.h>

#include "asmi.h"
#include "crc32.h"
#include "bootstate.h"

#define BOOT_STATE_ADDR        0x1F0000u
#define BOOT_STATE_MAGIC       0x424F4F54u   /* 'B','O','O','T' */
#define BOOT_STATE_FORMAT      3u
#define OLD_RECORD_BYTES       12u
#define RECORD_BYTES           16u

#ifndef BOOTSTATE_PAUSE_AFTER_ERASE
#define BOOTSTATE_PAUSE_AFTER_ERASE 0
#endif

static unsigned int get_le32(const unsigned char *p)
{
    return (unsigned int)p[0]
         | ((unsigned int)p[1] << 8)
         | ((unsigned int)p[2] << 16)
         | ((unsigned int)p[3] << 24);
}

static void put_le32(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

static int is_erased(const unsigned char *p, unsigned int n)
{
    unsigned int i;

    for (i = 0; i < n; i++) {
        if (p[i] != 0xffu) {
            return 0;
        }
    }
    return 1;
}

static unsigned int record_crc(const unsigned char *rec, unsigned int n)
{
    return crc32_finish(crc32_feed(crc32_start(), rec, n));
}

boot_state_status_t bootstate_read(boot_state_t *out)
{
    unsigned char rec[RECORD_BYTES];

    if (asmi_read(BOOT_STATE_ADDR, rec, RECORD_BYTES) != 0) {
        return BOOT_STATE_UNREADABLE;
    }
    if (is_erased(rec, RECORD_BYTES)) {
        return BOOT_STATE_ABSENT;
    }
    if (get_le32(&rec[0]) != BOOT_STATE_MAGIC) {
        return BOOT_STATE_CORRUPT;
    }

    /* Formats 1 and 2 ended with their CRC at byte 8. Validate using their
       layout before naming them old; a damaged current record must not become
       a plausible migration merely because its format byte was corrupted. */
    if (rec[4] < BOOT_STATE_FORMAT) {
        if (get_le32(&rec[8]) != record_crc(rec, 8u)) {
            return BOOT_STATE_CORRUPT;
        }
        return BOOT_STATE_OLDER_FORMAT;
    }

    if (get_le32(&rec[12]) != record_crc(rec, 12u)) {
        return BOOT_STATE_CORRUPT;
    }
    if (rec[4] > BOOT_STATE_FORMAT) {
        return BOOT_STATE_FUTURE_FORMAT;
    }

    out->slot              = rec[5];
    out->attempts          = rec[6];
    out->reason            = rec[7];
    out->installed_version = get_le32(&rec[8]);
    return BOOT_STATE_OK;
}

int bootstate_write(const boot_state_t *in)
{
    return bootstate_write_format(in, BOOT_STATE_FORMAT);
}

int bootstate_write_format(const boot_state_t *in, unsigned int format)
{
    unsigned char rec[RECORD_BYTES];
    unsigned int bytes;

    put_le32(&rec[0], BOOT_STATE_MAGIC);
    rec[4] = (unsigned char)format;
    rec[5] = (unsigned char)in->slot;
    rec[6] = (unsigned char)in->attempts;
    rec[7] = (unsigned char)in->reason;

    if (format < BOOT_STATE_FORMAT) {
        put_le32(&rec[8], record_crc(rec, 8u));
        bytes = OLD_RECORD_BYTES;
    } else {
        put_le32(&rec[8], in->installed_version);
        put_le32(&rec[12], record_crc(rec, 12u));
        bytes = RECORD_BYTES;
    }

    if (asmi_erase(BOOT_STATE_ADDR) != 0) {
        return -1;
    }
#if BOOTSTATE_PAUSE_AFTER_ERASE
    puts("fault injection: boot-state sector erased before record program");
    for (;;) { }
#endif
    return asmi_write(BOOT_STATE_ADDR, rec, bytes);
}

const char *bootstate_describe(boot_state_status_t s)
{
    switch (s) {
        case BOOT_STATE_OK:            return "valid";
        case BOOT_STATE_ABSENT:        return "no record has ever been written";
        case BOOT_STATE_CORRUPT:       return "record is damaged";
        case BOOT_STATE_OLDER_FORMAT:  return "record is in a previous format";
        case BOOT_STATE_FUTURE_FORMAT: return "record was written by a newer format";
        default:                       return "record could not be read";
    }
}
