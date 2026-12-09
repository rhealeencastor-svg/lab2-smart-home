#include "app_sw.h"

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"

static const char *TAG = "switch.gpio";
static bool m_status;

void init_hw(void)
{
    const gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << RELAY_PIN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    switch_set(false);
}

void switch_set(bool status)
{
    ESP_ERROR_CHECK(gpio_set_level(RELAY_PIN, status));
    m_status = status;
    ESP_LOGI(TAG, "GPIO%d %s (%s)", RELAY_PIN, status ? "HIGH" : "LOW", status ? "ON" : "OFF");
}

bool switch_get(void)
{
    return m_status;
}
