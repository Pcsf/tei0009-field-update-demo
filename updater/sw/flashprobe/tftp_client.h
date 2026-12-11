#ifndef TEI0009_TFTP_CLIENT_H
#define TEI0009_TFTP_CLIENT_H

#include <stdint.h>
#include "lwip/ip_addr.h"
#include "lwip/netif.h"

typedef enum {
    TFTP_OK = 0,
    TFTP_ERR_ARG,
    TFTP_ERR_PCB,
    TFTP_ERR_TIMEOUT,
    TFTP_ERR_SERVER,
    TFTP_ERR_PROTO,
    TFTP_ERR_TOOBIG,
    TFTP_ERR_SINK
} tftp_result_t;

/* Called once for each new in-order DATA block. Returning nonzero aborts before
   that block is acknowledged. A duplicate block is acknowledged but not sunk
   twice. */
typedef int (*tftp_sink_fn)(void *arg, uint32_t offset,
                            const uint8_t *data, uint16_t length);

/* RFC 1350 read client: octet mode, 512-byte blocks, no option negotiation.
   The sink makes the transfer independent of RAM size so a later pipeline can
   write each block directly to the non-bootable staging flash. */
tftp_result_t tftp_get(struct netif *netif, const ip_addr_t *server,
                       const char *filename, uint32_t maximum_length,
                       tftp_sink_fn sink, void *sink_arg,
                       uint32_t *out_length);

const char *tftp_result_str(tftp_result_t result);

#endif
