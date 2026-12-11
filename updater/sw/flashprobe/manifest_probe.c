#include "manifest_probe.h"

#include <stdint.h>
#include <stdio.h>
#include "lwip/ip4_addr.h"
#include "manifest.h"
#include "tftp_client.h"

static uint8_t manifest_data[MANIFEST_MAX_BYTES];

static int buffer_sink(void *arg, uint32_t offset, const uint8_t *data,
                       uint16_t length)
{
    uint8_t *buffer = (uint8_t *)arg;

    if (buffer == NULL || offset > MANIFEST_MAX_BYTES ||
        length > MANIFEST_MAX_BYTES - offset) {
        return -1;
    }
    while (length != 0u) {
        buffer[offset++] = *data++;
        length--;
    }
    return 0;
}

int manifest_probe_run(struct netif *netif, manifest_t *out)
{
    ip_addr_t server;
    manifest_t manifest;
    manifest_result_t parsed;
    manifest_policy_t policy;
    tftp_result_t fetched;
    uint32_t length;
    uint32_t newer_installed;

    if (netif == NULL || out == NULL) {
        return -1;
    }
    IP_ADDR4(&server, 192, 168, 1, 215);
    fetched = tftp_get(netif, &server, "update.sha", MANIFEST_MAX_BYTES,
                       buffer_sink, manifest_data, &length);
    if (fetched != TFTP_OK) {
        printf("manifest: fetch failed: %s\n", tftp_result_str(fetched));
        return -1;
    }

    parsed = manifest_parse(manifest_data, length, &manifest);
    if (parsed != MANIFEST_OK) {
        printf("manifest: parse failed: %s\n", manifest_result_str(parsed));
        return -1;
    }
    printf("manifest: format 1, length %lu, version 0x%08lx, "
           "sha256 %02x...%02x\n",
           (unsigned long)manifest.length, (unsigned long)manifest.version,
           manifest.digest[0], manifest.digest[MANIFEST_DIGEST_BYTES - 1u]);

    if (manifest.version == UINT32_MAX) {
        puts("manifest policy: cannot construct an older-version probe");
        return -1;
    }
    newer_installed = manifest.version + 1u;
    policy = manifest_version_policy(manifest.version, newer_installed, 0);
    if (policy != MANIFEST_DOWNGRADE_REFUSED) {
        puts("manifest policy: older version was NOT refused");
        return -1;
    }
    printf("manifest policy: 0x%08lx older than installed 0x%08lx: refused\n",
           (unsigned long)manifest.version, (unsigned long)newer_installed);

    policy = manifest_version_policy(manifest.version, newer_installed, 1);
    if (policy != MANIFEST_INSTALL) {
        puts("manifest policy: force did NOT admit the downgrade");
        return -1;
    }
    puts("manifest policy: the same downgrade with force: accepted");

    policy = manifest_version_policy(manifest.version, manifest.version, 0);
    if (policy != MANIFEST_SAME) {
        puts("manifest policy: identical version was NOT skipped");
        return -1;
    }
    puts("manifest policy: identical installed version: skipped");
    puts("manifest: parser and version policy checks passed; no flash writes");
    *out = manifest;
    return 0;
}
