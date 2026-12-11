/* SHA-256 (FIPS 180-4). Streaming, because the updater never has a whole
   image in memory: it arrives in 512-byte network blocks and is re-read from
   flash in chunks. No allocation; the context is the caller's to place. */

#ifndef SHA256_H
#define SHA256_H

#include <stdint.h>

#define SHA256_DIGEST_LEN  32U   /* bytes, big-endian, as sha256sum prints */
#define SHA256_BLOCK_LEN   64U   /* the compression function's block size  */
#define SHA256_HEX_LEN     65U   /* 64 hex digits plus the NUL             */

/* Opaque by convention, declared here only so a caller can allocate one.
   bitlen counts BITS and must stay 64-bit: a 32-bit counter wraps at 512 MiB,
   which nothing here would reach and so nothing here would catch. */
typedef struct {
	uint32_t state[8];                 /* H0..H7                                  */
	uint64_t bitlen;                   /* total message length in bits            */
	uint8_t  buf[SHA256_BLOCK_LEN];    /* partial block carried between updates   */
	uint32_t buflen;                   /* bytes currently in buf                  */
} sha256_ctx_t;

/* Reset the context to the FIPS 180-4 initial hash value. */
void sha256_init(sha256_ctx_t *ctx);

/* The digest does not depend on how the caller divides the data.
   `data` may be unaligned: flash read-back buffers are not guaranteed aligned. */
void sha256_update(sha256_ctx_t *ctx, const void *data, uint32_t len);

/* The context is dead afterwards; sha256_init() to reuse it. */
void sha256_final(sha256_ctx_t *ctx, uint8_t digest[SHA256_DIGEST_LEN]);

/* One-shot, for callers that do have the message contiguous. */
void sha256(const void *data, uint32_t len, uint8_t digest[SHA256_DIGEST_LEN]);

/* 64 lowercase hex digits plus NUL — byte for byte what `sha256sum` prints. */
void sha256_hex(const uint8_t digest[SHA256_DIGEST_LEN], char out[SHA256_HEX_LEN]);

#endif /* SHA256_H */
