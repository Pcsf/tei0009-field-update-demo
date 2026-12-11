#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#include "system.h"
#include "io.h"
#include "asmi.h"
#include "bootstate.h"
#include "control.h"
#include "arbiter.h"
#include "imgload.h"
#include "mdio.h"
#include "manifest_probe.h"
#include "network.h"
#include "softcore_heartbeat.h"
#include "staging_probe.h"
#include "tftp_probe.h"
#include "udp_echo.h"
#include "update_pipeline.h"
#include "verify_probe.h"

/* Remote update controller registers, from the generated controller's own
   decode. The register index is bits [4:2] of the word address and the two
   bits below it select which source a read comes from, so each register spans
   four words — sixteen bytes — rather than one. A written value comes back on
   source 3. */
#define RU_REG(i, src)      (RU_BASE + ((i) * 16u) + ((src) * 4u))
#define RU_BOOT_ADDRESS     4u
#define RU_WRITTEN_SOURCE   3u

/* Inside the writable window, and clear of the boot-state sector at the end of
   the device. */
#define TEST_ADDR   0x100000u

/* Fixed-width output stays explicit: reduced newlib does not promise every
   printf formatting option, and these values are hardware evidence. */
static void put_hex8(unsigned int v)
{
    static const char digits[] = "0123456789abcdef";

    putchar(digits[(v >> 4) & 0xfu]);
    putchar(digits[v & 0xfu]);
}

static void put_hex16(unsigned int v)
{
    put_hex8(v >> 8);
    put_hex8(v);
}

static void put_hex24(unsigned int v)
{
    put_hex8(v >> 16);
    put_hex8(v >> 8);
    put_hex8(v);
}

static void put_hex32(unsigned int v)
{
    put_hex8(v >> 24);
    put_hex8(v >> 16);
    put_hex8(v >> 8);
    put_hex8(v);
}

static void report(const char *what, boot_state_status_t s, const boot_state_t *bs)
{
    fputs(what, stdout);
    fputs(bootstate_describe(s), stdout);
    if (s == BOOT_STATE_OK) {
        fputs(bs->slot == BOOT_SLOT_GOLDEN ? ", slot golden, attempts "
                                           : ", slot application, attempts ", stdout);
        put_hex8(bs->attempts);
        fputs(", installed ", stdout);
        put_hex32(bs->installed_version);
        if (bs->reason == BOOT_REASON_ATTEMPTS) {
            fputs(", golden after exhausted attempts", stdout);
        }
    }
    putchar('\n');
}

/* What the arbiter does at every start: read the record, and if it cannot be
   used, say why and fall back to a factory-fresh one. Returns the record in
   use. */
static boot_state_status_t boot_state_at_start(const char *when, boot_state_t *bs)
{
    boot_state_status_t s;

    s = bootstate_read(bs);
    report(when, s, bs);

    if (s == BOOT_STATE_OK) {
        return s;
    }

    bs->slot              = BOOT_SLOT_GOLDEN;
    bs->attempts          = 0u;
    bs->reason            = BOOT_REASON_NONE;
    bs->installed_version = 0u;
    if (bootstate_write(bs) != 0) {
        puts("  degraded to factory fresh, but the rewrite failed");
        return s;
    }
    s = bootstate_read(bs);
    report("  degraded to factory fresh: ", s, bs);
    return s;
}

/* The handover is what the arbiter is for, and nothing has asked for one yet.
   Staging it here is the probe's job, not the arbiter's: it puts the board in
   the state a completed update would leave behind, so the next few starts
   exercise the attempt counter for real rather than in a simulation of it. */
static void stage_a_handover(boot_state_t *bs)
{
    if (bs->slot != BOOT_SLOT_GOLDEN || bs->reason != BOOT_REASON_NONE) {
        return;
    }
    bs->slot     = BOOT_SLOT_APPLICATION;
    bs->attempts = 0u;
    if (bootstate_write(bs) == 0) {
        puts("probe: staged a handover — the record now asks for the "
             "application image");
    }
}

/* Each degradation case is produced deliberately and then put through the same
   path a start takes, because a path that has never been taken is not evidence
   of anything. */
static void boot_state_exercise(void)
{
    boot_state_t bs;
    boot_state_status_t s;
    unsigned char damage = 0x00u;

    bs.slot              = BOOT_SLOT_APPLICATION;
    bs.attempts          = 2u;
    bs.reason            = BOOT_REASON_NONE;
    bs.installed_version = 0x00020001u;
    if (bootstate_write(&bs) != 0) {
        puts("boot state: write failed");
        return;
    }
    s = bootstate_read(&bs);
    report("boot state round trip: ", s, &bs);

    /* Programming only clears bits, so damage needs no erase. */
    if (asmi_write(0x1F0000u, &damage, 1) != 0) {
        puts("boot state: could not damage the record");
        return;
    }
    boot_state_at_start("boot state damaged: ", &bs);

    bs.slot              = BOOT_SLOT_GOLDEN;
    bs.attempts          = 0u;
    bs.reason            = BOOT_REASON_NONE;
    bs.installed_version = 0u;
    if (bootstate_write_format(&bs, 2u) != 0) {
        puts("boot state: could not write a previous format");
        return;
    }
    boot_state_at_start("boot state from a previous writer: ", &bs);
}

static void write_path_selftest(void)
{
    static const unsigned char pattern[8] = {
        0xDEu, 0xADu, 0xBEu, 0xEFu, 0x01u, 0x23u, 0x45u, 0x67u
    };
    unsigned char buf[8];
    unsigned int i;

    if (asmi_erase(TEST_ADDR) != 0 || asmi_write(TEST_ADDR, pattern, sizeof(pattern)) != 0) {
        puts("write path: the engine did not finish");
        return;
    }
    if (asmi_read(TEST_ADDR, buf, sizeof(pattern)) != 0) {
        puts("write path: read back timed out");
        return;
    }
    for (i = 0; i < sizeof(pattern); i++) {
        if (buf[i] != pattern[i]) {
            puts("write path: read back does NOT match");
            return;
        }
    }
    puts("write path: read back what was written");
}

/* Setting the boot page address proves the processor reaches the
   reconfiguration path. Triggering the reconfiguration is a separate step and
   is deliberately not done: the page holds no image, so booting it would be a
   reset into nothing. The control register is never touched. */
static void remote_update_check(void)
{
    unsigned int back;

    IOWR_32DIRECT(RU_REG(RU_BOOT_ADDRESS, 0), 0, TEST_ADDR);
    back = IORD_32DIRECT(RU_REG(RU_BOOT_ADDRESS, RU_WRITTEN_SOURCE), 0);

    fputs("boot page address: wrote ", stdout);
    put_hex24(TEST_ADDR);
    fputs(", read ", stdout);
    put_hex24(back);
    puts(back == TEST_ADDR ? " — agrees" : " — DISAGREES");
}

/* PHY reset and strapping are handled in fabric. MDIO establishes that the
   management path reaches the expected device, then restarts auto-negotiation.
   Status repeats because link can change after the first report. */
static int ethernet_phy_report(void)
{
    static int started;
    phy_status_t status;
    unsigned int attempt;

    if (!started) {
        /* The CPU reaches this point before the wrapper's 100 ms PHY reset has
           elapsed. Clause 22 frames provide the wait without relying on a HAL
           timer that is not otherwise needed by this probe. */
        for (attempt = 0; attempt < 256u; attempt++) {
            if (phy_start() == 0) {
                break;
            }
        }
        if (attempt == 256u) {
            phy_debug_t debug;

            puts("ethernet phy: no MDIO response from address 0");
            phy_debug(&debug);
            fputs("  AXI scratch ", stdout);
            put_hex32(debug.scratch);
            fputs(", MDIO write ", stdout);
            put_hex8(debug.write_register);
            fputs(", driven low/high ", stdout);
            putchar('0' + debug.driven_low);
            putchar('/');
            putchar('0' + debug.driven_high);
            putchar('\n');
            fputs("  raw PHY IDs ", stdout);
            put_hex16(debug.id1);
            putchar(':');
            put_hex16(debug.id2);
            fputs(", turnaround errors ", stdout);
            putchar('0' + debug.id1_turnaround);
            putchar('/');
            putchar('0' + debug.id2_turnaround);
            putchar('\n');
            return -1;
        }
        puts("ethernet phy: identified KSZ8081, auto-negotiation restarted");
        started = 1;
    }

    if (phy_read_status(&status) != 0) {
        puts("ethernet phy: MDIO status read failed");
        return -1;
    }

    fputs("ethernet phy: id ", stdout);
    put_hex16(status.id1);
    putchar(':');
    put_hex16(status.id2);
    fputs(", control ", stdout);
    put_hex16(status.control);
    fputs(", status ", stdout);
    put_hex16(status.status);
    fputs(", mode ", stdout);
    put_hex16(status.mode);
    puts(status.link_up ? ", link up" : ", link down");
    return status.link_up;
}

/* The report repeats rather than printing once at reset. The JTAG UART needs a
   terminal attached to receive anything, and attaching one holds the cable so
   the programmer cannot configure the device — a single startup banner is
   unobservable. The flash is exercised once per power-up rather than on every
   pass, because the device has a finite number of erase cycles in it. */
/* Which of the two images this build is. The board has to be able to say where
   it booted from without depending on a hardware encoding that has not been
   confirmed, so the two builds say so themselves. */
#ifndef RECEIVE_TEST
#define RECEIVE_TEST 0
#endif

#ifndef ARM_HANDOVER
#define ARM_HANDOVER 0
#endif

#ifndef ARBITER_PROBE
#define ARBITER_PROBE 0
#endif

#ifndef APPLICATION_HANG_BEFORE_ACCEPT
#define APPLICATION_HANG_BEFORE_ACCEPT 0
#endif

#ifndef BENCH_BYTES
#define BENCH_BYTES 0
#endif

#ifndef LOADER_MODE
#define LOADER_MODE 0
#endif

#ifndef TFTP_PROBE
#define TFTP_PROBE 0
#endif

#ifndef STAGING_PROBE
#define STAGING_PROBE 0
#endif

#ifndef PIPELINE_PROBE
#define PIPELINE_PROBE 0
#endif

/* The application slot: everything between the recovery image and the
   boot-state sector at the end of the device. */
#define SLOT_ADDR     0x100000u
#define SLOT_CAPACITY 0x0F0000u

/* Set in project.mk for the one run that exercises the trigger. */
#ifndef RECONFIGURE_ON_START
#define RECONFIGURE_ON_START 0
#endif

#ifndef PROTECTED_REGION_PROBE
#define PROTECTED_REGION_PROBE 0
#endif

#if IMAGE_IS_PAYLOAD
#define IMAGE_NAME "the field-updatable image"
#else
#define IMAGE_NAME "the recovery image"
#endif

/* Does a byte survive the trip from the host? Every value that a terminal
   might act on is in the set the host sends, so a clean result here is what
   makes a binary transfer over this link worth building. */
static void receive_test(void)
{
    unsigned int i;
    int c;

    puts("probe: send 16 bytes");
    for (i = 0; i < 16u; i++) {
        c = getchar();
        if (c < 0) {
            puts("probe: input ended early");
            return;
        }
        put_hex8((unsigned int)c & 0xffu);
        putchar(' ');
    }
    putchar('\n');
}

#ifndef CONSOLE_DIAGNOSTICS
#define CONSOLE_DIAGNOSTICS 0
#endif

static void console_configure(void)
{
#if CONSOLE_DIAGNOSTICS
    int flags = fcntl(STDOUT_FILENO, F_GETFL, 0);

    if (flags >= 0) {
        (void)fcntl(STDOUT_FILENO, F_SETFL, flags | O_NONBLOCK);
    }
#else
    /* silent_console.c resolves all output calls to no-ops before Newlib's
       JTAG-UART-backed stdio objects are extracted from the BSP library. */
#endif
}

int main(void)
{
    manifest_t manifest;
    volatile unsigned int spin;
    int exercised = 0;
    int tftp_exercised = 0;
    int pipeline_exercised = 0;
    int link_up;

    softcore_heartbeat_start();
    console_configure();
    puts("heartbeats: Nios V on D16, independent RTL on D17");

    if (APPLICATION_HANG_BEFORE_ACCEPT && arbiter_is_application_image()) {
        puts("fault injection: application halted before boot acceptance");
        for (;;) { }
    }

    {
        boot_state_t startup_state;

        if (boot_state_at_start("boot state as found: ", &startup_state) ==
            BOOT_STATE_OK && arbiter_decide(&startup_state)) {
            arbiter_reconfigure(BOOT_SLOT_APPLICATION);
            puts("arbiter: the handover did not take");
        }
    }

    for (;;) {
        arbiter_watchdog_service();
        softcore_heartbeat_poll();
#if CONSOLE_DIAGNOSTICS
        /* A detached JTAG terminal may discard this pass's diagnostics. */
        clearerr(stdout);
#endif
        puts("configuration flash probe, running " IMAGE_NAME);

        fputs("device id: 0x", stdout);
        put_hex8(asmi_device_id());
        putchar('\n');

        /* Attempting a write into the golden image to watch it be refused is
           evidence, but it is also a write attempt every loop, which buries the
           flash-activity counters the control channel reports. Gated off by
           default so those counters mean "something tried to write" rather than
           "the board is talking to itself". */
        if (PROTECTED_REGION_PROBE) {
            asmi_clear_refused();
            asmi_write(0x000000u, (const unsigned char *)"\x00", 1);
            puts(asmi_refused() ? "write to the protected region: refused"
                                : "write to the protected region: NOT refused");
            asmi_clear_refused();
        }

        remote_update_check();
        link_up = ethernet_phy_report();
        if (link_up >= 0 && network_start() == 0) {
            network_set_link(link_up);
            (void)udp_echo_start(network_netif());
            if (link_up) {
                ip_addr_t control_server;

                IP_ADDR4(&control_server, 192, 168, 1, 215);
                (void)control_start(network_netif(), &control_server);
            }
            network_report();
            printf("heartbeat: Nios V D16 toggles %u, PIO %03x, mismatches %u\n",
                   softcore_heartbeat_toggles(),
                   softcore_heartbeat_readback(),
                   softcore_heartbeat_write_mismatches());
            if (TFTP_PROBE && link_up && !tftp_exercised) {
                tftp_exercised = 1;
                if (tftp_probe_run(network_netif()) == 0 &&
                    manifest_probe_run(network_netif(), &manifest) == 0) {
                    (void)verify_probe_run(network_netif(), &manifest);
                }
            }
            control_poll();
            if (PIPELINE_PROBE && link_up && !pipeline_exercised) {
                ip_addr_t server;

                pipeline_exercised = 1;
                IP_ADDR4(&server, 192, 168, 1, 215);
                if (manifest_probe_run(network_netif(), &manifest) == 0) {
                    update_pipeline_result_t result = update_pipeline_run(
                        network_netif(), &server, &manifest, 0);
                    printf("pipeline result: %s\n",
                           update_pipeline_result_string(result));
                }
            }
        }

        if (BENCH_BYTES) {
            imgload_bench(BENCH_BYTES);
            for (;;) { for (spin = 0; spin < 5000000u; spin++) { } }
        }

        if (LOADER_MODE) {
            if (imgload_receive(SLOT_ADDR, SLOT_CAPACITY) == 0) {
                boot_state_t bs;

                /* Committing is a separate act from writing, and it comes last
                   on purpose: until the image has been read back and found
                   whole, the record must keep pointing at what still works. */
                bs.slot              = BOOT_SLOT_APPLICATION;
                bs.attempts          = 0u;
                bs.reason            = BOOT_REASON_NONE;
                bs.installed_version = 0u;
                if (bootstate_write(&bs) == 0) {
                    puts("loader: committed — the next start hands over");
                } else {
                    puts("loader: the image is in place but the record "
                         "could not be committed");
                }
            }
            for (;;) {
                for (spin = 0; spin < 5000000u; spin++) { }
            }
        }

        if (RECEIVE_TEST) {
            receive_test();
            for (spin = 0; spin < 5000000u; spin++) { }
            continue;
        }

        if (!exercised) {
            boot_state_t bs;

            if (STAGING_PROBE) {
                (void)staging_probe_run();
            }

            {
                unsigned int src;

                fputs("mode register by source:", stdout);
                for (src = 0; src < 4u; src++) {
                    putchar(' ');
                    put_hex24(arbiter_mode_source(src));
                }
                fputs(arbiter_is_application_image() ? " — application image\n"
                                                    : " — not the application image\n",
                      stdout);
            }

            arbiter_dump_registers();

            if (bootstate_read(&bs) == BOOT_STATE_OK) {
                if (ARBITER_PROBE) {
                    /* Re-arms a record that has already given up, so the
                       handover can be attempted again while diagnosed. */
                    if (ARM_HANDOVER && bs.reason != BOOT_REASON_NONE) {
                        bs.slot     = BOOT_SLOT_APPLICATION;
                        bs.attempts = 0u;
                        bs.reason   = BOOT_REASON_NONE;
                        if (bootstate_write(&bs) == 0) {
                            puts("probe: re-armed the handover");
                        }
                    }
                    if (bs.slot == BOOT_SLOT_GOLDEN &&
                        bs.reason == BOOT_REASON_NONE && bs.attempts == 0u) {
                        write_path_selftest();
                        boot_state_exercise();
                        bootstate_read(&bs);
                    }
                }

                if (ARBITER_PROBE) {
                    stage_a_handover(&bs);

                    fputs("probe: reconfigure-on-start is ", stdout);
                    putchar('0' + RECONFIGURE_ON_START);
                    putchar('\n');
                    if (RECONFIGURE_ON_START) {
                        puts("probe: reconfiguring from the factory page now");
                        arbiter_reconfigure(BOOT_SLOT_GOLDEN);
                        puts("probe: still here, so the reconfiguration did "
                             "nothing");
                    }
                } else {
                    puts("probe: destructive arbiter checks disabled");
                }
            }
            exercised = 1;
        }

        for (spin = 0; spin < 5000000u; spin++) {
            if ((spin & 0xffffu) == 0u) {
                arbiter_watchdog_service();
            }
            /* Poll often enough for two 100BASE-TX receive slots without
               turning the delay itself into five million AXI-Lite reads. */
            if ((spin & 0x3ffu) == 0u) {
                network_poll();
            }
        }
    }

    return 0;
}
