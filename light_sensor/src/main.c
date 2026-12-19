
#include <stdio.h>
#include <string.h>
#include "esp_log.h"

#include "app_sensor.h"
#include "app_ble.h"
#include "app_ledattn.h"

#define TAG "sensor"

void app_main(void)
{
    init_hw(appble_update_state);
    appled_init();

    appble_attn_cbs_t cbs = {appled_attention_on, appled_attention_off};
    init_ble(cbs);
}
