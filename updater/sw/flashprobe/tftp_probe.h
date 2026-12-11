#ifndef TEI0009_TFTP_PROBE_H
#define TEI0009_TFTP_PROBE_H

#include "lwip/netif.h"

/* One hardware acceptance run per configuration. */
int tftp_probe_run(struct netif *netif);

#endif
