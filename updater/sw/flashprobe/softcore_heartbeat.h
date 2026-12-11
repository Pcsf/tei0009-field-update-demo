#ifndef TEI0009_SOFTCORE_HEARTBEAT_H
#define TEI0009_SOFTCORE_HEARTBEAT_H

void softcore_heartbeat_start(void);
void softcore_heartbeat_poll(void);
unsigned int softcore_heartbeat_toggles(void);
unsigned int softcore_heartbeat_write_mismatches(void);
unsigned int softcore_heartbeat_readback(void);

#endif
