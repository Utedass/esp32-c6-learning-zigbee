#include "modButtons.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "modZigbee.h"

static const char *TAG = "modButtons";

static modStates_handle *system_states;

#define BUTTON_ONBOARD GPIO_NUM_9
#define BUTTON_2 GPIO_NUM_0
#define BUTTON_3 GPIO_NUM_1

static bool button_onboard_last_state = 0;
static bool button_2_last_state = 0;
static bool button_3_last_state = 0;

static void button_task(void *pvParameter)
{
    // Configure buttons here, using GPIOs and interrupts as needed
    gpio_set_direction(BUTTON_ONBOARD, GPIO_MODE_INPUT);
    gpio_set_direction(BUTTON_2, GPIO_MODE_INPUT);
    gpio_set_direction(BUTTON_3, GPIO_MODE_INPUT);

    while (1)
    {
        // Poll button states or handle interrupts
        bool button_onboard_state = gpio_get_level(BUTTON_ONBOARD);
        bool button_2_state = gpio_get_level(BUTTON_2);
        bool button_3_state = gpio_get_level(BUTTON_3);

        // Example: Update system states based on button events
        if (button_onboard_state != button_onboard_last_state)
        {
            if (button_onboard_state == 0)
            {
                // Button pressed
                ESP_LOGI(TAG, "Onboard button pressed");
                if (modStates_inState(system_states, STATES_DARK_MODE_ENABLED))
                {
                    modStates_clearState(system_states, STATES_DARK_MODE_ENABLED);
                }
                else
                {
                    modStates_markState(system_states, STATES_DARK_MODE_ENABLED);
                }
            }
            button_onboard_last_state = button_onboard_state;
        }

        if (button_2_state != button_2_last_state)
        {
            if (button_2_state == 1)
            {
                // Button pressed
                ESP_LOGI(TAG, "Button 2 pressed");
                // Update system state or perform action
                if (modStates_inState(system_states, STATES_ZIGBEE_NETWORK_JOINED))
                {
                    modZigbee_reset();
                }
                else if (modStates_inState(system_states, STATES_ZIGBEE_INITIALIZED))
                {
                    modZigbee_join_network();
                }
            }
            button_2_last_state = button_2_state;
        }

        if (button_3_state != button_3_last_state)
        {
            if (button_3_state == 1)
            {
                // Button pressed
                ESP_LOGI(TAG, "Button 3 pressed");
                // Update system state or perform action
                if (!modStates_inState(system_states, STATES_BUTTON_3_PRESSED))
                {
                    modZigbee_send_onoff_command(true);
                    modStates_markState(system_states, STATES_BUTTON_3_PRESSED);
                }
                else
                {
                    modZigbee_send_onoff_command(false);
                    modStates_clearState(system_states, STATES_BUTTON_3_PRESSED);
                }
            }
            button_3_last_state = button_3_state;
        }

        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

void modButtons_init(modStates_handle *states)
{
    // Initialize buttons here, using GPIOs and interrupts as needed
    // Use the states handle to update system states based on button events
    system_states = states;
    xTaskCreate(&button_task, "button_task", 2048, NULL, 5, NULL);
}