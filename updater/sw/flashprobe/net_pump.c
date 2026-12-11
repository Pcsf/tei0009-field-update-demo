#include "net_pump.h"

#include "sys/alt_alarm.h"
#include "lwip/etharp.h"
#include "liteethif.h"
#include "softcore_heartbeat.h"

static alt_u32 last_arp_tick;
static unsigned int arp_timer_count;
static int started;

u32_t net_now_ms(void)
{
    alt_u32 ticks = alt_nticks();
    return (u32_t)(((unsigned long long)ticks * 1000ull) /
                   (unsigned long long)alt_ticks_per_second());
}

/* lwIP declares this hook even though its timeout subsystem is disabled. */
u32_t sys_now(void)
{
    return net_now_ms();
}

void net_pump(struct netif *netif)
{
    alt_u32 now;
    alt_u32 interval;

    if (!started) {
        last_arp_tick = alt_nticks();
        arp_timer_count = 0u;
        started = 1;
    }

    (void)liteethif_poll(netif);
    softcore_heartbeat_poll();

    now = alt_nticks();
    interval = (alt_u32)(((unsigned long long)ARP_TMR_INTERVAL *
                          alt_ticks_per_second()) / 1000ull);
    if ((alt_u32)(now - last_arp_tick) >= interval) {
        etharp_tmr();
        arp_timer_count++;
        last_arp_tick = now;
    }
}

unsigned int net_arp_timer_count(void)
{
    return arp_timer_count;
}
