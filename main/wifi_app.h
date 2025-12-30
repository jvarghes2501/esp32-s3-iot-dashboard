#include "esp_netif.h"
#include "esp_wifi_types.h"
#include "freertos/FreeRTOS.h"

typedef void (*wifi_connected_event_callback_t)(void);


/*
Wifi application configuration settings
*/

#define WIFI_AP_SSID                        "MyWiFiAP"
#define WIFI_AP_PASSWORD                    "password123"
#define MAX_SSID_LENGTH                     32
#define MAX_PASSWORD_LENGTH                 64
#define WIFI_AP_MAX_CONNECTIONS             5
#define WIFI_AP_CHANNEL                     1
#define WIFI_AP_SSID_HIDDEN                 0
#define WIFI_AP_BEACON_INTERVAL             100 
#define WIFI_AP_IP                          "192.168.0.1"
#define WIFI_AP_GATEWAY                     "192.168.0.1"
#define WIFI_AP_NETMASK                     "255.255.255.0"
#define WIFI_AP_BANDWIDTH                  WIFI_BW_HT20
#define WIFI_STA_POWER_SAVE_MODE          WIFI_PS_NONE
#define WIFI_RETRY_MAX_COUNT                5

//task related settings
#define WIFI_APP_TASK_STACK_SIZE            4096
#define WIFI_APP_TASK_PRIORITY              5
#define WIFI_APP_TASK_CORE_ID               0


extern esp_netif_t* wifi_ap_netif;
extern esp_netif_t* wifi_sta_netif;

/*
Message IDs for wifi application tasks
*/
typedef enum {
    WIFI_APP_MSG_START_HTTP_SERVER = 0,
    WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER,
    WIFI_APP_MSG_STA_CONNECTED_GOT_IP, 
    WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT,
    WIFI_APP_MSG_LOAD_SAVED_CREDENTIALS,
    WIFI_APP_MSG_STA_DISCONNECTED,
    WIFI_APP_MSG_CONNECT_TO_AP_WITH_CREDENTIALS
} wifi_app_msg_id_t;

/*
Message queue structure for wifi application tasks
*/
typedef struct {
    wifi_app_msg_id_t msg_id;
    char ssid[MAX_SSID_LENGTH];
    char password[MAX_PASSWORD_LENGTH];
} wifi_app_msg_t;


/*
function that sends message to wifi application task queue.
*/

BaseType_t wifi_app_send_message(wifi_app_msg_id_t msg_id);

/*
function that starts wifi task
*/
void wifi_app_start(void);


/*
function that gets the wifi configuration
*/
wifi_config_t* wifi_app_get_wifi_config(void);

/*
sets wifi call back function
*/
void wifi_app_set_callback(wifi_connected_event_callback_t callback);

/*
executes the call back function
*/
void wifi_app_execute_callback(void);