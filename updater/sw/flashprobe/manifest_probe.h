#ifndef TEI0009_MANIFEST_PROBE_H
#define TEI0009_MANIFEST_PROBE_H

#include "lwip/netif.h"
#include "manifest.h"

int manifest_probe_run(struct netif *netif, manifest_t *out);

#endif
