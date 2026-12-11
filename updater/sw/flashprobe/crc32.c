#include "crc32.h"

/* Bitwise rather than table-driven: the table is a kilobyte of the sixty-four
   this program shares with everything else. */
unsigned int crc32_start(void)
{
    return 0xFFFFFFFFu;
}

unsigned int crc32_feed(unsigned int crc, const unsigned char *p, unsigned int n)
{
    unsigned int i;
    unsigned int b;

    for (i = 0; i < n; i++) {
        crc ^= p[i];
        for (b = 0; b < 8u; b++) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return crc;
}

unsigned int crc32_finish(unsigned int crc)
{
    return ~crc;
}
