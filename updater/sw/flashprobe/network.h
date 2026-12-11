#ifndef TEI0009_NETWORK_H
#define TEI0009_NETWORK_H

#include "lwip/netif.h"

/* Fixed demo endpoint: 192.168.1.50/24. */
int network_start(void);
void network_set_link(int up);
void network_poll(void);
void network_report(void);
struct netif *network_netif(void);

#endif
