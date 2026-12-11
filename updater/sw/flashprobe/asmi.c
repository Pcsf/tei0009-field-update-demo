#include "system.h"
#include "io.h"
#include "asmi.h"

#define ASMI_CTRL   0
#define ASMI_ADDR   1
#define ASMI_STATUS 2
#define ASMI_DATA   3
#define ASMI_RDID   4

#define CMD_READ     (1u << 0)
#define CMD_WREN     (1u << 1)
#define CMD_WRITE    (1u << 2)
#define CMD_ERASE    (1u << 3)
#define CMD_RDID     (1u << 4)
#define CMD_CLR_REF  (1u << 6)
#define CMD_WREN_CLR (1u << 7)

#define ST_BUSY       (1u << 0)
#define ST_BYTE_READY (1u << 1)
#define ST_REFUSED    (1u << 4)

/* A register access is a few cycles; an erase is a device-level operation
   measured in hundreds of milliseconds. */
#define SPIN_FAST   1000000u
#define SPIN_ERASE  200000000u

/* The BSP names the macro after the instance, not the component. */
#define REG(i) (ASMI_BRIDGE_BASE + ((i) * 4))

static unsigned int erase_attempt_count;
static unsigned int write_attempt_count;

static unsigned int reg_rd(unsigned int i)         { return IORD_32DIRECT(REG(i), 0); }
static void reg_wr(unsigned int i, unsigned int v) { IOWR_32DIRECT(REG(i), 0, v); }

static int wait_idle(unsigned int limit)
{
    unsigned int i;

    for (i = 0; i < limit; i++) {
        if ((reg_rd(ASMI_STATUS) & ST_BUSY) == 0u) {
            return 0;
        }
    }
    return -1;
}

/* One command per byte. The address is written once; the wrapper advances it. */
int asmi_read(unsigned int addr, unsigned char *buf, unsigned int n)
{
    unsigned int i;
    unsigned int spin;

    reg_wr(ASMI_ADDR, addr);

    for (i = 0; i < n; i++) {
        reg_wr(ASMI_CTRL, CMD_READ);

        for (spin = 0; spin < SPIN_FAST; spin++) {
            if (reg_rd(ASMI_STATUS) & ST_BYTE_READY) {
                break;
            }
        }
        if (spin == SPIN_FAST) {
            return -1;
        }
        buf[i] = (unsigned char)(reg_rd(ASMI_DATA) & 0xffu);
    }

    return 0;
}

/* Write enable is a level the engine samples when it latches the address, the
   page data and the command, so it is raised for the whole sequence. */
int asmi_erase(unsigned int addr)
{
    int rc;

    erase_attempt_count++;
    reg_wr(ASMI_CTRL, CMD_WREN);
    reg_wr(ASMI_ADDR, addr);
    reg_wr(ASMI_CTRL, CMD_ERASE);

    rc = wait_idle(SPIN_ERASE);
    reg_wr(ASMI_CTRL, CMD_WREN_CLR);
    return rc;
}

int asmi_write(unsigned int addr, const unsigned char *buf, unsigned int n)
{
    unsigned int i;
    int rc;

    write_attempt_count++;
    reg_wr(ASMI_CTRL, CMD_WREN);
    reg_wr(ASMI_ADDR, addr);

    for (i = 0; i < n; i++) {
        reg_wr(ASMI_DATA, buf[i]);
    }
    reg_wr(ASMI_CTRL, CMD_WRITE);

    rc = wait_idle(SPIN_ERASE);
    reg_wr(ASMI_CTRL, CMD_WREN_CLR);
    return rc;
}

int asmi_refused(void)
{
    return (reg_rd(ASMI_STATUS) & ST_REFUSED) ? 1 : 0;
}

void asmi_clear_refused(void)
{
    reg_wr(ASMI_CTRL, CMD_CLR_REF);
}

unsigned int asmi_erase_attempts(void)
{
    return erase_attempt_count;
}

unsigned int asmi_write_attempts(void)
{
    return write_attempt_count;
}

unsigned int asmi_device_id(void)
{
    reg_wr(ASMI_CTRL, CMD_RDID);
    if (wait_idle(SPIN_FAST) != 0) {
        return 0xffffffffu;
    }
    return reg_rd(ASMI_RDID) & 0xffu;
}
