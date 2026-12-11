#ifndef TEI0009_NET_PUMP_H
#define TEI0009_NET_PUMP_H

#include "lwip/netif.h"
#include "lwip/arch.h"

/* Service the polling MAC and the one lwIP timer this NO_SYS build needs. */
void net_pump(struct netif *netif);
u32_t net_now_ms(void);
unsigned int net_arp_timer_count(void);

#endif
