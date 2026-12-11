#include "verify_probe.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lwip/ip4_addr.h"
#include "asmi.h"
#include "image_verify.h"
#include "sha256.h"

#define SENTINEL_ADDRESS 0x100000u
#define SENTINEL_BYTES   16u

static int sentinel_read(uint8_t data[SENTINEL_BYTES])
{
    return asmi_read(SENTINEL_ADDRESS, data, SENTINEL_BYTES);
}

static int flash_untouched(const uint8_t before[SENTINEL_BYTES],
                           unsigned int erase_attempts,
                           unsigned int write_attempts)
{
    uint8_t after[SENTINEL_BYTES];

    return sentinel_read(after) == 0 &&
           memcmp(before, after, SENTINEL_BYTES) == 0 &&
           asmi_erase_attempts() == erase_attempts &&
           asmi_write_attempts() == write_attempts;
}

static int sha256_known_answer(void)
{
    static const uint8_t expected[SHA256_DIGEST_LEN] = {
        0xbau, 0x78u, 0x16u, 0xbfu, 0x8fu, 0x01u, 0xcfu, 0xeau,
        0x41u, 0x41u, 0x40u, 0xdeu, 0x5du, 0xaeu, 0x22u, 0x23u,
        0xb0u, 0x03u, 0x61u, 0xa3u, 0x96u, 0x17u, 0x7au, 0x9cu,
        0xb4u, 0x10u, 0xffu, 0x61u, 0xf2u, 0x00u, 0x15u, 0xadu
    };
    uint8_t digest[SHA256_DIGEST_LEN];

    sha256("abc", 3u, digest);
    return memcmp(digest, expected, sizeof(digest)) == 0;
}

int verify_probe_run(struct netif *netif, const manifest_t *manifest)
{
    static const uint8_t probe_digest[MANIFEST_DIGEST_BYTES] = {
        0x7au, 0x4au, 0x96u, 0x4bu, 0xe8u, 0xbdu, 0x54u, 0xf7u,
        0x36u, 0x0eu, 0x5au, 0x49u, 0xbdu, 0xdeu, 0xe8u, 0x6cu,
        0x2bu, 0x92u, 0xbeu, 0x4fu, 0xffu, 0xfeu, 0x85u, 0x79u,
        0xa5u, 0x8au, 0xbdu, 0xa3u, 0xf1u, 0x22u, 0xbeu, 0x6cu
    };
    ip_addr_t server;
    manifest_t injected;
    image_verify_result_t result;
    uint8_t sentinel[SENTINEL_BYTES];
    unsigned int erase_attempts;
    unsigned int write_attempts;

    if (netif == NULL || manifest == NULL || sentinel_read(sentinel) != 0) {
        return -1;
    }
    erase_attempts = asmi_erase_attempts();
    write_attempts = asmi_write_attempts();
    if (!flash_untouched(sentinel, erase_attempts, write_attempts)) {
        return -1;
    }
    if (!sha256_known_answer()) {
        puts("image verify: SHA-256 abc known-answer FAILED");
        return -1;
    }
    puts("image verify: SHA-256 abc known-answer passed");

    IP_ADDR4(&server, 192, 168, 1, 215);
    result = image_verify_tftp(netif, &server, "update.bin", manifest);
    if (result != IMAGE_VERIFY_OK) {
        printf("image verify: update.bin failed: %s\n",
               image_verify_result_str(result));
        return -1;
    }
    if (!flash_untouched(sentinel, erase_attempts, write_attempts)) {
        puts("image verify: EPCQ sentinel changed during successful verification");
        return -1;
    }
    printf("image verify: update.bin verified, %lu bytes, flash untouched\n",
           (unsigned long)manifest->length);

    injected.length = 768u;
    injected.version = 0u;
    memcpy(injected.digest, probe_digest, sizeof(injected.digest));
    injected.digest[0] ^= 1u;
    result = image_verify_tftp(netif, &server, "probe.txt", &injected);
    if (result != IMAGE_VERIFY_ERR_DIGEST ||
        !flash_untouched(sentinel, erase_attempts, write_attempts)) {
        puts("image verify: digest-mismatch injection FAILED");
        return -1;
    }
    puts("image verify: digest mismatch refused; EPCQ sentinel and write "
         "counters unchanged");

    memcpy(injected.digest, probe_digest, sizeof(injected.digest));
    injected.length = 769u;
    result = image_verify_tftp(netif, &server, "probe.txt", &injected);
    if (result != IMAGE_VERIFY_ERR_LENGTH ||
        !flash_untouched(sentinel, erase_attempts, write_attempts)) {
        puts("image verify: short-image injection FAILED");
        return -1;
    }
    puts("image verify: short image refused; EPCQ sentinel and write counters "
         "unchanged");
    puts("image verify: all pre-write integrity checks passed");
    return 0;
}
