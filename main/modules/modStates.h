#ifndef MODSTATES_H
#define MODSTATES_H

#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

typedef enum
{
    STATES_FINISHED_MAIN_TASK = 0,
    STATES_ZIGBEE_INITIALIZED,
    STATES_ZIGBEE_NETWORK_JOINED,
    STATES_DARK_MODE_ENABLED,
    STATES_BUTTON_3_PRESSED,
    STATES_IDENTIFY,
} device_state_t;

typedef struct
{
    SemaphoreHandle_t mutex;
    uint32_t states; // Each bit represents a state in device_state_t
} modStates_handle;

void modStates_init(modStates_handle *handle);

void modStates_markState(modStates_handle *handle, device_state_t state);
void modStates_clearState(modStates_handle *handle, device_state_t state);

bool modStates_inState(modStates_handle *handle, device_state_t state);

#endif // MODSTATES_H