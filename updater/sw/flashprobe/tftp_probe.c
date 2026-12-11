#include "tftp_probe.h"

#include <stdint.h>
#include <stdio.h>
#include "lwip/ip4_addr.h"
#include "crc32.h"
#include "tftp_client.h"

#define TFTP_FILE_LIMIT (16u * 1024u * 1024u)

typedef struct {
    uint32_t next_offset;
    unsigned int crc;
} checksum_sink_t;

typedef struct {
    const char *name;
    uint32_t expected_length;
    unsigned int expected_crc;
} probe_file_t;

static int checksum_sink(void *arg, uint32_t offset, const uint8_t *data,
                         uint16_t length)
{
    checksum_sink_t *sink = (checksum_sink_t *)arg;

    if (sink == NULL || offset != sink->next_offset) {
        return -1;
    }
    sink->crc = crc32_feed(sink->crc, data, length);
    sink->next_offset += length;
    return 0;
}

static int fetch(struct netif *netif, const ip_addr_t *server,
                 const probe_file_t *file)
{
    checksum_sink_t sink;
    tftp_result_t result;
    uint32_t length;
    unsigned int crc;

    sink.next_offset = 0u;
    sink.crc = crc32_start();
    printf("TFTP: fetching %s\n", file->name);
    result = tftp_get(netif, server, file->name, TFTP_FILE_LIMIT,
                      checksum_sink, &sink, &length);
    if (result != TFTP_OK) {
        printf("TFTP: %s failed: %s\n", file->name,
               tftp_result_str(result));
        return -1;
    }

    crc = crc32_finish(sink.crc);
    printf("TFTP: %s complete, %lu bytes, CRC32 %08x\n", file->name,
           (unsigned long)length, crc);
    if ((file->expected_length != 0u && length != file->expected_length) ||
        (file->expected_crc != 0u && crc != file->expected_crc)) {
        printf("TFTP: %s fixture mismatch\n", file->name);
        return -1;
    }
    return 0;
}

int tftp_probe_run(struct netif *netif)
{
    static const probe_file_t files[] = {
        {"probe.txt",      768u,  0xab856c05u},
        {"probe_1024.txt", 1024u, 0x68324ef9u},
        {"update.sha",     0u,    0u}
    };
    ip_addr_t server;
    unsigned int i;

    if (netif == NULL) {
        return -1;
    }
    IP_ADDR4(&server, 192, 168, 1, 215);
    puts("TFTP: server 192.168.1.215; streaming sink, no flash writes");
    for (i = 0u; i < sizeof(files) / sizeof(files[0]); i++) {
        if (fetch(netif, &server, &files[i]) != 0) {
            return -1;
        }
    }
    puts("TFTP: transport checks passed");
    return 0;
}
