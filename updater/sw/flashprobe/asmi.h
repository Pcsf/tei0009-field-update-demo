#ifndef ASMI_H
#define ASMI_H

/* Access to the configuration device through the ASMI Avalon wrapper.
   Every write passes the wrapper's window guard, which is a generic and not a
   register, so there is no argument here that can defeat it. */

int  asmi_read(unsigned int addr, unsigned char *buf, unsigned int n);
int  asmi_erase(unsigned int addr);
int  asmi_write(unsigned int addr, const unsigned char *buf, unsigned int n);

/* Non-zero if the last write or erase was refused for being outside the
   window. The flag is sticky until cleared. */
int  asmi_refused(void);
void asmi_clear_refused(void);

unsigned int asmi_device_id(void);

/* Monotonic software-side tripwires used to prove a pre-write abort did not
   issue any erase or program operation through the only EPCQ accessor. */
unsigned int asmi_erase_attempts(void);
unsigned int asmi_write_attempts(void);

#endif
