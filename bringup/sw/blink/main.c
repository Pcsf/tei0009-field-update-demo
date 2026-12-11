#include <stdio.h>
#include "system.h"
#include "altera_avalon_pio_regs.h"

// Nothing is printed inside the loop. The JTAG UART blocks when its buffer
// fills and no host is reading, so a print here stops the program a few seconds
// after reset whenever nios2-terminal is not attached — the LEDs freeze in
// whatever state they were last written and the board looks dead.
//
// One line at startup fits the buffer and survives. A design that needs to log
// continuously needs a non-blocking policy first; that belongs in an interface
// contract, not in a bring-up.
int main(void)
{
    unsigned int phase = 0;

    printf("TEI0009 bring-up: Nios II alive\n");

    for (;;) {
        volatile unsigned int i;

        IOWR_ALTERA_AVALON_PIO_DATA(LED_BASE, (phase++ & 1u) ? 0x0fff : 0x0000);

        for (i = 0; i < 1500000u; i++) { }
    }

    return 0;
}
