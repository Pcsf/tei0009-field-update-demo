#ifndef BOOTSTATE_H
#define BOOTSTATE_H

/* The record the arbiter reads at every boot to decide which image to run.
   Its on-flash layout is an interface, so it is serialised byte by byte rather
   than cast from a struct, and it carries its own format number so a later
   layout is a version bump rather than a silent misread. Layout is in
   doc/icd_flash_map.org. */

#define BOOT_SLOT_GOLDEN      0u
#define BOOT_SLOT_APPLICATION 1u

/* Why the board is running golden rather than the application image. It lives
   in the record because a console message does not survive the reset that
   carries out the decision, and the board still has to be able to say why. */
#define BOOT_REASON_NONE      0u
#define BOOT_REASON_ATTEMPTS  1u
#define BOOT_REASON_OPERATOR  2u

typedef struct {
    unsigned int slot;              /* which image the arbiter should run */
    unsigned int attempts;          /* handovers begun without success */
    unsigned int reason;            /* why golden is running, if it is */
    unsigned int installed_version; /* last committed manifest claim */
} boot_state_t;

/* Why the record in flash could not be used. Reported separately because they
   mean different things: nothing has ever been written here, something damaged
   what was written, or the writer was a newer version of this program. */
typedef enum {
    BOOT_STATE_OK = 0,
    BOOT_STATE_ABSENT,
    BOOT_STATE_CORRUPT,
    BOOT_STATE_OLDER_FORMAT,
    BOOT_STATE_FUTURE_FORMAT,
    BOOT_STATE_UNREADABLE
} boot_state_status_t;

boot_state_status_t bootstate_read(boot_state_t *out);
int                 bootstate_write(const boot_state_t *in);

/* Writes a well-formed record carrying an arbitrary format number. It exists
   so the degradation path can be exercised against a record this program could
   not otherwise have produced. */
int                 bootstate_write_format(const boot_state_t *in, unsigned int format);
const char         *bootstate_describe(boot_state_status_t s);

#endif
