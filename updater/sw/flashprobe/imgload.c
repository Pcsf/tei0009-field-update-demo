#include <stdio.h>
#include "system.h"
#include "io.h"
#include "asmi.h"
#include "crc32.h"
#include "flash_encoding.h"
#include "imgload.h"

#define PAGE_BYTES   256u
#define ERASE_BYTES  65536u

/* Straight at the JTAG UART rather than through getchar(). Every layer between
   them — the C library's buffering, the file descriptor, the HAL driver —
   costs more per byte than the link does, and a whole configuration image
   passes through here. */
#define JTAG_UART_DATA   (JTAG_UART_BASE + 0u)
#define JTAG_UART_RVALID 0x00008000u

static unsigned int get_byte(void)
{
    volatile unsigned int back_off;
    unsigned int d;

    for (;;) {
        d = IORD_32DIRECT(JTAG_UART_DATA, 0);
        if (d & JTAG_UART_RVALID) {
            return d & 0xffu;
        }
        /* The core arbitrates between this port and the JTAG side, so polling
           it flat out is polling against the thing that fills it. */
        for (back_off = 0; back_off < 40u; back_off++) { }
    }
}

static unsigned int get_le32(void)
{
    unsigned int v = get_byte();

    v |= get_byte() << 8;
    v |= get_byte() << 16;
    v |= get_byte() << 24;
    return v;
}

static void put_hex8(unsigned int v)
{
    static const char digits[] = "0123456789abcdef";

    putchar(digits[(v >> 4) & 0xfu]);
    putchar(digits[v & 0xfu]);
}

static void put_hex32(unsigned int v)
{
    put_hex8(v >> 24);
    put_hex8(v >> 16);
    put_hex8(v >> 8);
    put_hex8(v);
}

/* The magic is hunted for rather than demanded, so that whatever the console
   carried before the transfer — a keystroke, the tail of a previous run — does
   not put every byte after it one place out. */
static void wait_for_magic(void)
{
    unsigned int window = 0u;

    for (;;) {
        window = (window << 8) | get_byte();
        if (window == 0x494D4731u) {   /* 'I','M','G','1' */
            return;
        }
    }
}

/* Reads and discards, to time the link on its own. Whatever this measures is
   the ceiling; anything the loader adds sits under it. */
void imgload_bench(unsigned int count)
{
    unsigned int i;

    puts("bench: send the header and the bytes");
    wait_for_magic();
    (void)get_le32();
    (void)get_le32();
    for (i = 0; i < count; i++) {
        (void)get_byte();
    }
    puts("bench: done");
}

int imgload_receive(unsigned int dest, unsigned int capacity)
{
    unsigned char page[PAGE_BYTES];
    unsigned int length;
    unsigned int want_crc;
    unsigned int got_crc;
    unsigned int back_crc;
    unsigned int done;
    unsigned int chunk;
    unsigned int i;

    puts("loader: waiting for an image");
    wait_for_magic();

    length   = get_le32();
    want_crc = get_le32();

    fputs("loader: length 0x", stdout);
    put_hex32(length);
    fputs(" crc 0x", stdout);
    put_hex32(want_crc);
    putchar('\n');

    if (length == 0u || length > capacity) {
        puts("loader: refused — the image does not fit the slot");
        return -1;
    }

    got_crc = crc32_start();
    done    = 0u;

    while (done < length) {
        chunk = length - done;
        if (chunk > PAGE_BYTES) {
            chunk = PAGE_BYTES;
        }
        for (i = 0; i < chunk; i++) {
            page[i] = (unsigned char)get_byte();
        }
        got_crc = crc32_feed(got_crc, page, chunk);
        for (i = 0; i < chunk; i++) {
            page[i] = flash_encoding_reverse(page[i]);
        }

        /* Erase lazily, as each unit is first reached: erasing the whole slot
           up front would spend the time before knowing the transfer works. */
        if (((dest + done) % ERASE_BYTES) == 0u) {
            if (asmi_erase(dest + done) != 0) {
                puts("loader: erase did not finish");
                return -1;
            }
        }
        if (asmi_write(dest + done, page, chunk) != 0) {
            puts("loader: write did not finish");
            return -1;
        }

        done += chunk;
        if ((done % ERASE_BYTES) == 0u) {
            fputs("loader: 0x", stdout);
            put_hex32(done);
            putchar('\n');
        }
    }

    got_crc = crc32_finish(got_crc);
    if (got_crc != want_crc) {
        fputs("loader: what arrived does not match its own checksum: 0x", stdout);
        put_hex32(got_crc);
        putchar('\n');
        return -1;
    }
    puts("loader: the transfer matches its checksum");

    /* Reading it back is a different claim from having written it: the write
       path reporting success says nothing about what the device holds. */
    back_crc = crc32_start();
    done     = 0u;
    while (done < length) {
        chunk = length - done;
        if (chunk > PAGE_BYTES) {
            chunk = PAGE_BYTES;
        }
        if (asmi_read(dest + done, page, chunk) != 0) {
            puts("loader: read back timed out");
            return -1;
        }
        for (i = 0; i < chunk; i++) {
            page[i] = flash_encoding_reverse(page[i]);
        }
        back_crc = crc32_feed(back_crc, page, chunk);
        done    += chunk;
    }
    back_crc = crc32_finish(back_crc);

    if (back_crc != want_crc) {
        fputs("loader: flash does not hold what was sent: 0x", stdout);
        put_hex32(back_crc);
        putchar('\n');
        return -1;
    }

    puts("loader: flash holds the image that was sent");
    return 0;
}
