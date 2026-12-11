#ifndef IMGLOAD_H
#define IMGLOAD_H

/* Receives an image over the console and programs it into flash.
   Wire format, little-endian:

       'I' 'M' 'G' '1'   magic
       length            4 bytes, payload size
       crc32             4 bytes, CRC-32/IEEE over the payload
       payload           length bytes

   This is not the update pipeline. The pipeline stages a download on a device
   that plays no part in booting, verifies it there, and only then touches the
   configuration device; this writes straight into the destination and checks
   afterwards, because the staging device is not brought up yet. It is a way to
   put an image somewhere, not a way to install one safely. */

int imgload_receive(unsigned int dest, unsigned int capacity);

/* Receives and discards, so the link can be timed without the flash writes. */
void imgload_bench(unsigned int count);

#endif
