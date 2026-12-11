#ifndef TEI0009_FLASH_ENCODING_H
#define TEI0009_FLASH_ENCODING_H

/* Remote-update RPD bytes are in serial-wire bit order. ASMI's byte interface
   presents the opposite order within each byte. Staging stores network bytes
   unchanged; only the EPCQ application-image boundary uses this transform. */
static inline unsigned char flash_encoding_reverse(unsigned char value)
{
    value = (unsigned char)(((value & 0x55u) << 1) |
                            ((value >> 1) & 0x55u));
    value = (unsigned char)(((value & 0x33u) << 2) |
                            ((value >> 2) & 0x33u));
    return (unsigned char)((value << 4) | (value >> 4));
}

#endif
