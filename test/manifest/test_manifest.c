#include <stdio.h>
#include <string.h>
#include "manifest.h"

#define GOOD "manifest 1\nsha256 " \
    "4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292" \
    "\nlength 4297288\nversion 0x00020001\n"

static unsigned int run_count;
static unsigned int fail_count;

static void parse_case(const char *name, const char *text,
                       manifest_result_t expected)
{
    manifest_t manifest;
    manifest_result_t actual;

    run_count++;
    actual = manifest_parse((const uint8_t *)text, (uint32_t)strlen(text),
                            &manifest);
    if (actual != expected) {
        printf("FAIL %-32s expected %d, got %d (%s)\n", name, expected,
               actual, manifest_result_str(actual));
        fail_count++;
    } else {
        printf("pass %-32s\n", name);
    }
}

static void policy_case(const char *name, uint32_t candidate,
                        uint32_t installed, int force,
                        manifest_policy_t expected)
{
    manifest_policy_t actual;

    run_count++;
    actual = manifest_version_policy(candidate, installed, force);
    if (actual != expected) {
        printf("FAIL %-32s expected %d, got %d\n", name, expected, actual);
        fail_count++;
    } else {
        printf("pass %-32s\n", name);
    }
}

int main(void)
{
    manifest_t manifest;

    parse_case("canonical", GOOD, MANIFEST_OK);
    parse_case("no trailing newline",
        "manifest 1\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 4297288\nversion 0x00020001",
        MANIFEST_OK);
    parse_case("CRLF",
        "manifest 1\r\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\r\nlength 4297288\r\nversion 0x00020001\r\n",
        MANIFEST_OK);
    parse_case("reordered keys",
        "manifest 1\nversion 0x00020001\nlength 4297288\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\n",
        MANIFEST_OK);
    parse_case("blank lines",
        "manifest 1\n\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\n\nlength 4297288\nversion 0x00020001\n",
        MANIFEST_OK);
    parse_case("old positional format",
        "4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\n4297288\n",
        MANIFEST_ERR_FORMAT);
    parse_case("empty", "", MANIFEST_ERR_FORMAT);
    parse_case("future format",
        "manifest 2\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 4297288\nversion 0x00020001\n",
        MANIFEST_ERR_FORMAT_VERSION);
    parse_case("unknown key",
        GOOD "signature deadbeef\n", MANIFEST_ERR_UNKNOWN_KEY);
    parse_case("duplicate key",
        GOOD "length 99\n", MANIFEST_ERR_DUPLICATE);
    parse_case("missing version",
        "manifest 1\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 4297288\n",
        MANIFEST_ERR_MISSING);
    parse_case("missing digest",
        "manifest 1\nlength 4297288\nversion 0x00020001\n",
        MANIFEST_ERR_MISSING);
    parse_case("short digest",
        "manifest 1\nsha256 4c86\nlength 4297288\nversion 0x00020001\n",
        MANIFEST_ERR_VALUE);
    parse_case("non-hex digest",
        "manifest 1\nsha256 zc86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 4297288\nversion 0x00020001\n",
        MANIFEST_ERR_VALUE);
    parse_case("version without 0x",
        "manifest 1\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 4297288\nversion 20001\n",
        MANIFEST_ERR_VALUE);
    parse_case("length not decimal",
        "manifest 1\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 4x97288\nversion 0x00020001\n",
        MANIFEST_ERR_VALUE);
    parse_case("length overflow",
        "manifest 1\nsha256 4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292\nlength 99999999999999\nversion 0x00020001\n",
        MANIFEST_ERR_VALUE);
    parse_case("key without value",
        "manifest 1\nsha256\nlength 4297288\nversion 0x00020001\n",
        MANIFEST_ERR_SYNTAX);

    run_count++;
    if (manifest_parse((const uint8_t *)GOOD, sizeof(GOOD) - 1u, &manifest) !=
            MANIFEST_OK ||
        manifest.length != 4297288u || manifest.version != 0x00020001u ||
        manifest.digest[0] != 0x4cu || manifest.digest[31] != 0x92u) {
        puts("FAIL parsed values");
        fail_count++;
    } else {
        puts("pass parsed values");
    }

    policy_case("newer installs", 0x00020002u, 0x00020001u, 0,
                MANIFEST_INSTALL);
    policy_case("older refused", 0x00020000u, 0x00020001u, 0,
                MANIFEST_DOWNGRADE_REFUSED);
    policy_case("force admits older", 0x00020000u, 0x00020001u, 1,
                MANIFEST_INSTALL);
    policy_case("same skipped", 0x00020001u, 0x00020001u, 0,
                MANIFEST_SAME);
    policy_case("force does not reinstall same", 0x00020001u, 0x00020001u, 1,
                MANIFEST_SAME);

    printf("%u/%u passed\n", run_count - fail_count, run_count);
    return fail_count != 0u;
}
