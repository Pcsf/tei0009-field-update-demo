#ifndef MDIO_H
#define MDIO_H

/* Clause 22 management for the KSZ8081 at PHY address zero. */
typedef struct {
    unsigned int scratch;
    unsigned int write_register;
    unsigned int driven_low;
    unsigned int driven_high;
    unsigned int id1;
    unsigned int id2;
    unsigned int id1_turnaround;
    unsigned int id2_turnaround;
} phy_debug_t;

typedef struct {
    unsigned int id1;
    unsigned int id2;
    unsigned int control;
    unsigned int status;
    unsigned int mode;
    int link_up;
} phy_status_t;

/* Identifies the PHY and restarts auto-negotiation once. Returns zero when the
   PHY acknowledged every transaction. */
int phy_start(void);

/* Captures the AXI-Lite and MDIO line state without interpreting it. */
void phy_debug(phy_debug_t *debug);

/* Reads current state. The basic status register is read twice because its link
   bit is latch-low. */
int phy_read_status(phy_status_t *status);

#endif
