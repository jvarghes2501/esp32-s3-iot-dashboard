#include "freertos/FreeRTOS.h"

#define HTTP_SERVER_TASK_STACK_SIZE                 8192
#define HTTP_SERVER_TASK_PRIORITY                   4
#define HTTP_SERVER_TASK_CORE_ID                    0

#define HTTP_SERVER_MONITOR_STACK_SIZE              4096
#define HTTP_SERVER_MONITOR_TASK_PRIORITY           3
#define HTTP_SERVER_MONITOR_TASK_CORE_ID            0


#define OTA_UPDATE_PENDING                          0
#define OTA_UPDATE_SUCCESS                          1    
#define OTA_UPDATE_FAILED                           -1
/*
Message for server
*/
typedef enum
{
    HTTP_WIFI_CONNECTED_INIT = 0, 
    HTTP_WIFI_CONNECT_SUCCESS, 
    HTTP_WIFI_CONNECT_FAILED,
    HTTP_OTA_UPDATE_SUCCESS, 
    HTTP_OTA_UPDATE_FAILED
} http_server_msg_e; 


/*Connection status for wifi*/
typedef enum
{
    NONE=0,
    HTTP_SERVER_WIFI_STATUS_CONNECTING,
    HTTP_SERVER_WIFI_STATUS_CONNECT_SUCCESS,
    HTTP_SERVER_WIFI_STATUS_CONNECT_FAILED
} http_server_wifi_status_e;
/*
message queue structure
*/
typedef struct 
{
    http_server_msg_e msg_id;
}http_server_queue_message_t;

/*
send message to queue function
*/
BaseType_t http_server_send_message_to_queue(http_server_msg_e msg_id);


/*
function to start http server
*/
void http_server_start(void);

/*
function to stop http server
*/
void http_server_stop(void);

/*
function to restart esp after successful firmware update
*/
void http_server_firmware_update_reset_callback(void *arg);