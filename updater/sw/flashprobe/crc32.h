#ifndef CRC32_H
#define CRC32_H

/* CRC-32/IEEE, the one gzip and zip use, so a host can produce the same value
   with tools it already has. */
unsigned int crc32_start(void);
unsigned int crc32_feed(unsigned int crc, const unsigned char *p, unsigned int n);
unsigned int crc32_finish(unsigned int crc);

#endif
