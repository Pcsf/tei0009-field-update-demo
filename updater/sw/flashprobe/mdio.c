#include "system.h"
#include "io.h"
#include "mdio.h"

/* LiteEth's generated PHY CSRs. The write register is three bits:
   bit 0 MDC, bit 1 output enable, bit 2 MDIO output data. */
#define SCRATCH_OFFSET    0x0004u
#define MDIO_WRITE_OFFSET 0x0804u
#define MDIO_READ_OFFSET  0x0808u

#define MDIO_MDC  0x1u
#define MDIO_OE   0x2u
#define MDIO_DATA 0x4u

#define PHY_ADDRESS       0u
#define PHY_REG_CONTROL   0u
#define PHY_REG_STATUS    1u
#define PHY_REG_ID1       2u
#define PHY_REG_ID2       3u
#define PHY_REG_OMSO      0x16u

#define PHY_CONTROL_LOOPBACK   0x4000u
#define PHY_CONTROL_AN_ENABLE  0x1000u
#define PHY_CONTROL_POWER_DOWN 0x0800u
#define PHY_CONTROL_ISOLATE    0x0400u
#define PHY_CONTROL_RESTART_AN 0x0200u
#define PHY_STATUS_LINK        0x0004u

#define PHY_OMSO_FACTORY_TEST  0x8000u
#define PHY_OMSO_NAND_TREE_ON  0x0020u
#define PHY_OMSO_RMII_OVERRIDE 0x0002u
#define PHY_OMSO_MII_OVERRIDE  0x0001u

static void mdio_delay(void)
{
    volatile unsigned int i;

    /* At 25 MHz this keeps each half-cycle comfortably above Clause 22's
       200 ns minimum. Bus writes add more margin. */
    for (i = 0; i < 32u; i++) {
        __asm__ volatile ("nop");
    }
}

static void mdio_lines(unsigned int clock, unsigned int drive,
                       unsigned int data)
{
    unsigned int value = 0u;

    if (clock) {
        value |= MDIO_MDC;
    }
    if (drive) {
        value |= MDIO_OE;
    }
    if (data) {
        value |= MDIO_DATA;
    }
    IOWR_32DIRECT(LITEETH_BASE, MDIO_WRITE_OFFSET, value);
}

static void mdio_output_bit(unsigned int bit)
{
    mdio_lines(0u, 1u, bit);
    mdio_delay();
    mdio_lines(1u, 1u, bit);
    mdio_delay();
    mdio_lines(0u, 1u, bit);
}

static unsigned int mdio_input_bit(void)
{
    unsigned int bit;

    /* The PHY changes MDIO after MDC falls. Sample while the clock is low,
       then provide the rising and falling edges for the next bit. Sampling
       after the rising edge shifts every register left by one. */
    bit = IORD_32DIRECT(LITEETH_BASE, MDIO_READ_OFFSET) & 1u;
    mdio_lines(1u, 0u, 0u);
    mdio_delay();
    mdio_lines(0u, 0u, 0u);
    mdio_delay();
    return bit;
}

static unsigned int mdio_turnaround(void)
{
    unsigned int turnaround;

    mdio_lines(0u, 0u, 0u);
    mdio_delay();
    mdio_lines(1u, 0u, 0u);
    mdio_delay();
    mdio_lines(0u, 0u, 0u);
    mdio_delay();
    turnaround = IORD_32DIRECT(LITEETH_BASE, MDIO_READ_OFFSET) & 1u;
    mdio_lines(1u, 0u, 0u);
    mdio_delay();
    mdio_lines(0u, 0u, 0u);
    mdio_delay();
    return turnaround;
}

static void mdio_output_field(unsigned int value, unsigned int bits)
{
    unsigned int mask = 1u << (bits - 1u);

    while (mask != 0u) {
        mdio_output_bit(value & mask);
        mask >>= 1;
    }
}

static void mdio_begin(unsigned int operation, unsigned int reg)
{
    unsigned int i;

    for (i = 0; i < 32u; i++) {
        mdio_output_bit(1u);
    }
    mdio_output_field(1u, 2u);          /* start: 01 */
    mdio_output_field(operation, 2u);
    mdio_output_field(PHY_ADDRESS, 5u);
    mdio_output_field(reg, 5u);
}

static void mdio_idle(void)
{
    /* MDC may stop between transactions. Keep MDIO driven high so the bus is
       in its defined idle state even if no external pull-up is fitted. */
    mdio_lines(0u, 1u, 1u);
}

static int mdio_read(unsigned int reg, unsigned int *value)
{
    unsigned int i;
    unsigned int turnaround;
    unsigned int data = 0u;

    mdio_begin(2u, reg);                /* read opcode: 10 */
    turnaround = mdio_turnaround();     /* Z0, PHY drives the second bit low */
    for (i = 0; i < 16u; i++) {
        data = (data << 1) | mdio_input_bit();
    }
    mdio_idle();

    *value = data;
    return turnaround != 0u ? -1 : 0;
}

static void mdio_write(unsigned int reg, unsigned int value)
{
    mdio_begin(1u, reg);                /* write opcode: 01 */
    mdio_output_field(2u, 2u);          /* turnaround: 10 */
    mdio_output_field(value, 16u);
    mdio_idle();
}

void phy_debug(phy_debug_t *debug)
{
    debug->scratch = IORD_32DIRECT(LITEETH_BASE, SCRATCH_OFFSET);

    mdio_lines(0u, 1u, 0u);
    mdio_delay();
    debug->driven_low = IORD_32DIRECT(LITEETH_BASE, MDIO_READ_OFFSET) & 1u;
    mdio_lines(0u, 1u, 1u);
    mdio_delay();
    debug->driven_high = IORD_32DIRECT(LITEETH_BASE, MDIO_READ_OFFSET) & 1u;
    debug->write_register = IORD_32DIRECT(LITEETH_BASE, MDIO_WRITE_OFFSET);
    mdio_idle();

    debug->id1_turnaround = mdio_read(PHY_REG_ID1, &debug->id1) != 0;
    debug->id2_turnaround = mdio_read(PHY_REG_ID2, &debug->id2) != 0;
}

int phy_start(void)
{
    unsigned int control;
    unsigned int id1;
    unsigned int id2;
    unsigned int mode;

    if (mdio_read(PHY_REG_ID1, &id1) != 0 ||
        mdio_read(PHY_REG_ID2, &id2) != 0 ||
        id1 != 0x0022u || (id2 & 0xfff0u) != 0x1560u ||
        mdio_read(PHY_REG_OMSO, &mode) != 0) {
        return -1;
    }

    /* On the KSZ8081MNX, factory-test mode is strapped from TXC. The RefKit
       has no pull-down there because TXC is normally a PHY output. Clear the
       sampled factory-test and NAND-tree bits explicitly, then select MII over
       RMII; otherwise copper link and MDIO work while normal MII traffic does
       not. */
    mode &= ~(PHY_OMSO_FACTORY_TEST | PHY_OMSO_NAND_TREE_ON |
              PHY_OMSO_RMII_OVERRIDE);
    mode |= PHY_OMSO_MII_OVERRIDE;
    mdio_write(PHY_REG_OMSO, mode);

    if (mdio_read(PHY_REG_CONTROL, &control) != 0) {
        return -1;
    }
    control &= ~(PHY_CONTROL_LOOPBACK | PHY_CONTROL_POWER_DOWN |
                 PHY_CONTROL_ISOLATE);
    control |= PHY_CONTROL_AN_ENABLE | PHY_CONTROL_RESTART_AN;
    mdio_write(PHY_REG_CONTROL, control);
    return 0;
}

int phy_read_status(phy_status_t *status)
{
    unsigned int first_status;

    if (mdio_read(PHY_REG_ID1, &status->id1) != 0 ||
        mdio_read(PHY_REG_ID2, &status->id2) != 0 ||
        mdio_read(PHY_REG_CONTROL, &status->control) != 0 ||
        mdio_read(PHY_REG_OMSO, &status->mode) != 0 ||
        mdio_read(PHY_REG_STATUS, &first_status) != 0 ||
        mdio_read(PHY_REG_STATUS, &status->status) != 0) {
        return -1;
    }

    status->link_up = (status->status & PHY_STATUS_LINK) != 0u;
    return 0;
}
