
#include "app_sensor.h"
#include "bme280/bme280.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_rom_sys.h"


bool light_level_low;
static light_changed_f light_changed_cb;

static tsl2561_t light_sensor;

#define TAG "app.sensor"
#define BME280_SAMPLE_INTERVAL_MS 5000
#define SENSOR_I2C_TIMEOUT_TICKS 80000 // 1 ms at the 80 MHz APB clock.

static const i2c_config_t sensor_bus_config = {
    .sda_io_num = LIGHT_SDA,
    .scl_io_num = LIGHT_SCL,
    .sda_pullup_en = GPIO_PULLUP_ENABLE,
    .scl_pullup_en = GPIO_PULLUP_ENABLE,
    .master.clk_speed = 100000,
};

static int8_t bme280_bus_read(uint8_t reg, uint8_t *data, uint32_t len, void *context)
{
    return i2c_dev_read_reg(context, reg, data, len) == ESP_OK ? BME280_OK : BME280_E_COMM_FAIL;
}

static int8_t bme280_bus_write(uint8_t reg, const uint8_t *data, uint32_t len, void *context)
{
    return i2c_dev_write_reg(context, reg, data, len) == ESP_OK ? BME280_OK : BME280_E_COMM_FAIL;
}

static void bme280_bus_delay(uint32_t period, void *context)
{
    (void)context;
    esp_rom_delay_us(period);
}

static void read_environment(void *arg)
{
    (void)arg;
    i2c_dev_t bus = {
        .port = I2C_NUM_0,
        .cfg = sensor_bus_config,
        .addr = BME280_I2C_ADDR_PRIM,
        .timeout_ticks = SENSOR_I2C_TIMEOUT_TICKS,
    };
    struct bme280_dev sensor = {
        .intf = BME280_I2C_INTF,
        .intf_ptr = &bus,
        .read = bme280_bus_read,
        .write = bme280_bus_write,
        .delay_us = bme280_bus_delay,
    };
    int8_t result = bme280_init(&sensor);
    if (result != BME280_OK)
    {
        bus.addr = BME280_I2C_ADDR_SEC;
        result = bme280_init(&sensor);
    }
    if (result != BME280_OK)
    {
        ESP_LOGW(TAG, "BME280 initialization failed at 0x76 and 0x77 (%d)", result);
        vTaskDelete(NULL);
        return;
    }

    const struct bme280_settings settings = {
        .osr_t = BME280_OVERSAMPLING_1X,
        .osr_h = BME280_OVERSAMPLING_1X,
        .standby_time = BME280_STANDBY_TIME_1000_MS,
    };
    result = bme280_set_sensor_settings(BME280_SEL_ALL_SETTINGS, &settings, &sensor);
    if (result == BME280_OK)
    {
        result = bme280_set_sensor_mode(BME280_POWERMODE_NORMAL, &sensor);
    }
    if (result != BME280_OK)
    {
        ESP_LOGW(TAG, "BME280 configuration failed at 0x%02X (%d)", bus.addr, result);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "BME280 found at 0x%02X", bus.addr);

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(BME280_SAMPLE_INTERVAL_MS));
        struct bme280_data data;
        result = bme280_get_sensor_data(BME280_TEMP | BME280_HUM, &data, &sensor);
        if (result == BME280_OK)
        {
            ESP_LOGI(TAG, "BME280: Temperature %.1f C, Humidity %.1f%% RH", data.temperature, data.humidity);
        }
        else
        {
            ESP_LOGW(TAG, "BME280 read failed (%d)", result);
        }
    }
}

static void read_light(void *arg)
{
    uint32_t lux;
    while (1)
    {
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        if (tsl2561_read_lux(&light_sensor, &lux) == ESP_OK)
        {
            ESP_LOGI(TAG, "Lux: %u\n", lux);
            if (lux < LIGHT_THRESHOLD && !light_level_low)
            {
                light_level_low = true;
                if (light_changed_cb != NULL)
                {
                    light_changed_cb(light_level_low);
                }
            }
            else if (lux > LIGHT_THRESHOLD && light_level_low)
            {
                light_level_low = false;
                if (light_changed_cb != NULL)
                {
                    light_changed_cb(light_level_low);
                }
            }
        }
    }
}

void init_hw(light_changed_f f)
{
    light_changed_cb = f;
    light_level_low = false;

    esp_err_t err = i2cdev_init();
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C initialization failed: %s", esp_err_to_name(err));
        return;
    }

    if (xTaskCreate(read_environment, "bme280", 3 * configMINIMAL_STACK_SIZE, NULL, 5, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "Could not start the BME280 task");
    }

    err = tsl2561_init_desc(&light_sensor, LIGHT_ADDR, I2C_NUM_0, LIGHT_SDA, LIGHT_SCL);
    if (err == ESP_OK)
    {
        light_sensor.i2c_dev.cfg = sensor_bus_config;
        light_sensor.i2c_dev.timeout_ticks = SENSOR_I2C_TIMEOUT_TICKS;

        err = tsl2561_init(&light_sensor);
        if (err == ESP_ERR_TIMEOUT)
        {
            ESP_LOGW(TAG, "I2C pin levels after timeout: SDA=%d SCL=%d",
                     gpio_get_level(LIGHT_SDA), gpio_get_level(LIGHT_SCL));
        }
        if (err != ESP_OK)
        {
            tsl2561_free_desc(&light_sensor);
        }
    }
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "TSL2561 initialization failed at 0x%02X: %s", LIGHT_ADDR, esp_err_to_name(err));
        return;
    }

    xTaskCreate(read_light, "light", 3 * configMINIMAL_STACK_SIZE, NULL, 5, NULL);
}

bool is_light_low(void)
{
    return light_level_low;
}
