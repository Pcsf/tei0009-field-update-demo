#include "control.h"

#include <stdio.h>
#include <string.h>

#include "arbiter.h"
#include "asmi.h"
#include "bootstate.h"
#include "lwip/pbuf.h"
#include "lwip/udp.h"
#include "manifest.h"
#include "manifest_probe.h"
#include "staging_flash.h"
#include "update_pipeline.h"

#define REQUEST_MAX   64u
#define REPLY_MAX    256u

static struct udp_pcb *control_pcb;
static struct netif   *control_netif;
static ip_addr_t       control_server;

/* The pipeline services lwIP while it runs, so a verb can arrive in the middle
   of an install. Pending and running are distinct states because clearing a
   single flag before the run would let a second install be accepted during it. */
#define UPDATE_IDLE    0
#define UPDATE_PENDING 1
#define UPDATE_RUNNING 2

static int       update_state;
static ip_addr_t update_reply_addr;
static u16_t     update_reply_port;

static void reply(const ip_addr_t *address, u16_t port, const char *text)
{
    struct pbuf *p;
    unsigned int length = (unsigned int)strlen(text);

    if (control_pcb == NULL || length >= REPLY_MAX) {
        return;
    }
    p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)(length + 1u), PBUF_RAM);
    if (p == NULL) {
        return;
    }
    memcpy(p->payload, text, length);
    ((char *)p->payload)[length] = '\n';
    (void)udp_sendto(control_pcb, p, address, port);
    pbuf_free(p);
}

static int equal_ignoring_case(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = *a;
        char cb = *b;

        if (ca >= 'a' && ca <= 'z') { ca = (char)(ca - 'a' + 'A'); }
        if (cb >= 'a' && cb <= 'z') { cb = (char)(cb - 'a' + 'A'); }
        if (ca != cb) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static const char *slot_name(unsigned int slot)
{
    return slot == BOOT_SLOT_APPLICATION ? "APPLICATION" : "GOLDEN";
}

static const char *reason_name(unsigned int reason)
{
    switch (reason) {
        case BOOT_REASON_ATTEMPTS: return "ATTEMPTS";
        case BOOT_REASON_OPERATOR: return "OPERATOR";
        default:                   return "NONE";
    }
}

static void handle_status(const ip_addr_t *address, u16_t port)
{
    char text[REPLY_MAX];
    boot_state_t bs;
    boot_state_status_t status = bootstate_read(&bs);

    /* The four counters are monotonic since start and `refused` is the window
       guard's latched flag: together they let a hostile-input campaign show
       that nothing reached either flash, instead of arguing that it could not. */

    if (status != BOOT_STATE_OK) {
        bs.slot = BOOT_SLOT_GOLDEN;
        bs.attempts = 0u;
        bs.reason = BOOT_REASON_NONE;
        bs.installed_version = 0u;
    }
    (void)snprintf(text, sizeof(text),
                   "OK STATUS role=%s slot=%s reason=%s attempts=%u "
                   "installed=0x%08x mode=%06x state=%s wdt_kick=%u "
                   "cfg_erase=%u cfg_write=%u stg_erase=%u stg_write=%u "
                   "refused=%u",
                   arbiter_is_application_image() ? "APPLICATION" : "RECOVERY",
                   slot_name(bs.slot), reason_name(bs.reason), bs.attempts,
                   bs.installed_version, arbiter_raw_mode(),
                   bootstate_describe(status),
                   arbiter_watchdog_service_count(),
                   asmi_erase_attempts(), asmi_write_attempts(),
                   staging_flash_erase_attempts(),
                   staging_flash_program_attempts(),
                   (unsigned int)(asmi_refused() != 0));
    reply(address, port, text);
}

/* Both reconfiguring verbs write the record, answer, and only then restart the
   configuration logic: the reply cannot be sent afterwards because the device
   reconfigures out from under the processor. */
static void reconfigure_after_reply(const ip_addr_t *address, u16_t port,
                                    const char *text, unsigned int slot,
                                    unsigned int reason)
{
    boot_state_t bs;

    if (bootstate_read(&bs) != BOOT_STATE_OK) {
        bs.installed_version = 0u;
    }
    bs.slot     = slot;
    bs.attempts = 0u;
    bs.reason   = reason;
    if (bootstate_write(&bs) != 0) {
        reply(address, port, "ERR - boot state write failed");
        return;
    }
    reply(address, port, text);
    arbiter_reconfigure(slot);
}

static void handle_switch(const ip_addr_t *address, u16_t port)
{
    boot_state_t bs;

    if (arbiter_is_application_image()) {
        reply(address, port, "ERR SWITCH already running the application image");
        return;
    }
    if (update_state != UPDATE_IDLE) {
        reply(address, port, "ERR SWITCH an install is running");
        return;
    }
    if (bootstate_read(&bs) != BOOT_STATE_OK || bs.installed_version == 0u) {
        reply(address, port, "ERR SWITCH no application image installed");
        return;
    }
    reconfigure_after_reply(address, port,
                            "OK SWITCH reconfiguring into the application image",
                            BOOT_SLOT_APPLICATION, BOOT_REASON_NONE);
}

static void handle_golden(const ip_addr_t *address, u16_t port)
{
    reconfigure_after_reply(address, port,
                            "OK GOLDEN reconfiguring into the recovery image",
                            BOOT_SLOT_GOLDEN, BOOT_REASON_OPERATOR);
}

static void handle_update(const ip_addr_t *address, u16_t port)
{
    if (arbiter_is_application_image()) {
        reply(address, port, "ERR UPDATE not available in the application role");
        return;
    }
    if (update_state != UPDATE_IDLE) {
        reply(address, port, "ERR UPDATE already running");
        return;
    }
    update_reply_addr = *address;
    update_reply_port = port;
    update_state      = UPDATE_PENDING;
    reply(address, port, "OK UPDATE started");
}

static void received(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                     const ip_addr_t *address, u16_t port)
{
    char request[REQUEST_MAX + 1u];
    unsigned int length;
    unsigned int start = 0u;
    unsigned int end;

    (void)arg;
    (void)pcb;
    if (p == NULL) {
        return;
    }
    length = p->tot_len;
    if (length > REQUEST_MAX) {
        pbuf_free(p);
        return;
    }
    (void)pbuf_copy_partial(p, request, (u16_t)length, 0);
    pbuf_free(p);
    request[length] = '\0';

    while (start < length && (request[start] == ' ' || request[start] == '\t')) {
        start++;
    }
    end = length;
    while (end > start) {
        char c = request[end - 1u];

        if (c != '\r' && c != '\n' && c != ' ' && c != '\t' && c != '\0') {
            break;
        }
        end--;
    }
    request[end] = '\0';

    if (end == start) {
        reply(address, port, "ERR - empty request");
        return;
    }

    /* A verb followed by anything is an error, never an argument. The check is
       here, once, so that no handler can be written to read an operand. */
    {
        unsigned int i = start;
        const char *verb = &request[start];

        while (i < end && request[i] != ' ' && request[i] != '\t') {
            i++;
        }
        if (i != end) {
            request[i] = '\0';
            if (equal_ignoring_case(verb, "STATUS") ||
                equal_ignoring_case(verb, "UPDATE") ||
                equal_ignoring_case(verb, "SWITCH") ||
                equal_ignoring_case(verb, "GOLDEN")) {
                char text[REPLY_MAX];

                (void)snprintf(text, sizeof(text),
                               "ERR %s no arguments accepted", verb);
                reply(address, port, text);
            } else {
                reply(address, port, "ERR - unknown verb");
            }
            return;
        }

        if (equal_ignoring_case(verb, "STATUS")) {
            handle_status(address, port);
        } else if (equal_ignoring_case(verb, "UPDATE")) {
            handle_update(address, port);
        } else if (equal_ignoring_case(verb, "SWITCH")) {
            handle_switch(address, port);
        } else if (equal_ignoring_case(verb, "GOLDEN")) {
            handle_golden(address, port);
        } else {
            reply(address, port, "ERR - unknown verb");
        }
    }
}

int control_start(struct netif *netif, const ip_addr_t *server)
{
    if (control_pcb != NULL) {
        return 0;
    }
    if (netif == NULL || server == NULL) {
        return -1;
    }
    control_pcb = udp_new();
    if (control_pcb == NULL ||
        udp_bind(control_pcb, IP_ADDR_ANY, CONTROL_PORT) != ERR_OK) {
        if (control_pcb != NULL) {
            udp_remove(control_pcb);
            control_pcb = NULL;
        }
        puts("control: could not bind the control port");
        return -1;
    }
    udp_recv(control_pcb, received, NULL);
    control_netif  = netif;
    control_server = *server;
    update_state   = UPDATE_IDLE;
    printf("control: UDP port %u\n", (unsigned int)CONTROL_PORT);
    return 0;
}

void control_poll(void)
{
    char text[REPLY_MAX];
    manifest_t manifest;
    update_pipeline_result_t result;

    if (update_state != UPDATE_PENDING) {
        return;
    }
    update_state = UPDATE_RUNNING;

    if (manifest_probe_run(control_netif, &manifest) != 0) {
        update_state = UPDATE_IDLE;
        reply(&update_reply_addr, update_reply_port,
              "ERR UPDATE manifest could not be retrieved");
        return;
    }
    result = update_pipeline_run(control_netif, &control_server, &manifest, 0);
    update_state = UPDATE_IDLE;
    (void)snprintf(text, sizeof(text), "%s UPDATE %s",
                   (result == UPDATE_PIPELINE_OK ||
                    result == UPDATE_PIPELINE_SKIPPED) ? "OK" : "ERR",
                   update_pipeline_result_string(result));
    reply(&update_reply_addr, update_reply_port, text);
}
