#include "image_verify.h"

#include <stdint.h>
#include <string.h>
#include "sha256.h"
#include "tftp_client.h"

typedef struct {
    sha256_ctx_t sha;
    uint32_t next_offset;
} verify_sink_t;

static int hash_sink(void *arg, uint32_t offset, const uint8_t *data,
                     uint16_t length)
{
    verify_sink_t *sink = (verify_sink_t *)arg;

    if (sink == NULL || offset != sink->next_offset) {
        return -1;
    }
    sha256_update(&sink->sha, data, length);
    sink->next_offset += length;
    return 0;
}

const char *image_verify_result_str(image_verify_result_t result)
{
    switch (result) {
    case IMAGE_VERIFY_OK:         return "verified";
    case IMAGE_VERIFY_ERR_FETCH:  return "image fetch failed";
    case IMAGE_VERIFY_ERR_LENGTH: return "image length disagrees with manifest";
    case IMAGE_VERIFY_ERR_DIGEST: return "image SHA-256 disagrees with manifest";
    default:                      return "unknown";
    }
}

image_verify_result_t image_verify_tftp(struct netif *netif,
                                        const ip_addr_t *server,
                                        const char *filename,
                                        const manifest_t *manifest)
{
    verify_sink_t sink;
    tftp_result_t fetched;
    uint8_t digest[SHA256_DIGEST_LEN];
    uint32_t length;

    if (netif == NULL || server == NULL || filename == NULL ||
        manifest == NULL || manifest->length == 0u) {
        return IMAGE_VERIFY_ERR_FETCH;
    }

    sink.next_offset = 0u;
    sha256_init(&sink.sha);
    fetched = tftp_get(netif, server, filename, manifest->length,
                       hash_sink, &sink, &length);
    if (fetched == TFTP_ERR_TOOBIG) {
        return IMAGE_VERIFY_ERR_LENGTH;
    }
    if (fetched != TFTP_OK) {
        return IMAGE_VERIFY_ERR_FETCH;
    }
    if (length != manifest->length) {
        return IMAGE_VERIFY_ERR_LENGTH;
    }

    sha256_final(&sink.sha, digest);
    if (memcmp(digest, manifest->digest, sizeof(digest)) != 0) {
        return IMAGE_VERIFY_ERR_DIGEST;
    }
    return IMAGE_VERIFY_OK;
}
