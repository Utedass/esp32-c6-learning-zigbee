#include "ggZigbeeUtil.h"

#include "stdio.h"
#include "esp_log.h"
#define TAG "ZigbeeUtil"

void print_attribute_value(esp_zb_zcl_attr_t *attr)
{
    if (!attr || !attr->data_p)
    {
        return;
    }

    switch (attr->type)
    {
    case ESP_ZB_ZCL_ATTR_TYPE_NULL:
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_U8:
        printf("%u", *(uint8_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_8BIT_ENUM:
    case ESP_ZB_ZCL_ATTR_TYPE_8BITMAP:
        printf("0x%02X", *(uint8_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_U16:
        printf("%u", *(uint16_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_16BIT_ENUM:
    case ESP_ZB_ZCL_ATTR_TYPE_16BITMAP:
        printf("0x%04X", *(uint16_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_U32:
        printf("%lu", *(uint32_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_32BITMAP:
        printf("0x%08lX", *(uint32_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_S8:
        printf("%d", *(int8_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_S16:
        printf("%d", *(int16_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_S32:
        printf("%ld", *(int32_t *)attr->data_p);
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_BOOL:
        printf("%s", (*(bool *)attr->data_p) ? "true" : "false");
        break;
    case ESP_ZB_ZCL_ATTR_TYPE_CHAR_STRING:
        uint8_t len = *((uint8_t *)attr->data_p);
        char *str = (char *)attr->data_p + 1; // Skip the length byte
        printf("%.*s", len, str);
        break;
    }
}

void describe_attribute_list(esp_zb_attribute_list_t *attr_list)
{
    esp_zb_zcl_attr_t *attr = NULL;

    for (esp_zb_attribute_list_t *i = attr_list; i != NULL; i = i->next)
    {
        attr = &i->attribute;
        printf("    Attribute ID: 0x%04x, Type: 0x%02x, Access: 0x%02x, Manu code: 0x%04x, Data pointer: %p Value: ",
               attr->id,
               attr->type,
               attr->access,
               attr->manuf_code,
               attr->data_p);
        print_attribute_value(attr);
        printf("\n");
    }
}

void describe_cluster_list(esp_zb_cluster_list_t *cluster_list)
{
    esp_zb_zcl_cluster_t *cluster = NULL;

    for (esp_zb_cluster_list_t *i = cluster_list; i != NULL; i = i->next)
    {
        cluster = &i->cluster;
        printf("  Cluster ID: 0x%04x, Attribute count: %d, Role %s, first attribute location %p\n",
               cluster->cluster_id,
               cluster->attr_count,
               cluster->role_mask == ESP_ZB_ZCL_CLUSTER_SERVER_ROLE ? "Server/input" : (cluster->role_mask == ESP_ZB_ZCL_CLUSTER_CLIENT_ROLE ? "Client/output" : "none"),
               cluster->attr_list);

        describe_attribute_list(cluster->attr_list);
    }
}

void descripe_endpoint_list(esp_zb_ep_list_t *ep_list)
{
    esp_zb_endpoint_t *ep = NULL;

    for (esp_zb_ep_list_t *i = ep_list; i != NULL; i = i->next)
    {
        ep = &i->endpoint;
        printf("Endpoint ID: %d, Profile ID: 0x%04x, Cluster count: %d, Reporting info count: %d\n",
               ep->ep_id,
               ep->profile_id,
               ep->cluster_count,
               ep->rep_info_count);

        describe_cluster_list(ep->cluster_list);

        printf("\n");
    }
}