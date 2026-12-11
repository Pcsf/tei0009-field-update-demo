#include "liteethif.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "io.h"
#include "system.h"
#include "lwip/etharp.h"
#include "lwip/ethip6.h"
#include "lwip/pbuf.h"

#define ETHMAC_WRITER_SLOT       0x1000u
#define ETHMAC_WRITER_LENGTH     0x1004u
#define ETHMAC_WRITER_ERRORS     0x1008u
#define ETHMAC_WRITER_PENDING    0x1010u
#define ETHMAC_READER_START      0x1018u
#define ETHMAC_READER_READY      0x101cu
#define ETHMAC_READER_SLOT       0x1024u
#define ETHMAC_READER_LENGTH     0x1028u
#define ETHMAC_READER_PENDING    0x1030u
#define ETHMAC_PREAMBLE_CRC      0x1038u
#define ETHMAC_RX_PREAMBLE_ERRS  0x103cu
#define ETHMAC_RX_CRC_ERRS       0x1040u

#define ETHMAC_EVENT             1u
#define ETHMAC_RX_SLOTS          2u
#define ETHMAC_TX_SLOTS          2u
#define ETHMAC_SLOT_SIZE         2048u
#define ETHMAC_SRAM_OFFSET       0x20000u
#define ETH_MIN_FRAME            60u

static unsigned int tx_slot;
static unsigned int rx_frames;
static unsigned int rx_dropped;
static unsigned int tx_frames;

static void io_fence(void)
{
    __asm__ volatile ("fence iorw, iorw" ::: "memory");
}

static volatile unsigned char *slot_address(unsigned int slot)
{
    return (volatile unsigned char *)(LITEETH_BASE + ETHMAC_SRAM_OFFSET +
                                      slot * ETHMAC_SLOT_SIZE);
}

static err_t liteethif_output(struct netif *netif, struct pbuf *p)
{
    const struct pbuf *q;
    volatile unsigned char *dst;
    unsigned int offset = 0u;
    unsigned int wait;
    unsigned int i;
    unsigned int length;

    (void)netif;
    if (p == NULL || p->tot_len > ETHMAC_SLOT_SIZE) {
        return ERR_BUF;
    }

    for (wait = 0u; wait < 100000u; wait++) {
        if (IORD_32DIRECT(LITEETH_BASE, ETHMAC_READER_READY) != 0u) {
            break;
        }
    }
    if (wait == 100000u) {
        return ERR_IF;
    }

    dst = slot_address(ETHMAC_RX_SLOTS + tx_slot);
    for (q = p; q != NULL; q = q->next) {
        const unsigned char *src = (const unsigned char *)q->payload;
        for (i = 0u; i < q->len; i++) {
            dst[offset++] = src[i];
        }
    }

    length = offset;
    while (offset < ETH_MIN_FRAME) {
        dst[offset++] = 0u;
    }
    if (length < ETH_MIN_FRAME) {
        length = ETH_MIN_FRAME;
    }

    io_fence();
    IOWR_32DIRECT(LITEETH_BASE, ETHMAC_READER_SLOT, tx_slot);
    IOWR_32DIRECT(LITEETH_BASE, ETHMAC_READER_LENGTH, length);
    IOWR_32DIRECT(LITEETH_BASE, ETHMAC_READER_START, 1u);
    tx_slot = (tx_slot + 1u) % ETHMAC_TX_SLOTS;
    tx_frames++;
    return ERR_OK;
}

static void copy_from_slot(struct pbuf *p, volatile const unsigned char *src)
{
    struct pbuf *q;
    unsigned int offset = 0u;
    unsigned int i;

    for (q = p; q != NULL; q = q->next) {
        unsigned char *dst = (unsigned char *)q->payload;
        for (i = 0u; i < q->len; i++) {
            dst[i] = src[offset++];
        }
    }
}

unsigned int liteethif_poll(struct netif *netif)
{
    struct pbuf *p;
    volatile const unsigned char *src;
    unsigned int received = 0u;
    unsigned int slot;
    unsigned int length;

    while ((IORD_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_PENDING) &
            ETHMAC_EVENT) != 0u) {
        slot = IORD_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_SLOT);
        length = IORD_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_LENGTH);

        if (slot < ETHMAC_RX_SLOTS && length >= 14u &&
            length <= ETHMAC_SLOT_SIZE) {
            p = pbuf_alloc(PBUF_RAW, (u16_t)length, PBUF_POOL);
            if (p != NULL) {
                src = slot_address(slot);
                io_fence();
                copy_from_slot(p, src);
                if (netif->input(p, netif) != ERR_OK) {
                    pbuf_free(p);
                    rx_dropped++;
                }
                rx_frames++;
                received++;
            } else {
                rx_dropped++;
            }
        }

        IOWR_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_PENDING, ETHMAC_EVENT);
        io_fence();
    }
    return received;
}

void liteethif_report(void)
{
    printf("ethernet MAC: rx %u, dropped %u, tx %u, writer errors %u, "
           "preamble/CRC errors %u/%u\n",
           rx_frames, rx_dropped, tx_frames,
           IORD_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_ERRORS),
           IORD_32DIRECT(LITEETH_BASE, ETHMAC_RX_PREAMBLE_ERRS),
           IORD_32DIRECT(LITEETH_BASE, ETHMAC_RX_CRC_ERRS));
}

err_t liteethif_init(struct netif *netif)
{
    static const unsigned char fallback_mac[6] =
        {0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x50u};

    if (netif == NULL) {
        return ERR_ARG;
    }

    netif->name[0] = 'e';
    netif->name[1] = '0';
    netif->output = etharp_output;
#if LWIP_IPV6
    netif->output_ip6 = ethip6_output;
#endif
    netif->linkoutput = liteethif_output;
    netif->mtu = 1500u;
    netif->hwaddr_len = ETH_HWADDR_LEN;
    memcpy(netif->hwaddr, fallback_mac, sizeof(fallback_mac));
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET;

    tx_slot = 0u;
    rx_frames = 0u;
    rx_dropped = 0u;
    tx_frames = 0u;
    IOWR_32DIRECT(LITEETH_BASE, ETHMAC_READER_PENDING, ETHMAC_EVENT);
    IOWR_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_PENDING, ETHMAC_EVENT);
    io_fence();

    /* A zero indicates a core built without hardware preamble/CRC handling;
       that form needs a different frame contract and is rejected here. */
    if (IORD_32DIRECT(LITEETH_BASE, ETHMAC_PREAMBLE_CRC) == 0u) {
        return ERR_IF;
    }
    (void)IORD_32DIRECT(LITEETH_BASE, ETHMAC_WRITER_ERRORS);
    (void)IORD_32DIRECT(LITEETH_BASE, ETHMAC_RX_PREAMBLE_ERRS);
    (void)IORD_32DIRECT(LITEETH_BASE, ETHMAC_RX_CRC_ERRS);
    return ERR_OK;
}
