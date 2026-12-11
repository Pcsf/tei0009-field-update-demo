#ifndef TEI0009_VERIFY_PROBE_H
#define TEI0009_VERIFY_PROBE_H

#include "lwip/netif.h"
#include "manifest.h"

int verify_probe_run(struct netif *netif, const manifest_t *manifest);

#endif
