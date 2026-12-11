#ifndef TEI0009_CONTROL_H
#define TEI0009_CONTROL_H

#include "lwip/ip_addr.h"
#include "lwip/netif.h"

#define CONTROL_PORT 6100u

/* Binds the control port. The server address is where UPDATE fetches from; it
   is fixed at start rather than taken from a packet, because no verb may
   influence where an image comes from. Contract: doc/icd_control_channel.org */
int  control_start(struct netif *netif, const ip_addr_t *server);

/* Runs an install that a verb asked for. Called from the main loop: the
   pipeline takes minutes and must not run inside a protocol callback. */
void control_poll(void);

#endif
