#ifndef TEI0009_LITEETHIF_H
#define TEI0009_LITEETHIF_H

#include "lwip/netif.h"

/* Adds the fixed-address LiteEth MAC to lwIP. The MAC is intentionally polled:
   the update path has no scheduler and does not need an interrupt receive path. */
err_t liteethif_init(struct netif *netif);
unsigned int liteethif_poll(struct netif *netif);
void liteethif_report(void);

#endif
