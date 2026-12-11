#ifndef ARBITER_H
#define ARBITER_H

#include "bootstate.h"

/* How many handovers to the application slot may begin without one of them
   coming back and saying it worked. */
#define BOOT_ATTEMPTS_MAX 3u

/* The one place the role is decided. Asked as "am I the update image", never
   as "am I not golden": the two are the same only while there are exactly two
   images, and the demo this is ported from shipped that defect in two files at
   once. Every caller phrases its own question in terms of this. */
int arbiter_is_application_image(void);

/* What the raw hardware register says, for the log. The encoding of the
   application case is settled by observing a board that has actually booted
   from the application page; until then this is the value, not a verdict. */
unsigned int arbiter_raw_mode(void);

/* The same register at each of the four read sources, so the encoding can be
   settled by comparing a JTAG-configured board against one that booted from
   the application page. */
unsigned int arbiter_mode_source(unsigned int src);

/* Every controller register at every read source. After a reconfiguration that
   did not land where it was aimed, this is where the reason is: the sources
   other than the one carrying what was written hold the state the controller
   came through. */
void arbiter_dump_registers(void);

/* Runs the decision a start has to make and leaves the record consistent with
   it. Returns non-zero if the caller should hand over to the application
   image. */
int arbiter_decide(boot_state_t *bs);

/* Selects a boot-state slot and restarts configuration. An application trial
   is watchdog-bounded. Does not return when reconfiguration works. */
void arbiter_reconfigure(unsigned int slot);

/* Keeps an accepted application alive. Recovery needs no service because its
   handover disables the watchdog. */
void arbiter_watchdog_service(void);
unsigned int arbiter_watchdog_service_count(void);

#endif
