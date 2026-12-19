#include "app_ledattn.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

static esp_timer_handle_t blink_timer;
static portMUX_TYPE led_lock = portMUX_INITIALIZER_UNLOCKED;
static bool identifying, level;

static void blink(void *arg)
{
    // A callback may already be dispatched when Identify ends.
    portENTER_CRITICAL(&led_lock);
    if (identifying)
    {
        level = !level;
        appled_set(level);
    }
    portEXIT_CRITICAL(&led_lock);
}

void appled_init(void)
{
    gpio_config_t io_conf = {0};

    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << ATTN_LED_PIN);
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.pull_down_en = 1;
    io_conf.pull_up_en = 0;
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    appled_set(false);
    const esp_timer_create_args_t args = {.callback = blink, .name = "mesh_identify"};
    ESP_ERROR_CHECK(esp_timer_create(&args, &blink_timer));
}

void appled_set(bool state)
{
    gpio_set_level((gpio_num_t)ATTN_LED_PIN, (uint32_t)state);
}

void appled_attention_on(void)
{
    if (esp_timer_is_active(blink_timer)) return;
    portENTER_CRITICAL(&led_lock);
    identifying = true;
    level = true;
    appled_set(true);
    portEXIT_CRITICAL(&led_lock);
    ESP_ERROR_CHECK(esp_timer_start_periodic(blink_timer, 250000));
}

void appled_attention_off(void)
{
    if (esp_timer_is_active(blink_timer))
        ESP_ERROR_CHECK(esp_timer_stop(blink_timer));
    portENTER_CRITICAL(&led_lock);
    identifying = false;
    appled_set(false);
    portEXIT_CRITICAL(&led_lock);
}
