#include "modZigbee.h"

#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_check.h"
#include "esp_zigbee_core.h"
#include "ha/esp_zigbee_ha_standard.h"
#include "ggZigbeeUtil.h"

static const char *TAG = "GGZigbee";
static modStates_handle *system_states;

#define ESP_ZB_DEFAULT_RADIO_CONFIG()       \
    {                                       \
        .radio_mode = ZB_RADIO_MODE_NATIVE, \
    }

#define ESP_ZB_DEFAULT_HOST_CONFIG()                          \
    {                                                         \
        .host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE, \
    }

/* Zigbee configuration */
#define INSTALLCODE_POLICY_ENABLE false /* enable the install code policy for security */
#define ED_AGING_TIMEOUT ESP_ZB_ED_AGING_TIMEOUT_64MIN
#define ED_KEEP_ALIVE 3000                                               /* 3000 millisecond */
#define HA_ESP_LIGHT_ENDPOINT 10                                         /* esp light bulb device endpoint, used to process light controlling commands */
#define ESP_ZB_PRIMARY_CHANNEL_MASK ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK /* Zigbee primary channel mask use in the example */

/* Attribute values in ZCL string format
 * The string should be started with the length of its own.
 */
#define MANUFACTURER_NAME "\x09" \
                          "AJEGATRON"

#define MODEL_IDENTIFIER "\x0f" \
                         "ESP 3000 KaBOOM"

#define MODEL_IDENTIFIER2 "\x10" \
                          "ESP 3000 KaBOOM2"

#define MODEL_IDENTIFIER3 "\x10" \
                          "Jegatron knapp 2"
#define MODEL_IDENTIFIER4 "\x10" \
                          "Jegatron knapp 3"

#define ESP_ZB_ZED_CONFIG()                               \
    {                                                     \
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ED,             \
        .install_code_policy = INSTALLCODE_POLICY_ENABLE, \
        .nwk_cfg.zed_cfg = {                              \
            .ed_timeout = ED_AGING_TIMEOUT,               \
            .keep_alive = ED_KEEP_ALIVE,                  \
        },                                                \
    }

/** optional basic manufacturer information */
typedef struct zcl_basic_manufacturer_info_s
{
    char *manufacturer_name;
    char *model_identifier;
} zcl_basic_manufacturer_info_t;

esp_err_t esp_zcl_utility_add_ep_basic_manufacturer_info(esp_zb_ep_list_t *ep_list, uint8_t endpoint_id, zcl_basic_manufacturer_info_t *info)
{
    esp_err_t ret = ESP_OK;
    esp_zb_cluster_list_t *cluster_list = NULL;
    esp_zb_attribute_list_t *basic_cluster = NULL;

    cluster_list = esp_zb_ep_list_get_ep(ep_list, endpoint_id);
    ESP_RETURN_ON_FALSE(cluster_list, ESP_ERR_INVALID_ARG, TAG, "Failed to find endpoint id: %d in list: %p", endpoint_id, ep_list);
    basic_cluster = esp_zb_cluster_list_get_cluster(cluster_list, ESP_ZB_ZCL_CLUSTER_ID_BASIC, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    ESP_RETURN_ON_FALSE(basic_cluster, ESP_ERR_INVALID_ARG, TAG, "Failed to find basic cluster in endpoint: %d", endpoint_id);
    ESP_RETURN_ON_FALSE((info && info->manufacturer_name), ESP_ERR_INVALID_ARG, TAG, "Invalid manufacturer name");
    ESP_ERROR_CHECK(esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, info->manufacturer_name));
    ESP_RETURN_ON_FALSE((info && info->model_identifier), ESP_ERR_INVALID_ARG, TAG, "Invalid model identifier");
    ESP_ERROR_CHECK(esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, info->model_identifier));
    return ret;
}

static void bdb_start_top_level_commissioning_cb(uint8_t mode_mask)
{
    ESP_RETURN_ON_FALSE(esp_zb_bdb_start_top_level_commissioning(mode_mask) == ESP_OK, , TAG, "Failed to start Zigbee commissioning");
}

// This esp_zb_app_signal_handler function has a magic name and is called by the Zigbee stack once it has initialized itself
void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct)
{
    uint32_t *p_sg_p = signal_struct->p_app_signal;
    esp_err_t err_status = signal_struct->esp_err_status;
    esp_zb_app_signal_type_t sig_type = *p_sg_p;

    ESP_LOGI(TAG, "ZDO signal: %s (0x%x), status: %s", esp_zb_zdo_signal_to_string(sig_type), sig_type,
             esp_err_to_name(err_status));

    switch (sig_type)
    {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
        ESP_LOGI(TAG, "Initialize Zigbee stack");
        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
        break;
    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
        if (err_status == ESP_OK)
        {
            ESP_LOGI(TAG, "Device started up in %s factory-reset mode", esp_zb_bdb_is_factory_new() ? "" : "non");
            if (esp_zb_bdb_is_factory_new())
            {
                ESP_LOGI(TAG, "Start network steering");
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
            }
            else
            {
                ESP_LOGI(TAG, "Device rebooted and rejoined to the network");
                modStates_markState(system_states, STATES_ZIGBEE_NETWORK_JOINED);
            }
        }
        else
        {
            /* commissioning failed */
            ESP_LOGW(TAG, "Failed to initialize Zigbee stack (status: %s)", esp_err_to_name(err_status));
        }
        break;
    case ESP_ZB_BDB_SIGNAL_STEERING:
        if (err_status == ESP_OK)
        {
            esp_zb_ieee_addr_t extended_pan_id;
            esp_zb_get_extended_pan_id(extended_pan_id);
            ESP_LOGI(TAG, "Joined network successfully (Extended PAN ID: %02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x, PAN ID: 0x%04hx, Channel:%d, Short Address: 0x%04hx)",
                     extended_pan_id[7], extended_pan_id[6], extended_pan_id[5], extended_pan_id[4],
                     extended_pan_id[3], extended_pan_id[2], extended_pan_id[1], extended_pan_id[0],
                     esp_zb_get_pan_id(), esp_zb_get_current_channel(), esp_zb_get_short_address());
            modStates_markState(system_states, STATES_ZIGBEE_NETWORK_JOINED);
        }
        else
        {
            ESP_LOGI(TAG, "Network steering was not successful (status: %s)", esp_err_to_name(err_status));
            esp_zb_scheduler_alarm((esp_zb_callback_t)bdb_start_top_level_commissioning_cb, ESP_ZB_BDB_MODE_NETWORK_STEERING, 1000);
        }
        break;

    case ESP_ZB_ZDO_SIGNAL_LEAVE:
        ESP_LOGI(TAG, "Device has left the network (status: %s)", esp_err_to_name(err_status));
        modStates_clearState(system_states, STATES_ZIGBEE_NETWORK_JOINED);
        break;

    default:
        ESP_LOGW(TAG, "Unhandled ZDO signal");
        break;
    }
}

static esp_err_t zb_attribute_handler(const esp_zb_zcl_set_attr_value_message_t *message)
{
    esp_err_t ret = ESP_OK;
    bool light_state = 0;

    ESP_RETURN_ON_FALSE(message, ESP_FAIL, TAG, "Empty message");
    ESP_RETURN_ON_FALSE(message->info.status == ESP_ZB_ZCL_STATUS_SUCCESS, ESP_ERR_INVALID_ARG, TAG, "Received message: error status(%d)",
                        message->info.status);
    ESP_LOGI(TAG, "Received message: endpoint(%d), cluster(0x%x), attribute(0x%x), data size(%d)", message->info.dst_endpoint, message->info.cluster,
             message->attribute.id, message->attribute.data.size);
    if (message->info.dst_endpoint == HA_ESP_LIGHT_ENDPOINT)
    {
        if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_ON_OFF)
        {
            if (message->attribute.id == ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID && message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_BOOL)
            {
                light_state = message->attribute.data.value ? *(bool *)message->attribute.data.value : light_state;
                ESP_LOGI(TAG, "Light sets to %s", light_state ? "On" : "Off");
                // light_driver_set_power(light_state);
            }
        }
        else if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_IDENTIFY)
        {
            if (message->attribute.id == ESP_ZB_ZCL_ATTR_IDENTIFY_IDENTIFY_TIME_ID && message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_U16)
            {
                uint16_t identify_time = message->attribute.data.value ? *(uint16_t *)message->attribute.data.value : 0;
                ESP_LOGI(TAG, "Identify time sets to %d seconds", identify_time);
                if (identify_time > 0)
                    modStates_markState(system_states, STATES_IDENTIFY);
                else
                    modStates_clearState(system_states, STATES_IDENTIFY);
            }
        }
    }
    return ret;
}

static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id, const void *message)
{
    esp_err_t ret = ESP_OK;
    ESP_LOGI(TAG, "Receive Zigbee action(0x%x) callback", callback_id);

    switch (callback_id)
    {
    case ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID:
        ret = zb_attribute_handler((esp_zb_zcl_set_attr_value_message_t *)message);
        break;
    case ESP_ZB_CORE_CMD_DEFAULT_RESP_CB_ID:
        esp_zb_zcl_cmd_default_resp_message_t *resp = (esp_zb_zcl_cmd_default_resp_message_t *)message;
        ESP_LOGI(TAG, "Default response received: endpoint(%d), cluster(0x%x), command(0x%x), status(0x%x)", resp->info.dst_endpoint, resp->info.cluster,
                 resp->resp_to_cmd, resp->status_code);
        ret = ESP_OK;
        break;
    case ESP_ZB_CORE_IDENTIFY_EFFECT_CB_ID:
        modStates_markState(system_states, STATES_IDENTIFY);
        break;
    default:
        ESP_LOGW(TAG, "Unhandled action", callback_id);
        break;
    }
    return ret;
}

static void zigbee_task(void *pvParameters)
{
    /* initialize Zigbee stack */
    esp_zb_cfg_t zb_nwk_cfg = ESP_ZB_ZED_CONFIG();
    esp_zb_init(&zb_nwk_cfg);

    // Configure endpoint and clusters
    esp_zb_on_off_light_cfg_t light_cfg = ESP_ZB_DEFAULT_ON_OFF_LIGHT_CONFIG();
    esp_zb_ep_list_t *all_created_endpoints = esp_zb_on_off_light_ep_create(HA_ESP_LIGHT_ENDPOINT, &light_cfg);

    esp_zb_on_off_light_cfg_t light_cfg2 = ESP_ZB_DEFAULT_ON_OFF_LIGHT_CONFIG();
    esp_zb_cluster_list_t *light2_clusters = esp_zb_on_off_light_clusters_create(&light_cfg2);

    esp_zb_endpoint_config_t light2_ep_config = {
        .endpoint = 30,
        .app_device_id = ESP_ZB_HA_ON_OFF_LIGHT_DEVICE_ID,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_version = 1};

    esp_zb_ep_list_add_ep(all_created_endpoints, light2_clusters, light2_ep_config);

    // Add a couple of buttons to the endpoint list
    esp_zb_on_off_switch_cfg_t switch1_cfg = ESP_ZB_DEFAULT_ON_OFF_SWITCH_CONFIG();
    esp_zb_cluster_list_t *switch1_clusters = esp_zb_on_off_switch_clusters_create(&switch1_cfg);

    esp_zb_endpoint_config_t switch1_ep_config = {
        .endpoint = 50,
        .app_device_id = ESP_ZB_HA_ON_OFF_SWITCH_DEVICE_ID,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_version = 1};

    esp_zb_ep_list_add_ep(all_created_endpoints, switch1_clusters, switch1_ep_config);

    esp_zb_on_off_switch_cfg_t switch2_cfg = ESP_ZB_DEFAULT_ON_OFF_SWITCH_CONFIG();
    esp_zb_cluster_list_t *switch2_clusters = esp_zb_on_off_switch_clusters_create(&switch2_cfg);
    esp_zb_endpoint_config_t switch2_ep_config = {
        .endpoint = 51,
        .app_device_id = ESP_ZB_HA_ON_OFF_SWITCH_DEVICE_ID,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_version = 1};

    esp_zb_ep_list_add_ep(all_created_endpoints, switch2_clusters, switch2_ep_config);
    // End add buttons

    for (esp_zb_ep_list_t *i = all_created_endpoints; i != NULL; i = i->next)
    {
        ESP_LOGI(TAG, "Endpoint ID: %d", i->endpoint.ep_id);
        ESP_LOGI(TAG, "Created enpoint at %p with next at %p", i, i->next);
    }

    zcl_basic_manufacturer_info_t info = {
        .manufacturer_name = MANUFACTURER_NAME,
        .model_identifier = MODEL_IDENTIFIER,
    };

    esp_zcl_utility_add_ep_basic_manufacturer_info(all_created_endpoints, HA_ESP_LIGHT_ENDPOINT, &info);
    info.model_identifier = MODEL_IDENTIFIER2;
    esp_zcl_utility_add_ep_basic_manufacturer_info(all_created_endpoints, 30, &info);
    info.model_identifier = MODEL_IDENTIFIER3;
    esp_zcl_utility_add_ep_basic_manufacturer_info(all_created_endpoints, 50, &info);
    info.model_identifier = MODEL_IDENTIFIER4;
    esp_zcl_utility_add_ep_basic_manufacturer_info(all_created_endpoints, 51, &info);

    // Describe the created endpoints
    descripe_endpoint_list(all_created_endpoints);

    esp_zb_device_register(all_created_endpoints);
    // End configure endpoint and clusters

    esp_zb_core_action_handler_register(zb_action_handler);
    esp_zb_set_primary_network_channel_set(ESP_ZB_PRIMARY_CHANNEL_MASK);

    ESP_ERROR_CHECK(esp_zb_start(false));

    modStates_markState(system_states, STATES_ZIGBEE_INITIALIZED);

    esp_zb_stack_main_loop();
}

void modZigbee_init(modStates_handle *states)
{
    system_states = states;
    esp_zb_platform_config_t config = {
        .radio_config = ESP_ZB_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_ZB_DEFAULT_HOST_CONFIG(),
    };
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_zb_platform_config(&config));

    /* Start Zigbee stack task */
    xTaskCreate(zigbee_task, "Zigbee_main", 4096, NULL, 5, NULL);
}

void modZigbee_reset(void)
{
    esp_zb_lock_acquire(portMAX_DELAY);
    esp_zb_bdb_reset_via_local_action();
    esp_zb_lock_release();
}

void modZigbee_join_network(void)
{
    if (modStates_inState(system_states, STATES_ZIGBEE_INITIALIZED) && !modStates_inState(system_states, STATES_ZIGBEE_NETWORK_JOINED))
    {
        esp_zb_lock_acquire(portMAX_DELAY);
        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
        esp_zb_lock_release();
    }
}

void modZigbee_send_onoff_command(bool on)
{
    esp_zb_zcl_on_off_cmd_t cmd_req;

    cmd_req.zcl_basic_cmd.src_endpoint = 50;
    cmd_req.address_mode = ESP_ZB_APS_ADDR_MODE_DST_ADDR_ENDP_NOT_PRESENT;
    cmd_req.on_off_cmd_id = on ? ESP_ZB_ZCL_CMD_ON_OFF_ON_ID : ESP_ZB_ZCL_CMD_ON_OFF_OFF_ID;

    esp_zb_lock_acquire(portMAX_DELAY);
    esp_err_t res = esp_zb_zcl_on_off_cmd_req(&cmd_req);
    esp_zb_lock_release();

    ESP_LOGI(TAG, "Sent on/off command: %s %s", on ? "On" : "Off", res == ESP_OK ? "success" : "failed");
}