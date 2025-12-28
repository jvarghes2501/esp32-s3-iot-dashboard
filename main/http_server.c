#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "wifi_app.h"
#include "http_server.h"

static const char *TAG = "http_server";

//HTTP server task handle
static httpd_handle_t http_server_handle = NULL;

//HTTP server monitor task handle
static TaskHandle_t http_server_monitor_task_handle = NULL;

//queue handle for main events handling
static QueueHandle_t http_server_queue_handle = NULL;

//embeded files 
extern const uint8_t index_html_start[]                     asm("_binary_index_html_start");
extern const uint8_t index_html_end[]                       asm("_binary_index_html_end");
extern const uint8_t app_css_start[]                        asm("_binary_app_css_start");
extern const uint8_t app_css_end[]                          asm("_binary_app_css_end");
extern const uint8_t app_js_start[]                         asm("_binary_app_js_start");
extern const uint8_t app_js_end[]                           asm("_binary_app_js_end");
extern const uint8_t favicon_ico_start[]			        asm("_binary_favicon_ico_start");
extern const uint8_t favicon_ico_end[]				        asm("_binary_favicon_ico_end");
extern const uint8_t jquery_3_3_1_min_js_start[]            asm("_binary_jquery_3_3_1_min_js_start");
extern const uint8_t jquery_3_3_1_min_js_end[]              asm("_binary_jquery_3_3_1_min_js_end");

/*
HTTP server monitor task is used to track http server events
*/

static void http_server_monitor_task(void *pvParameters)
{
    http_server_queue_message_t rx_message;
    while(1)
    {
        if(xQueueReceive(http_server_queue_handle, &rx_message, portMAX_DELAY) == pdTRUE)
        {
            switch(rx_message.msg_id)
            {
                case HTTP_WIFI_CONNECTED_INIT:
                    ESP_LOGI(TAG, "HTTP server monitor task: WIFI connected, starting HTTP server");
                    break;
                case HTTP_WIFI_CONNECT_SUCCESS:
                    ESP_LOGI(TAG, "HTTP server monitor task: WIFI connection success");
                    break;
                case HTTP_WIFI_CONNECT_FAILED:
                    ESP_LOGI(TAG, "HTTP server monitor task: WIFI connection failed, stopping HTTP server");
                    break;
                case HTTP_OTA_UPDATE_INIT:
                    ESP_LOGI(TAG, "HTTP server monitor task: OTA update initiated");
                    break;
                case HTTP_OTA_UPDATE_SUCCESS:
                    ESP_LOGI(TAG, "HTTP server monitor task: OTA update success");
                    break;
                case HTTP_OTA_UPDATE_FAILED:
                    ESP_LOGI(TAG, "HTTP server monitor task: OTA update failed");
                    break;
                default:
                    ESP_LOGW(TAG, "HTTP server monitor task: Unknown message ID");
                    break;
            }
        }
    }
}

/*
jquery get handler is called when accessing the webpage to get jquery file
*/
static esp_err_t jquery_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Serving jquery file");
    httpd_resp_set_type(req, "application/javascript");
    httpd_resp_send(req, (const char *)jquery_3_3_1_min_js_start, jquery_3_3_1_min_js_end - jquery_3_3_1_min_js_start);
    return ESP_OK;
}

/*
send the index.html file to the client
*/
static esp_err_t index_html_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Serving index.html file");
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, (const char *)index_html_start, index_html_end - index_html_start);
    return ESP_OK;
}

/*
sends the app.css file to the client
*/
static esp_err_t app_css_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Serving app.css file");
    httpd_resp_set_type(req, "text/css");
    httpd_resp_send(req, (const char *)app_css_start, app_css_end - app_css_start);
    return ESP_OK;
}

/*
sends the app.js file to the client
*/
static esp_err_t app_js_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Serving app.js file");
    httpd_resp_set_type(req, "application/javascript");
    httpd_resp_send(req, (const char *)app_js_start, app_js_end - app_js_start);
    return ESP_OK;
}

/*
sends the favicon.ico file to the client
*/
static esp_err_t favicon_ico_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Serving favicon.ico file");
    httpd_resp_set_type(req, "image/x-icon");
    httpd_resp_send(req, (const char *)favicon_ico_start, favicon_ico_end - favicon_ico_start);
    return ESP_OK;
}

/*
set up default http server configuration
*/
static httpd_handle_t http_server_configure(void)
{
    //generate default server configuration
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    //create HTTP server monitor task
    //xTaskCreatePinnedToCore(http_server_monitor_task, "http_server_monitor_task", HTTP_SERVER_MONITOR_STACK_SIZE, NULL, HTTP_SERVER_MONITOR_TASK_PRIORITY, &http_server_monitor_task_handle, HTTP_SERVER_MONITOR_TASK_CORE_ID);
    
    //create message queue
    http_server_queue_handle = xQueueCreate(3, sizeof(http_server_queue_message_t));

    //specific core ID for the HTTP server task
    config.core_id = HTTP_SERVER_TASK_CORE_ID;

    //set the default priority for the HTTP server task
    config.task_priority = HTTP_SERVER_TASK_PRIORITY;

    //set the stack size for the HTTP server task
    config.stack_size = HTTP_SERVER_TASK_STACK_SIZE;

    //set the maximum uri handlers
    config.max_uri_handlers = 20;

    //set the timeout limits for receiving and sending data
    config.recv_wait_timeout = 10;
    config.send_wait_timeout = 10;

    ESP_LOGI(TAG, "HTTP server configuration: core_id=%d, task_priority=%d, stack_size=%d, max_uri_handlers=%d",
         config.core_id, config.task_priority, config.stack_size, config.max_uri_handlers);

    //start the HTTP server
    if (httpd_start(&http_server_handle, &config) == ESP_OK)
    {
        ESP_LOGI(TAG, "HTTP server started successfully");

        size_t size = index_html_end - index_html_start;
        ESP_LOGI(TAG, "index.html size: %d", size);

        if (size == 0) {
        ESP_LOGE(TAG, "Embedded index.html is empty - embedding failed");
        //httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "File not embedded");
        return NULL;
        }
        //register URI handlers
        httpd_uri_t jquery_uri = {
            .uri       = "/jquery-3.3.1.min.js",
            .method    = HTTP_GET,
            .handler   = jquery_get_handler,
            .user_ctx  = NULL
        };

        httpd_register_uri_handler(http_server_handle, &jquery_uri);

        httpd_uri_t index_html_uri = {
            .uri       = "/",
            .method    = HTTP_GET,
            .handler   = index_html_get_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &index_html_uri);

        httpd_uri_t app_css_uri = {
            .uri       = "/app.css",
            .method    = HTTP_GET,
            .handler   = app_css_get_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &app_css_uri);

        httpd_uri_t app_js_uri = {
            .uri       = "/app.js",
            .method    = HTTP_GET,
            .handler   = app_js_get_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &app_js_uri);

        httpd_uri_t favicon_ico_uri = {
            .uri       = "/favicon.ico",
            .method    = HTTP_GET,
            .handler   = favicon_ico_get_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &favicon_ico_uri);

    //ESP_LOGI(TAG, "URI handlers registered successfully");

        return http_server_handle;
    }
    else
    {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return NULL;
    }
}

void http_server_start(void)
{
    //configure and start the HTTP server
    if (http_server_handle == NULL){
           http_server_handle = http_server_configure();
           ESP_LOGI(TAG, "HTTP server handle: %p", http_server_handle);
    }
}

void http_server_stop(void)
{
    //stop the HTTP server
    if (http_server_handle)
    {
        ESP_LOGI(TAG, "Stopping HTTP server");
        httpd_stop(http_server_handle);
        http_server_handle = NULL;
    }
    // if (http_server_monitor_task_handle != NULL)
    // {
    //     ESP_LOGI(TAG, "Stopping HTTP server monitor task");
    //     vTaskDelete(http_server_monitor_task_handle);
    //     http_server_monitor_task_handle = NULL;
    // }
}

BaseType_t http_server_send_message_to_queue(http_server_msg_e msg_id)
{
    http_server_queue_message_t tx_message;
    tx_message.msg_id = msg_id;
    if (http_server_queue_handle != NULL)
    {
        return xQueueSend(http_server_queue_handle, &tx_message, portMAX_DELAY);
    }
    else
    {
        ESP_LOGE(TAG, "HTTP server queue handle is NULL");
        return pdFAIL;
    }
}