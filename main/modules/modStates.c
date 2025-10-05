#include "modStates.h"

void modStates_init(modStates_handle *handle)
{
    handle->mutex = xSemaphoreCreateMutex();
    handle->states = 0;
}

void modStates_markState(modStates_handle *handle, device_state_t state)
{
    xSemaphoreTake(handle->mutex, portMAX_DELAY);
    handle->states |= (1 << state);
    xSemaphoreGive(handle->mutex);
}

void modStates_clearState(modStates_handle *handle, device_state_t state)
{
    xSemaphoreTake(handle->mutex, portMAX_DELAY);
    handle->states &= ~(1 << state);
    xSemaphoreGive(handle->mutex);
}

bool modStates_inState(modStates_handle *handle, device_state_t state)
{
    bool result;
    result = (handle->states & (1 << state)) != 0;
    return result;
}