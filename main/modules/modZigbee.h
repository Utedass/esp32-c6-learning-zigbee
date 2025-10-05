#ifndef MODZIGBEE_H
#define MODZIGBEE_H

#include "modStates.h"

void modZigbee_init(modStates_handle *states);

void modZigbee_reset(void);
void modZigbee_join_network(void);

void modZigbee_send_onoff_command(bool on);

#endif // MODZIGBEE_H