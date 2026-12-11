#include <stdio.h>
#include "system.h"
#include "io.h"
#include "arbiter.h"
#include "bootstate.h"

/* Remote update controller: register index is bits [4:2] of the word address,
   the two below it select the read source. */
#define RU_REG(i, src)    (RU_BASE + ((i) * 16u) + ((src) * 4u))
#define RU_CURRENT_MODE   0u
#define RU_BOOT_ADDRESS     4u
#define RU_EARLY_CONFDONE   1u
#define RU_WATCHDOG_TIMEOUT 2u
#define RU_WATCHDOG_EN      3u
/* The control register is the one place a write does something rather than
   setting something: 0x70 resets the watchdog timer, 0x74 starts the
   reconfiguration. */
#define RU_CONTROL_RESET_TIMER (RU_BASE + 0x70u)
#define RU_CONTROL_RECONFIG    (RU_BASE + 0x74u)
#define RU_WRITTEN_SOURCE 3u

#define RECOVERY_PAGE_ADDR          0x000020u
#define APPLICATION_PAGE_ADDR       0x100000u
#define APPLICATION_WATCHDOG_COUNT  0x800u

/* Register 0 source 0 reports the current configuration mode. Source 3 is the
   write-back source for writable parameters, but this register is read-only;
   it stays zero even when sources 0..2 report application mode. */
#define RU_CURRENT_SOURCE    0u
#define MODE_APPLICATION_BIT 0x1u

static int arbiter_hand_over(boot_state_t *bs);
static unsigned int watchdog_service_count;

unsigned int arbiter_raw_mode(void)
{
    return IORD_32DIRECT(RU_REG(RU_CURRENT_MODE, RU_CURRENT_SOURCE), 0);
}

unsigned int arbiter_mode_source(unsigned int src)
{
    return IORD_32DIRECT(RU_REG(RU_CURRENT_MODE, src), 0);
}

static void put_hex8_local(unsigned int v)
{
    static const char digits[] = "0123456789abcdef";

    putchar(digits[(v >> 4) & 0xfu]);
    putchar(digits[v & 0xfu]);
}

void arbiter_dump_registers(void)
{
    unsigned int reg;
    unsigned int src;
    unsigned int v;

    puts("controller registers, by read source 0..3:");
    for (reg = 0; reg < 8u; reg++) {
        fputs("  reg ", stdout);
        putchar('0' + (char)reg);
        fputs(":", stdout);
        for (src = 0; src < 4u; src++) {
            v = IORD_32DIRECT(RU_REG(reg, src), 0);
            fputs(" ", stdout);
            put_hex8_local(v >> 16);
            put_hex8_local(v >> 8);
            put_hex8_local(v);
        }
        putchar('\n');
    }
}

int arbiter_is_application_image(void)
{
    return (arbiter_raw_mode() & MODE_APPLICATION_BIT) ? 1 : 0;
}

/* An application handover arms the user watchdog before setting the address;
   a recovery handover disables it. The application accepts its trial by
   reaching arbiter_decide(), then keeps the timer alive from its main loop.

   The boot address register holds bits [23:2] of a 24-bit byte address, so the
   address goes in as itself with the low two bits clear. Previous-boot-address
   sources report it shifted up by two: 0x100000 reads back as 0x400000.

   Early CONF_DONE is set on the vendor's recommendation; it changes the error
   status a failed configuration leaves behind. */
void arbiter_reconfigure(unsigned int slot)
{
    unsigned int byte_addr = RECOVERY_PAGE_ADDR;

    if (slot == BOOT_SLOT_APPLICATION) {
        byte_addr = APPLICATION_PAGE_ADDR;
        IOWR_32DIRECT(RU_REG(RU_WATCHDOG_TIMEOUT, 0), 0,
                      APPLICATION_WATCHDOG_COUNT);
        IOWR_32DIRECT(RU_REG(RU_WATCHDOG_EN, 0), 0, 1u);
    } else {
        IOWR_32DIRECT(RU_REG(RU_WATCHDOG_EN, 0), 0, 0u);
    }
    IOWR_32DIRECT(RU_REG(RU_EARLY_CONFDONE, 0), 0, 1u);
    IOWR_32DIRECT(RU_REG(RU_BOOT_ADDRESS, 0), 0, byte_addr & ~3u);
    IOWR_32DIRECT(RU_CONTROL_RECONFIG, 0, 1u);
}

int arbiter_decide(boot_state_t *bs)
{
    if (arbiter_is_application_image()) {
        /* Buy a full interval before the boot-state sector erase. */
        IOWR_32DIRECT(RU_CONTROL_RESET_TIMER, 0, 1u);

        /* Being here at all is the success the counter was waiting for. */
        if (bs->attempts != 0u || bs->reason != BOOT_REASON_NONE) {
            bs->attempts = 0u;
            bs->reason   = BOOT_REASON_NONE;
            bootstate_write(bs);
        }
        puts("arbiter: running the application image");
        return 0;
    }

    if (bs->slot == BOOT_SLOT_APPLICATION) {
        return arbiter_hand_over(bs);
    }

    puts("arbiter: running golden, and the record asks for golden");
    if (bs->reason == BOOT_REASON_ATTEMPTS) {
        puts("arbiter: golden is running because the application image "
             "did not come back");
    } else if (bs->reason == BOOT_REASON_OPERATOR) {
        puts("arbiter: golden is running because an operator asked for it");
    }
    return 0;
}

void arbiter_watchdog_service(void)
{
    if (arbiter_is_application_image()) {
        IOWR_32DIRECT(RU_CONTROL_RESET_TIMER, 0, 1u);
        watchdog_service_count++;
    }
}

unsigned int arbiter_watchdog_service_count(void)
{
    return watchdog_service_count;
}

/* Counting the handover before making it is what makes an image that never
   returns cost one attempt rather than an endless loop: nothing after this
   point is guaranteed to run again. */
static int arbiter_hand_over(boot_state_t *bs)
{
    if (bs->attempts >= BOOT_ATTEMPTS_MAX) {
        bs->slot     = BOOT_SLOT_GOLDEN;
        bs->attempts = 0u;
        bs->reason   = BOOT_REASON_ATTEMPTS;
        if (bootstate_write(bs) != 0) {
            puts("arbiter: falling back to golden, but the record write failed");
            return 0;
        }
        puts("arbiter: the application image used up its attempts; "
             "falling back to golden");
        return 0;
    }

    bs->attempts++;
    if (bootstate_write(bs) != 0) {
        puts("arbiter: could not record the attempt; not handing over");
        return 0;
    }

    fputs("arbiter: handing over to the application image, attempt ", stdout);
    putchar('0' + (char)bs->attempts);
    fputs(" of ", stdout);
    putchar('0' + BOOT_ATTEMPTS_MAX);
    putchar('\n');
    return 1;
}
