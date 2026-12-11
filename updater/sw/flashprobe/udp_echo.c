#include "udp_echo.h"

#include <stdio.h>
#include "lwip/pbuf.h"
#include "lwip/udp.h"

#define ECHO_PORT 5001u

static struct udp_pcb *echo_pcb;
static unsigned int echo_count;

static void echo_received(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                          const ip_addr_t *address, u16_t port)
{
    err_t result;
    u16_t length;

    (void)arg;
    if (p == NULL) {
        return;
    }

    length = p->tot_len;
    result = udp_sendto(pcb, p, address, port);
    pbuf_free(p);
    if (result == ERR_OK) {
        echo_count++;
        printf("ethernet: UDP echo %u, %u bytes\n", echo_count,
               (unsigned int)length);
    } else {
        printf("ethernet: UDP echo send failed %d\n", (int)result);
    }
}

int udp_echo_start(struct netif *netif)
{
    if (echo_pcb != NULL) {
        return 0;
    }
    if (netif == NULL) {
        return -1;
    }

    echo_pcb = udp_new();
    if (echo_pcb == NULL || udp_bind(echo_pcb, IP_ADDR_ANY, ECHO_PORT) != ERR_OK) {
        puts("ethernet: could not bind UDP echo port 5001");
        if (echo_pcb != NULL) {
            udp_remove(echo_pcb);
            echo_pcb = NULL;
        }
        return -1;
    }
    udp_recv(echo_pcb, echo_received, NULL);
    echo_count = 0u;
    puts("ethernet: UDP echo port 5001");
    return 0;
}
