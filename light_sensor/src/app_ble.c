
#include "app_ble.h"

#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "esp_gap_ble_api.h"
#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"
#include "esp_ble_mesh_health_model_api.h"

#define TAG "app.ble"

#define CID_ESP 0x02E5

static uint8_t dev_uuid[16] = {0xdd, 0xdd};

static esp_ble_mesh_cfg_srv_t config_server = {
    .relay = ESP_BLE_MESH_RELAY_DISABLED,
    .beacon = ESP_BLE_MESH_BEACON_ENABLED,
    .friend_state = ESP_BLE_MESH_FRIEND_NOT_SUPPORTED,
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_ENABLED,
    .default_ttl = 7,
    .net_transmit = ESP_BLE_MESH_TRANSMIT(2, 20),
    .relay_retransmit = ESP_BLE_MESH_TRANSMIT(2, 20),
};

ESP_BLE_MESH_MODEL_PUB_DEFINE(onoff_pub_0, 2 + 3, ROLE_NODE);
static esp_ble_mesh_gen_onoff_srv_t onoff_server_0 = {
    .rsp_ctrl.get_auto_rsp = ESP_BLE_MESH_SERVER_AUTO_RSP,
    .rsp_ctrl.set_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
    .rsp_ctrl.status_auto_rsp = ESP_BLE_MESH_SERVER_AUTO_RSP,
};

static uint8_t test_ids[] = {0, 1, 2};
ESP_BLE_MESH_MODEL_PUB_DEFINE(health_pub_0, 10, ROLE_NODE);
static esp_ble_mesh_health_srv_t health_server = {
    .health_test = {
        .id_count = ARRAY_SIZE(test_ids),
        .test_ids = test_ids,
        .company_id = CID_ESP,
    },
};

static esp_ble_mesh_model_t root_models[] = {
    ESP_BLE_MESH_MODEL_CFG_SRV(&config_server),
    ESP_BLE_MESH_MODEL_GEN_ONOFF_SRV(&onoff_pub_0, &onoff_server_0),
    ESP_BLE_MESH_MODEL_HEALTH_SRV(&health_server, &health_pub_0),
};

static esp_ble_mesh_elem_t elements[] = {
    ESP_BLE_MESH_ELEMENT(0, root_models, ESP_BLE_MESH_MODEL_NONE),
};

static esp_ble_mesh_comp_t composition = {
    .cid = CID_ESP,
    .elements = elements,
    .element_count = ARRAY_SIZE(elements),
};

static esp_ble_mesh_prov_t provision = {
    .uuid = dev_uuid,
    .output_size = 0,
    .output_actions = 0,
};

static void generic_server_cb(esp_ble_mesh_generic_server_cb_event_t event,
                              esp_ble_mesh_generic_server_cb_param_t *param)
{
    esp_ble_mesh_model_t *model = &root_models[1];
    esp_ble_mesh_gen_onoff_srv_t *srv = &onoff_server_0;
    esp_ble_mesh_msg_ctx_t *ctx = &param->ctx;

    switch (event)
    {
    case ESP_BLE_MESH_GENERIC_SERVER_STATE_CHANGE_EVT:
    case ESP_BLE_MESH_GENERIC_SERVER_RECV_SET_MSG_EVT:
        if (param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET ||
            param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK)
        {
            if (ctx->recv_op == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET)
            {
                esp_ble_mesh_server_model_send_msg(model, ctx,
                                                   ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_STATUS, sizeof(srv->state.onoff), &srv->state.onoff);
            }
        }
        break;
    default:
        ESP_LOGW(TAG, "unexpected event (%d)", event);
        break;
    }
}

static esp_err_t send_lab_default(esp_ble_mesh_model_t *model, uint8_t onoff)
{
    if (model->keys[0] == ESP_BLE_MESH_KEY_UNUSED)
        return ESP_ERR_INVALID_STATE;

    esp_ble_mesh_msg_ctx_t ctx = {
        .net_idx = ESP_BLE_MESH_KEY_PRIMARY,
        .app_idx = model->keys[0],
        .addr = ESP_BLE_MESH_ADDR_ALL_NODES,
        .send_ttl = ESP_BLE_MESH_TTL_DEFAULT,
    };

    ESP_LOGI(TAG, "Sensor %s: Lab 2 fallback to 0x%04X using AppKey index %u",
             onoff ? "ON" : "OFF", ctx.addr, ctx.app_idx);
    return esp_ble_mesh_server_model_send_msg(model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_STATUS,
                                              sizeof(onoff), &onoff);
}

void appble_update_state(bool onoff)
{
    esp_ble_mesh_model_t *model = &root_models[1];
    esp_ble_mesh_gen_onoff_srv_t *srv = &onoff_server_0;

    srv->state.onoff = onoff;
    if (!esp_ble_mesh_node_is_provisioned())
    {
        return;
    }

    const esp_ble_mesh_model_pub_t *pub = model->pub;
    esp_err_t err;
    if (pub->publish_addr == ESP_BLE_MESH_ADDR_UNASSIGNED)
    {
        err = send_lab_default(model, srv->state.onoff);
    }
    else
    {
        ESP_LOGI(TAG, "Sensor %s: destination=0x%04X AppKey=%u TTL=%u friendship=%u",
                 onoff ? "ON" : "OFF", pub->publish_addr, pub->app_idx, pub->ttl, pub->cred);
        err = esp_ble_mesh_model_publish(model, ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_STATUS,
                                         sizeof(srv->state.onoff), &srv->state.onoff, ROLE_NODE);
    }
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "Sensor status rejected: %s", esp_err_to_name(err));
    }
}

static void status_send_cb(esp_ble_mesh_model_cb_event_t event, esp_ble_mesh_model_cb_param_t *param)
{
    int err;
    if (event == ESP_BLE_MESH_MODEL_PUBLISH_COMP_EVT && param->model_publish_comp.model == &root_models[1])
    {
        err = param->model_publish_comp.err_code;
    }
    else if (event == ESP_BLE_MESH_MODEL_SEND_COMP_EVT &&
             param->model_send_comp.model == &root_models[1] &&
             param->model_send_comp.ctx != NULL &&
             param->model_send_comp.ctx->addr == ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        err = param->model_send_comp.err_code;
    }
    else
    {
        return;
    }

    if (err == 0)
    {
        ESP_LOGI(TAG, "Sensor status accepted by mesh stack");
    }
    else
    {
        ESP_LOGW(TAG, "Sensor status send failed: %d", err);
    }
}

void init_ble(appble_attn_cbs_t cbs)
{
    appble_set_attn_cbs(cbs);
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    if (appble_bt_init() != ESP_OK)
    {
        ESP_LOGE(TAG, "bluetooth_init failed");
        return;
    }
    appble_get_dev_uuid(dev_uuid);

    esp_ble_mesh_register_prov_callback(appble_provisioning_handler);
    esp_ble_mesh_register_config_server_callback(appble_config_handler);
    esp_ble_mesh_register_generic_server_callback(generic_server_cb);
    esp_ble_mesh_register_health_server_callback(appble_health_evt_handler);
    esp_ble_mesh_register_custom_model_callback(status_send_cb);

    if (esp_ble_mesh_init(&provision, &composition) != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to initialize mesh stack");
        return;
    }
    if (esp_ble_mesh_node_prov_enable(ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT) != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to enable mesh node");
        return;
    }
}
