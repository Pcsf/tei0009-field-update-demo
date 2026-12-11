#include "network.h"

#include <stdio.h>
#include "lwip/etharp.h"
#include "lwip/init.h"
#include "lwip/ip4_addr.h"
#include "netif/ethernet.h"
#include "liteethif.h"
#include "net_pump.h"

static struct netif board_netif;
static unsigned int started;

int network_start(void)
{
    ip4_addr_t address;
    ip4_addr_t netmask;
    ip4_addr_t gateway;

    if (started) {
        return 0;
    }

    lwip_init();
    IP4_ADDR(&address, 192, 168, 1, 50);
    IP4_ADDR(&netmask, 255, 255, 255, 0);
    IP4_ADDR(&gateway, 192, 168, 1, 1);

    if (netif_add(&board_netif, &address, &netmask, &gateway, NULL,
                  liteethif_init, ethernet_input) == NULL) {
        puts("ethernet: could not add LiteEth to lwIP");
        return -1;
    }
    netif_set_default(&board_netif);
    netif_set_up(&board_netif);
    started = 1u;
    puts("ethernet: lwIP 192.168.1.50/24");
    puts("ethernet: polling receive path; etharp_tmr interval 5000 ms");
    return 0;
}

void network_set_link(int up)
{
    if (!started) {
        return;
    }
    if (up) {
        if (!netif_is_link_up(&board_netif)) {
            netif_set_link_up(&board_netif);
            (void)etharp_request(&board_netif, netif_ip4_gw(&board_netif));
            puts("ethernet: sent cold-start ARP request for gateway 192.168.1.1");
        }
    } else {
        netif_set_link_down(&board_netif);
    }
}

void network_poll(void)
{
    if (started) {
        net_pump(&board_netif);
    }
}

void network_report(void)
{
    if (started) {
        liteethif_report();
        printf("ethernet lwIP: etharp_tmr calls %u\n", net_arp_timer_count());
    }
}

struct netif *network_netif(void)
{
    return started ? &board_netif : NULL;
}
