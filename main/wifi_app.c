#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include <string.h>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "lwip/netdb.h"
//#include "app_nvs.h"
#include "rgb_led.h"
#include "wifi_app.h"
#include "http_server.h"
static const char* TAG = "wifi_app";

//wifi application callback
static wifi_connected_event_callback_t wifi_connected_callback; 

//holds the wifi configuration
wifi_config_t *wifi_config = NULL;

//retry count for wifi connection attempts
static int g_wifi_retry_count;

//queue handle for manipulation of wifi application task queue
static QueueHandle_t wifi_app_task_queue_handle = NULL;

//network interface handles for AP and STA modes
esp_netif_t* wifi_ap_netif = NULL;
esp_netif_t* wifi_sta_netif = NULL;

static EventGroupHandle_t wifi_app_event_group;

/*
Wifi application event handler function. 

*/
static void wifi_app_event_handler(void* arg, esp_event_base_t event_base,
                                   int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_AP_START:
                ESP_LOGI(TAG, "WiFi AP started");
                break;
            case WIFI_EVENT_AP_STOP:
                ESP_LOGI(TAG, "WiFi AP stopped");
                break;
            case WIFI_EVENT_AP_STACONNECTED:
                ESP_LOGI(TAG, "WiFi AP/STA connected");
                break;
            case WIFI_EVENT_AP_STADISCONNECTED:
                ESP_LOGI(TAG, "WiFi AP/STA disconnected");
                break;
            case WIFI_EVENT_STA_START:
                ESP_LOGI(TAG, "WiFi STA started");
                break;
            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI(TAG, "WiFi STA connected to AP");
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGI(TAG, "WiFi STA disconnected");
                wifi_event_sta_disconnected_t *disconn = (wifi_event_sta_disconnected_t *)malloc(sizeof(wifi_event_sta_disconnected_t));
                *disconn = *((wifi_event_sta_disconnected_t *)event_data);
                if (g_wifi_retry_count < WIFI_RETRY_MAX_COUNT) {
                    ESP_LOGI(TAG, "Retrying to connect to AP");
                    esp_wifi_connect();
                    g_wifi_retry_count++;
                } else {
                    ESP_LOGI(TAG, "Max retry count reached, giving up");
                    wifi_app_send_message(WIFI_APP_MSG_STA_DISCONNECTED);
                }
                break;
            default:
                break;
        }
    } else if (event_base == IP_EVENT) {
        switch (event_id) {
            case IP_EVENT_STA_GOT_IP:
                ESP_LOGI(TAG, "WiFi STA got IP");
                //g_wifi_retry_count = 0;
                wifi_app_send_message(WIFI_APP_MSG_STA_CONNECTED_GOT_IP);
                break;
            default:
                break;
        }
    }
}

/*
Initialize the wifi app event handler for wifi and ip events
*/
static void wifi_app_event_handler_init(void)
{
    esp_event_handler_instance_t instance_wifi_event;
    esp_event_handler_instance_t instance_ip_event;

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_app_event_handler,
                                                        NULL,
                                                        &instance_wifi_event));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_app_event_handler,
                                                        NULL,
                                                        &instance_ip_event));
}

/*
Initialize TCP IP stack and default configurations
*/
static void wifi_app_default_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    wifi_ap_netif = esp_netif_create_default_wifi_ap();
    wifi_sta_netif = esp_netif_create_default_wifi_sta();
}

/*
Configure the access point settings and assign static IP
*/
static void wifi_app_soft_ap_config(void)
{
    wifi_config_t ap_config = {
        .ap = {
            .ssid = WIFI_AP_SSID,
            .ssid_len = strlen(WIFI_AP_SSID),
            .channel = WIFI_AP_CHANNEL,
            .password = WIFI_AP_PASSWORD,
            .max_connection = WIFI_AP_MAX_CONNECTIONS,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK,
            .ssid_hidden = WIFI_AP_SSID_HIDDEN,
            .beacon_interval = WIFI_AP_BEACON_INTERVAL,
        },
    };

    //configure DHCP settings for AP
    esp_netif_ip_info_t ip_info;
    memset(&ip_info, 0, sizeof(ip_info));


    if (strlen(WIFI_AP_PASSWORD) == 0) {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &ap_config));

    inet_pton(AF_INET, WIFI_AP_IP, &ip_info.ip);
    inet_pton(AF_INET, WIFI_AP_GATEWAY, &ip_info.gw);
    inet_pton(AF_INET, WIFI_AP_NETMASK, &ip_info.netmask);
    ESP_ERROR_CHECK(esp_netif_dhcps_stop(wifi_ap_netif));
    ESP_ERROR_CHECK(esp_netif_set_ip_info(wifi_ap_netif, &ip_info));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(wifi_ap_netif));

    ESP_ERROR_CHECK(esp_wifi_set_bandwidth(WIFI_IF_AP, WIFI_AP_BANDWIDTH));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_STA_POWER_SAVE_MODE));
}

/*
connect the esp32 to the wifi access point using stored credentials
*/
static void wifi_app_connect_to_ap(void)
{   
    wifi_config = wifi_app_get_wifi_config();
    if (wifi_config == NULL) {
        ESP_LOGW(TAG, "No WiFi configuration available to connect to AP");
        return;
    }

    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, wifi_config));
    ESP_ERROR_CHECK(esp_wifi_connect());
    ESP_LOGI(TAG, "Connecting to WiFi AP: %s", (char *)wifi_config->sta.ssid);
}

static void wifi_app_task (void *pvParameters)
{
    wifi_app_msg_t received_msg;


    //intialize the event handler 
    wifi_app_event_handler_init();

    //initialize the TCP/IP stack and default wifi configuration
    wifi_app_default_init();

    //configure the device as a soft AP
    wifi_app_soft_ap_config();

    //start the wifi driver
    ESP_ERROR_CHECK(esp_wifi_start());

    //send wifi message
    wifi_app_send_message(WIFI_APP_MSG_START_HTTP_SERVER);
    while (1) {
        if (xQueueReceive(wifi_app_task_queue_handle, &received_msg, portMAX_DELAY)) {
            switch (received_msg.msg_id) {
                case WIFI_APP_MSG_START_HTTP_SERVER:
                    ESP_LOGI(TAG, "Starting HTTP server...");
                    rgb_http_server_start();
                    http_server_start();
                    break;
                case WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER:
                    ESP_LOGI(TAG, "Connecting to AP from HTTP server request...");
                    wifi_app_connect_to_ap();
                    g_wifi_retry_count = 0; 
                    http_server_send_message_to_queue(HTTP_WIFI_CONNECTED_INIT);
                    break;
                case WIFI_APP_MSG_STA_CONNECTED_GOT_IP:
                    ESP_LOGI(TAG, "STA connected and got IP");
                    rgb_wifi_connected();
                    http_server_send_message_to_queue(HTTP_WIFI_CONNECT_SUCCESS);
                    break;
                case WIFI_APP_MSG_STA_DISCONNECTED:
                    ESP_LOGI(TAG, "STA disconnected");                
                    http_server_send_message_to_queue(HTTP_WIFI_CONNECT_FAILED);
                    break;
                default:
                    ESP_LOGW(TAG, "Unknown message ID received in WiFi app task");
                    break;
            }
        }
    }
}

BaseType_t wifi_app_send_message(wifi_app_msg_id_t msg_id)
{
    wifi_app_msg_t msg;
    msg.msg_id = msg_id;
    return xQueueSend(wifi_app_task_queue_handle, &msg, portMAX_DELAY);
}

wifi_config_t* wifi_app_get_wifi_config(void)
{
    return wifi_config;
}
void wifi_app_start(void)
{
    ESP_LOGI(TAG, "Starting WiFi application task...");

    //glow the LED to indicate wifi app is starting
    rgb_wifi_app_started();

    //disable default wifi logging messages
    esp_log_level_set("wifi", ESP_LOG_NONE);

    //allocate memory for wifi configuration
    wifi_config = (wifi_config_t*)malloc(sizeof(wifi_config_t));
    memset(wifi_config, 0x00, sizeof(wifi_config_t));

    wifi_app_task_queue_handle = xQueueCreate(3, sizeof(wifi_app_msg_t));
    xTaskCreatePinnedToCore(&wifi_app_task, "wifi_app_task", WIFI_APP_TASK_STACK_SIZE, NULL, WIFI_APP_TASK_PRIORITY, NULL, WIFI_APP_TASK_CORE_ID);

}