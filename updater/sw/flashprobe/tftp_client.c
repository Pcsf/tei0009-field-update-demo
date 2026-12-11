#include "tftp_client.h"

#include <stdio.h>
#include <string.h>
#include "lwip/etharp.h"
#include "lwip/pbuf.h"
#include "lwip/udp.h"
#include "net_pump.h"

#ifndef TFTP_SERVER_PORT
#define TFTP_SERVER_PORT       69u
#endif
#define TFTP_BLOCK_SIZE        512u
#define TFTP_TIMEOUT_MS        1000u
#define TFTP_DALLY_MS          1000u
#define TFTP_MAX_RETRIES       5u
#define TFTP_RRQ_MAX_RETRIES   30u
#define TFTP_MAX_RRQ           128u
#define TFTP_MAX_ERROR_MESSAGE 80u

#define TFTP_OP_RRQ            1u
#define TFTP_OP_DATA           3u
#define TFTP_OP_ACK            4u
#define TFTP_OP_ERROR          5u
#define TFTP_ERROR_UNKNOWN_TID 5u
#define TFTP_HEADER_SIZE       4u

typedef struct {
    tftp_sink_fn sink;
    void *sink_arg;
    uint32_t maximum_length;
    uint32_t written;
    uint16_t block;
    ip_addr_t peer_ip;
    uint16_t peer_tid;
    volatile unsigned int got_data;
    volatile unsigned int last_block;
    volatile unsigned int resend_ack;
    volatile tftp_result_t failed;
    uint8_t data[TFTP_BLOCK_SIZE];
} tftp_transfer_t;

static tftp_transfer_t transfer;

const char *tftp_result_str(tftp_result_t result)
{
    switch (result) {
    case TFTP_OK:          return "OK";
    case TFTP_ERR_ARG:     return "bad argument";
    case TFTP_ERR_PCB:     return "could not allocate, bind or send UDP";
    case TFTP_ERR_TIMEOUT: return "timed out";
    case TFTP_ERR_SERVER:  return "server sent ERROR";
    case TFTP_ERR_PROTO:   return "protocol violation";
    case TFTP_ERR_TOOBIG:  return "file exceeds maximum length";
    case TFTP_ERR_SINK:    return "destination rejected a block";
    default:               return "unknown";
    }
}

static err_t send_raw(struct udp_pcb *pcb, const ip_addr_t *address,
                      uint16_t port, const uint8_t *data, uint16_t length)
{
    struct pbuf *p;
    err_t result;

    p = pbuf_alloc(PBUF_TRANSPORT, length, PBUF_RAM);
    if (p == NULL) {
        return ERR_MEM;
    }
    if (pbuf_take(p, data, length) != ERR_OK) {
        pbuf_free(p);
        return ERR_MEM;
    }
    result = udp_sendto(pcb, p, address, port);
    pbuf_free(p);
    return result;
}

static err_t send_rrq(struct udp_pcb *pcb, const ip_addr_t *server,
                      const char *filename)
{
    static const char mode[] = "octet";
    uint8_t packet[TFTP_MAX_RRQ];
    size_t filename_length = strlen(filename);
    uint16_t length = 0u;

    if (2u + filename_length + 1u + sizeof(mode) > sizeof(packet)) {
        return ERR_ARG;
    }
    packet[length++] = 0u;
    packet[length++] = TFTP_OP_RRQ;
    memcpy(&packet[length], filename, filename_length);
    length = (uint16_t)(length + filename_length);
    packet[length++] = 0u;
    memcpy(&packet[length], mode, sizeof(mode));
    length = (uint16_t)(length + sizeof(mode));
    return send_raw(pcb, server, TFTP_SERVER_PORT, packet, length);
}

static err_t send_ack(struct udp_pcb *pcb, const tftp_transfer_t *state,
                      uint16_t block)
{
    uint8_t packet[TFTP_HEADER_SIZE];

    packet[0] = 0u;
    packet[1] = TFTP_OP_ACK;
    packet[2] = (uint8_t)(block >> 8);
    packet[3] = (uint8_t)block;
    return send_raw(pcb, &state->peer_ip, state->peer_tid, packet,
                    sizeof(packet));
}

static void send_unknown_tid(struct udp_pcb *pcb, const ip_addr_t *address,
                             uint16_t port)
{
    static const char message[] = "Unknown transfer ID";
    uint8_t packet[TFTP_HEADER_SIZE + sizeof(message)];

    packet[0] = 0u;
    packet[1] = TFTP_OP_ERROR;
    packet[2] = 0u;
    packet[3] = TFTP_ERROR_UNKNOWN_TID;
    memcpy(&packet[TFTP_HEADER_SIZE], message, sizeof(message));
    (void)send_raw(pcb, address, port, packet, sizeof(packet));
}

static void receive(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                    const ip_addr_t *address, u16_t port)
{
    tftp_transfer_t *state = (tftp_transfer_t *)arg;
    uint8_t header[TFTP_HEADER_SIZE];
    uint16_t opcode;
    uint16_t block;
    uint16_t payload_length;

    if (p == NULL) {
        return;
    }
    if (state == NULL || p->tot_len < TFTP_HEADER_SIZE ||
        pbuf_copy_partial(p, header, sizeof(header), 0u) != sizeof(header)) {
        if (state != NULL) {
            state->failed = TFTP_ERR_PROTO;
        }
        pbuf_free(p);
        return;
    }
    if (!ip_addr_cmp(address, &state->peer_ip)) {
        pbuf_free(p);
        return;
    }

    opcode = (uint16_t)(((uint16_t)header[0] << 8) | header[1]);
    block = (uint16_t)(((uint16_t)header[2] << 8) | header[3]);

    if (opcode == TFTP_OP_ERROR) {
        char message[TFTP_MAX_ERROR_MESSAGE];
        uint16_t length = (uint16_t)(p->tot_len - TFTP_HEADER_SIZE);
        if (length >= sizeof(message)) {
            length = sizeof(message) - 1u;
        }
        if (length != 0u) {
            (void)pbuf_copy_partial(p, message, length, TFTP_HEADER_SIZE);
        }
        message[length] = '\0';
        printf("TFTP: server error %u: %s\n", (unsigned int)block, message);
        state->failed = TFTP_ERR_SERVER;
        pbuf_free(p);
        return;
    }
    if (opcode != TFTP_OP_DATA) {
        state->failed = TFTP_ERR_PROTO;
        pbuf_free(p);
        return;
    }

    if (state->peer_tid == 0u) {
        state->peer_tid = port;
    } else if (state->peer_tid != port) {
        send_unknown_tid(pcb, address, port);
        pbuf_free(p);
        return;
    }

    payload_length = (uint16_t)(p->tot_len - TFTP_HEADER_SIZE);
    if (payload_length > TFTP_BLOCK_SIZE) {
        state->failed = TFTP_ERR_PROTO;
    } else if (block == (uint16_t)(state->block + 1u)) {
        if (payload_length > state->maximum_length - state->written) {
            state->failed = TFTP_ERR_TOOBIG;
        } else if (payload_length != 0u &&
                   pbuf_copy_partial(p, state->data, payload_length,
                                     TFTP_HEADER_SIZE) != payload_length) {
            state->failed = TFTP_ERR_PROTO;
        } else if (state->sink(state->sink_arg, state->written, state->data,
                               payload_length) != 0) {
            state->failed = TFTP_ERR_SINK;
        } else {
            state->written += payload_length;
            state->block = block;
            state->last_block = payload_length < TFTP_BLOCK_SIZE;
            state->got_data = 1u;
        }
    } else if (block == state->block) {
        state->resend_ack = 1u;
    } else {
        state->failed = TFTP_ERR_PROTO;
    }
    pbuf_free(p);
}

static int elapsed(u32_t start, u32_t duration)
{
    return (u32_t)(net_now_ms() - start) >= duration;
}

static void report_rrq_retry(struct netif *netif, const ip_addr_t *server,
                             unsigned int retry)
{
    struct eth_addr *mac = NULL;
    const ip4_addr_t *address = NULL;

    printf("TFTP: no reply, RRQ retry %u/%u", retry,
           TFTP_RRQ_MAX_RETRIES);
    if (etharp_find_addr(netif, ip_2_ip4(server), &mac, &address) >= 0 &&
        mac != NULL) {
        printf(" [server MAC %02x:%02x:%02x:%02x:%02x:%02x]\n",
               mac->addr[0], mac->addr[1], mac->addr[2], mac->addr[3],
               mac->addr[4], mac->addr[5]);
    } else {
        puts(" [server MAC unresolved]");
    }
}

tftp_result_t tftp_get(struct netif *netif, const ip_addr_t *server,
                       const char *filename, uint32_t maximum_length,
                       tftp_sink_fn sink, void *sink_arg,
                       uint32_t *out_length)
{
    struct udp_pcb *pcb;
    tftp_result_t result = TFTP_ERR_TIMEOUT;
    unsigned int retries = 0u;
    u32_t start;

    if (netif == NULL || server == NULL || filename == NULL ||
        maximum_length == 0u || sink == NULL || out_length == NULL) {
        return TFTP_ERR_ARG;
    }
    *out_length = 0u;
    memset(&transfer, 0, sizeof(transfer));
    transfer.sink = sink;
    transfer.sink_arg = sink_arg;
    transfer.maximum_length = maximum_length;
    transfer.failed = TFTP_OK;
    ip_addr_copy(transfer.peer_ip, *server);

    pcb = udp_new();
    if (pcb == NULL || udp_bind(pcb, IP_ADDR_ANY, 0u) != ERR_OK) {
        if (pcb != NULL) {
            udp_remove(pcb);
        }
        return TFTP_ERR_PCB;
    }
    udp_recv(pcb, receive, &transfer);
    if (send_rrq(pcb, server, filename) != ERR_OK) {
        result = TFTP_ERR_PCB;
        goto done;
    }

    for (;;) {
        start = net_now_ms();
        while (!transfer.got_data && !transfer.resend_ack &&
               transfer.failed == TFTP_OK &&
               !elapsed(start, TFTP_TIMEOUT_MS)) {
            net_pump(netif);
        }
        if (transfer.failed != TFTP_OK) {
            result = transfer.failed;
            goto done;
        }
        if (transfer.resend_ack) {
            transfer.resend_ack = 0u;
            (void)send_ack(pcb, &transfer, transfer.block);
            continue;
        }
        if (transfer.got_data) {
            transfer.got_data = 0u;
            retries = 0u;
            if (send_ack(pcb, &transfer, transfer.block) != ERR_OK) {
                result = TFTP_ERR_PCB;
                goto done;
            }
            if (transfer.last_block) {
                result = TFTP_OK;
                break;
            }
            continue;
        }

        retries++;
        if (transfer.peer_tid == 0u) {
            if (retries > TFTP_RRQ_MAX_RETRIES) {
                goto done;
            }
            if ((retries % 5u) == 0u) {
                report_rrq_retry(netif, server, retries);
            }
            (void)send_rrq(pcb, server, filename);
        } else {
            if (retries > TFTP_MAX_RETRIES) {
                goto done;
            }
            (void)send_ack(pcb, &transfer, transfer.block);
        }
    }

    start = net_now_ms();
    while (!elapsed(start, TFTP_DALLY_MS)) {
        net_pump(netif);
        if (transfer.resend_ack) {
            transfer.resend_ack = 0u;
            (void)send_ack(pcb, &transfer, transfer.block);
        }
    }

done:
    udp_remove(pcb);
    if (result == TFTP_OK) {
        *out_length = transfer.written;
    }
    return result;
}
