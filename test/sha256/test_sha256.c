#include <stdio.h>
#include <string.h>
#include "sha256.h"

static unsigned int checks;
static unsigned int failures;

static void known(const char *name, const void *data, uint32_t length,
                  const char *expected)
{
    uint8_t digest[SHA256_DIGEST_LEN];
    char hex[SHA256_HEX_LEN];

    checks++;
    sha256(data, length, digest);
    sha256_hex(digest, hex);
    if (strcmp(hex, expected) != 0) {
        printf("FAIL %s\n  expected %s\n  got      %s\n", name, expected, hex);
        failures++;
    } else {
        printf("pass %s\n", name);
    }
}

int main(void)
{
    static const char vector56[] =
        "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    static uint8_t data[4096];
    uint8_t whole[SHA256_DIGEST_LEN];
    uint8_t chunked[SHA256_DIGEST_LEN];
    sha256_ctx_t context;
    unsigned int i;

    known("empty", "", 0u,
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    known("abc", "abc", 3u,
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    known("56-byte padding boundary", vector56, sizeof(vector56) - 1u,
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 37u + 11u);
    }
    sha256(data, sizeof(data), whole);
    sha256_init(&context);
    for (i = 0u; i < sizeof(data); i += 13u) {
        uint32_t length = sizeof(data) - i;
        if (length > 13u) {
            length = 13u;
        }
        sha256_update(&context, &data[i], length);
    }
    sha256_final(&context, chunked);
    checks++;
    if (memcmp(whole, chunked, sizeof(whole)) != 0) {
        puts("FAIL chunk independence");
        failures++;
    } else {
        puts("pass chunk independence");
    }

    printf("%u/%u passed\n", checks - failures, checks);
    return failures != 0u;
}
