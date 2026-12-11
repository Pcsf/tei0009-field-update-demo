#include "manifest.h"

#include <stddef.h>
#include <string.h>

#define MANIFEST_FORMAT       1u
#define MANIFEST_KEY_MAX      16u
#define MANIFEST_SEEN_SHA     0x1u
#define MANIFEST_SEEN_LENGTH  0x2u
#define MANIFEST_SEEN_VERSION 0x4u
#define MANIFEST_SEEN_ALL     0x7u

static int hex_nibble(uint8_t c, uint8_t *out)
{
    if (c >= '0' && c <= '9') {
        *out = (uint8_t)(c - '0');
        return 1;
    }
    if (c >= 'a' && c <= 'f') {
        *out = (uint8_t)(c - 'a' + 10);
        return 1;
    }
    if (c >= 'A' && c <= 'F') {
        *out = (uint8_t)(c - 'A' + 10);
        return 1;
    }
    return 0;
}

const char *manifest_result_str(manifest_result_t result)
{
    switch (result) {
    case MANIFEST_OK:                 return "ok";
    case MANIFEST_ERR_SYNTAX:         return "not key/value lines";
    case MANIFEST_ERR_FORMAT:         return "first line is not manifest <n>";
    case MANIFEST_ERR_FORMAT_VERSION: return "unsupported manifest format";
    case MANIFEST_ERR_UNKNOWN_KEY:    return "unknown key";
    case MANIFEST_ERR_DUPLICATE:      return "duplicate key";
    case MANIFEST_ERR_VALUE:          return "malformed value";
    case MANIFEST_ERR_MISSING:        return "required key missing";
    default:                          return "unknown";
    }
}

static uint32_t next_line(const uint8_t *data, uint32_t length, uint32_t pos)
{
    while (pos < length && data[pos] != '\n') {
        pos++;
    }
    return pos < length ? pos + 1u : length;
}

static int key_is(const uint8_t *data, uint32_t length, const char *literal)
{
    uint32_t i;

    for (i = 0u; i < length; i++) {
        if (literal[i] == '\0' || data[i] != (uint8_t)literal[i]) {
            return 0;
        }
    }
    return literal[length] == '\0';
}

static int parse_decimal(const uint8_t *data, uint32_t length, uint32_t *out)
{
    uint32_t value = 0u;
    uint32_t i;

    if (length == 0u) {
        return 0;
    }
    for (i = 0u; i < length; i++) {
        uint32_t digit;
        if (data[i] < '0' || data[i] > '9') {
            return 0;
        }
        digit = (uint32_t)(data[i] - '0');
        if (value > (UINT32_MAX - digit) / 10u) {
            return 0;
        }
        value = value * 10u + digit;
    }
    *out = value;
    return 1;
}

static int parse_hex32(const uint8_t *data, uint32_t length, uint32_t *out)
{
    uint32_t value = 0u;
    uint32_t i;

    if (length < 3u || length > 10u || data[0] != '0' ||
        (data[1] != 'x' && data[1] != 'X')) {
        return 0;
    }
    for (i = 2u; i < length; i++) {
        uint8_t nibble;
        if (!hex_nibble(data[i], &nibble)) {
            return 0;
        }
        value = (value << 4) | nibble;
    }
    *out = value;
    return 1;
}

static int parse_digest(const uint8_t *data, uint32_t length, uint8_t *out)
{
    uint32_t i;

    if (length != MANIFEST_DIGEST_BYTES * 2u) {
        return 0;
    }
    for (i = 0u; i < MANIFEST_DIGEST_BYTES; i++) {
        uint8_t high;
        uint8_t low;
        if (!hex_nibble(data[i * 2u], &high) ||
            !hex_nibble(data[i * 2u + 1u], &low)) {
            return 0;
        }
        out[i] = (uint8_t)((high << 4) | low);
    }
    return 1;
}

manifest_result_t manifest_parse(const uint8_t *data, uint32_t length,
                                 manifest_t *out)
{
    uint32_t pos = 0u;
    uint32_t seen = 0u;
    uint32_t format;
    uint32_t eol;
    uint32_t key_length;
    uint32_t value_start;

    if (data == NULL || out == NULL) {
        return MANIFEST_ERR_SYNTAX;
    }
    memset(out, 0, sizeof(*out));

    eol = 0u;
    while (eol < length && data[eol] != '\n' && data[eol] != '\r') {
        eol++;
    }
    key_length = 0u;
    while (key_length < eol && data[key_length] != ' ' &&
           data[key_length] != '\t') {
        key_length++;
    }
    if (!key_is(data, key_length, "manifest")) {
        return MANIFEST_ERR_FORMAT;
    }
    value_start = key_length;
    while (value_start < eol &&
           (data[value_start] == ' ' || data[value_start] == '\t')) {
        value_start++;
    }
    if (!parse_decimal(data + value_start, eol - value_start, &format)) {
        return MANIFEST_ERR_FORMAT;
    }
    if (format != MANIFEST_FORMAT) {
        return MANIFEST_ERR_FORMAT_VERSION;
    }
    pos = next_line(data, length, 0u);

    while (pos < length) {
        uint32_t value_length;

        eol = pos;
        while (eol < length && data[eol] != '\n' && data[eol] != '\r') {
            eol++;
        }
        if (eol == pos) {
            pos = next_line(data, length, pos);
            continue;
        }

        key_length = 0u;
        while (key_length < eol - pos && data[pos + key_length] != ' ' &&
               data[pos + key_length] != '\t') {
            key_length++;
        }
        if (key_length == 0u || key_length > MANIFEST_KEY_MAX) {
            return MANIFEST_ERR_SYNTAX;
        }
        value_start = pos + key_length;
        while (value_start < eol &&
               (data[value_start] == ' ' || data[value_start] == '\t')) {
            value_start++;
        }
        value_length = eol - value_start;
        if (value_length == 0u) {
            return MANIFEST_ERR_SYNTAX;
        }

        if (key_is(data + pos, key_length, "sha256")) {
            if ((seen & MANIFEST_SEEN_SHA) != 0u) {
                return MANIFEST_ERR_DUPLICATE;
            }
            if (!parse_digest(data + value_start, value_length, out->digest)) {
                return MANIFEST_ERR_VALUE;
            }
            seen |= MANIFEST_SEEN_SHA;
        } else if (key_is(data + pos, key_length, "length")) {
            if ((seen & MANIFEST_SEEN_LENGTH) != 0u) {
                return MANIFEST_ERR_DUPLICATE;
            }
            if (!parse_decimal(data + value_start, value_length, &out->length)) {
                return MANIFEST_ERR_VALUE;
            }
            seen |= MANIFEST_SEEN_LENGTH;
        } else if (key_is(data + pos, key_length, "version")) {
            if ((seen & MANIFEST_SEEN_VERSION) != 0u) {
                return MANIFEST_ERR_DUPLICATE;
            }
            if (!parse_hex32(data + value_start, value_length, &out->version)) {
                return MANIFEST_ERR_VALUE;
            }
            seen |= MANIFEST_SEEN_VERSION;
        } else {
            return MANIFEST_ERR_UNKNOWN_KEY;
        }
        pos = next_line(data, length, pos);
    }

    return seen == MANIFEST_SEEN_ALL ? MANIFEST_OK : MANIFEST_ERR_MISSING;
}

manifest_policy_t manifest_version_policy(uint32_t candidate,
                                          uint32_t installed, int force)
{
    if (candidate == installed) {
        return MANIFEST_SAME;
    }
    if (candidate < installed && !force) {
        return MANIFEST_DOWNGRADE_REFUSED;
    }
    return MANIFEST_INSTALL;
}
