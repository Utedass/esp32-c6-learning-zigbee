/* Blink Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <stdio.h>

#include "modStates.h"
#include "modLED.h"
#include "modZigbee.h"
#include "modButtons.h"

#include "esp_console.h"

static modStates_handle system_states;

void app_main(void)
{
    modStates_init(&system_states);
    modLED_init(&system_states);
    modZigbee_init(&system_states);
    modButtons_init(&system_states);

    /*

    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_config.prompt = ">";
    repl_config.max_cmdline_length = 512;
    esp_console_register_help_command();
    esp_console_dev_usb_serial_jtag_config_t hw_config = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&hw_config, &repl_config, &repl));
    esp_console_start_repl(repl);
    */

    modStates_markState(&system_states, STATES_FINISHED_MAIN_TASK);
}
