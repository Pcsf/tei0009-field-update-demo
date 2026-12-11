#ifndef TEI0009_MANIFEST_H
#define TEI0009_MANIFEST_H

#include <stdint.h>

#define MANIFEST_DIGEST_BYTES 32u
#define MANIFEST_MAX_BYTES    256u

typedef struct {
    uint8_t digest[MANIFEST_DIGEST_BYTES];
    uint32_t length;
    uint32_t version;
} manifest_t;

typedef enum {
    MANIFEST_OK = 0,
    MANIFEST_ERR_SYNTAX,
    MANIFEST_ERR_FORMAT,
    MANIFEST_ERR_FORMAT_VERSION,
    MANIFEST_ERR_UNKNOWN_KEY,
    MANIFEST_ERR_DUPLICATE,
    MANIFEST_ERR_VALUE,
    MANIFEST_ERR_MISSING
} manifest_result_t;

typedef enum {
    MANIFEST_INSTALL = 0,
    /* Same version is only a candidate for skipping. The pipeline must still
       prove that the slot bytes match before it avoids an installation. */
    MANIFEST_SAME,
    MANIFEST_DOWNGRADE_REFUSED
} manifest_policy_t;

manifest_result_t manifest_parse(const uint8_t *data, uint32_t length,
                                 manifest_t *out);
const char *manifest_result_str(manifest_result_t result);

/* Force changes only the downgrade policy. It cannot make malformed input
   acceptable and is deliberately absent from manifest_parse(). */
manifest_policy_t manifest_version_policy(uint32_t candidate,
                                          uint32_t installed, int force);

#endif
