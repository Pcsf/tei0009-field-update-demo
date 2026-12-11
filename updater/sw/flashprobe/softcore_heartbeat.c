#include "softcore_heartbeat.h"

#include <stdint.h>

#include "altera_avalon_pio_regs.h"
#include "intel_niosv.h"
#include "system.h"

#define SOFTWARE_HEARTBEAT_MASK (1u << 11)
#define CYCLES_PER_TOGGLE       (SOFTWARE_LED_FREQ / 2u)

static uint64_t last_toggle;
static unsigned int state;
static unsigned int toggle_count;
static unsigned int write_mismatches;
static unsigned int last_readback;
static int started;

static void write_led(unsigned int value)
{
    unsigned int expected = value ? SOFTWARE_HEARTBEAT_MASK : 0u;

    IOWR_ALTERA_AVALON_PIO_DATA(SOFTWARE_LED_BASE, expected);
    last_readback = IORD_ALTERA_AVALON_PIO_DATA(SOFTWARE_LED_BASE);
    if ((last_readback & 0xfffu) != expected) {
        write_mismatches++;
    }
}

void softcore_heartbeat_start(void)
{
    state = 0u;
    toggle_count = 0u;
    write_mismatches = 0u;
    last_readback = 0u;
    write_led(state);
    last_toggle = alt_niosv_mtime_get();
    started = 1;
}

void softcore_heartbeat_poll(void)
{
    uint64_t now;

    if (!started) {
        return;
    }
    now = alt_niosv_mtime_get();
    if ((now - last_toggle) >= CYCLES_PER_TOGGLE) {
        state ^= 1u;
        toggle_count++;
        write_led(state);
        last_toggle = now;
    }
}

unsigned int softcore_heartbeat_toggles(void)
{
    return toggle_count;
}

unsigned int softcore_heartbeat_write_mismatches(void)
{
    return write_mismatches;
}

unsigned int softcore_heartbeat_readback(void)
{
    return last_readback;
}
