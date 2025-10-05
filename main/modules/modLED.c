#include "modLED.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "led_strip.h"
#include "sdkconfig.h"

static const char *TAG = "modLED";

/* Use project configuration menu (idf.py menuconfig) to choose the GPIO to blink,
   or you can edit the following line and set a number here.
*/
#define BLINK_GPIO CONFIG_BLINK_GPIO
#define BLINK_PERIOD_FAST 100
#define BLINK_PERIOD_SLOW 1000
#define BLINK_PERIOD_FLASH 10

#define FULL_INTENSITY 10

static bool led_initialized = false;

typedef enum
{
    LED_PATTERN_OFF = 0,

    LED_PATTERN_MONO_FAST,
    LED_PATTERN_MONO_SLOW,
    LED_PATTERN_MONO_STEADY,
    LED_PATTERN_MONO_BREATHING,
    LED_PATTERN_MONO_DOUBLE_FLASH,
    LED_PATTERN_MONO_TRIPLE_FLASH,
    LED_PATTERN_MONO_QUAD_FLASH,
    LED_PATTERN_MONO_PENTA_FLASH,

    LED_PATTERN_RGB_RED_FAST,
    LED_PATTERN_RGB_GREEN_FAST,
    LED_PATTERN_RGB_BLUE_FAST,
    LED_PATTERN_RGB_RED_SLOW,
    LED_PATTERN_RGB_GREEN_SLOW,
    LED_PATTERN_RGB_BLUE_SLOW,
    LED_PATTERN_RGB_RED_STEADY,
    LED_PATTERN_RGB_GREEN_STEADY,
    LED_PATTERN_RGB_BLUE_STEADY,
    LED_PATTERN_RGB_RED_FLASH,
    LED_PATTERN_RGB_GREEN_FLASH,
    LED_PATTERN_RGB_BLUE_FLASH,

    LED_PATTERN_RGB_BLUE_RED_FAST,
} led_pattern_t;

#ifdef CONFIG_BLINK_LED_STRIP

static led_strip_handle_t led_strip;
modStates_handle *system_states;

led_pattern_t current_pattern = LED_PATTERN_OFF;

void run_pattern(void)
{
    switch (current_pattern)
    {
    case LED_PATTERN_OFF:
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
        break;

    case LED_PATTERN_RGB_BLUE_STEADY:
        led_strip_set_pixel(led_strip, 0, 0, 0, FULL_INTENSITY);
        led_strip_refresh(led_strip);
        break;

    case LED_PATTERN_RGB_BLUE_SLOW:
        led_strip_set_pixel(led_strip, 0, 0, 0, FULL_INTENSITY);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_SLOW / portTICK_PERIOD_MS);
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_SLOW / portTICK_PERIOD_MS);
        break;

    case LED_PATTERN_RGB_GREEN_SLOW:
        led_strip_set_pixel(led_strip, 0, FULL_INTENSITY, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_SLOW / portTICK_PERIOD_MS);
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_SLOW / portTICK_PERIOD_MS);
        break;

    case LED_PATTERN_RGB_BLUE_RED_FAST:
        led_strip_set_pixel(led_strip, 0, 0, 0, FULL_INTENSITY);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FAST / portTICK_PERIOD_MS);
        led_strip_set_pixel(led_strip, 0, 0, FULL_INTENSITY, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FAST / portTICK_PERIOD_MS);
        break;

    case LED_PATTERN_RGB_BLUE_FAST:
        led_strip_set_pixel(led_strip, 0, 0, 0, FULL_INTENSITY);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FAST / portTICK_PERIOD_MS);
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FAST / portTICK_PERIOD_MS);
        break;

    case LED_PATTERN_RGB_BLUE_FLASH:
        led_strip_set_pixel(led_strip, 0, 0, 0, FULL_INTENSITY);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FLASH / portTICK_PERIOD_MS);
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_SLOW / portTICK_PERIOD_MS);
        break;

    case LED_PATTERN_RGB_GREEN_FAST:
        led_strip_set_pixel(led_strip, 0, FULL_INTENSITY, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FAST / portTICK_PERIOD_MS);
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
        vTaskDelay(BLINK_PERIOD_FAST / portTICK_PERIOD_MS);
        break;

    default:
        led_strip_set_pixel(led_strip, 0, 0, 0, 0);
        led_strip_refresh(led_strip);
    }
}

void configure_led(void)
{
    ESP_LOGI(TAG, "Example configured to blink addressable LED!");
    /* LED strip initialization with the GPIO and pixels number*/
    led_strip_config_t strip_config = {
        .strip_gpio_num = BLINK_GPIO,
        .max_leds = 1, // at least one LED on board
    };
#if CONFIG_BLINK_LED_STRIP_BACKEND_RMT
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
#elif CONFIG_BLINK_LED_STRIP_BACKEND_SPI
    led_strip_spi_config_t spi_config = {
        .spi_bus = SPI2_HOST,
        .flags.with_dma = true,
    };
    ESP_ERROR_CHECK(led_strip_new_spi_device(&strip_config, &spi_config, &led_strip));
#else
#error "unsupported LED strip backend"
#endif
    /* Set all LED off to clear all pixels */
    led_strip_clear(led_strip);
}

#elif CONFIG_BLINK_LED_GPIO

void run_pattern(void)
{
    /* Set the GPIO level according to the state (LOW or HIGH)*/
    gpio_set_level(BLINK_GPIO, s_led_state);
}

void configure_led(void)
{
    ESP_LOGI(TAG, "Example configured to blink GPIO LED!");
    gpio_reset_pin(BLINK_GPIO);
    /* Set the GPIO as a push/pull output */
    gpio_set_direction(BLINK_GPIO, GPIO_MODE_OUTPUT);
}

#else
#error "unsupported LED type"
#endif

static void led_task(void *pvParameter)
{
    /* Configure the peripheral according to the LED type */
    configure_led();

    while (1)
    {
        // Determine LED behavior based on system state
        if (modStates_inState(system_states, STATES_IDENTIFY))
        {
            current_pattern = LED_PATTERN_RGB_GREEN_FAST;
        }
        else if (modStates_inState(system_states, STATES_DARK_MODE_ENABLED))
        {
            current_pattern = LED_PATTERN_OFF;
        }
        else if (modStates_inState(system_states, STATES_ZIGBEE_NETWORK_JOINED))
        {
            current_pattern = LED_PATTERN_RGB_GREEN_SLOW;
        }
        else if (modStates_inState(system_states, STATES_ZIGBEE_INITIALIZED))
        {
            current_pattern = LED_PATTERN_RGB_BLUE_RED_FAST;
        }
        else if (modStates_inState(system_states, STATES_FINISHED_MAIN_TASK))
        {
            current_pattern = LED_PATTERN_RGB_BLUE_FAST;
        }
        else
        {
            current_pattern = LED_PATTERN_RGB_BLUE_FLASH;
        }

        run_pattern();

        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
}

void modLED_init(modStates_handle *states)
{
    if (led_initialized)
        return;

    system_states = states;

    xTaskCreate(led_task, "led_task", 2048, NULL, 4, NULL);
    led_initialized = true;
}
