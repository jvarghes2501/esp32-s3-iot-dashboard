#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_ota_ops.h"
#include "sys/param.h"
#include "cJSON.h"
#include "wifi_app.h"
#include "http_server.h"
#include "DHT22.h"
static const char *TAG = "http_server";

//HTTP server task handle
static httpd_handle_t http_server_handle = NULL;

//HTTP server monitor task handle
static TaskHandle_t http_server_monitor_task_handle = NULL;

//queue handle for main events handling
static QueueHandle_t http_server_queue_handle = NULL;

//firmware update status
static int g_ota_update_status = OTA_UPDATE_PENDING;

//wifi connection status
static int g_wifi_connection_status = NONE;

/*
ESP32 timer config
*/
const esp_timer_create_args_t firmware_update_reset_args = {
    .callback = &http_server_firmware_update_reset_callback,
    .name = "firmware_update_reset_timer", 
    .arg = NULL,
    .dispatch_method = ESP_TIMER_TASK
};
esp_timer_handle_t firmware_update_reset_timer;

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
check the g_firmware_update_status variable and restart the esp if the firmware update was successful
*/
static void http_server_firmware_update_reset(void)
{
    if(g_ota_update_status == OTA_UPDATE_SUCCESS)
    {
        ESP_LOGI(TAG, "Firmware update successful, restarting ESP32...");
        ESP_ERROR_CHECK( esp_timer_create(&firmware_update_reset_args, &firmware_update_reset_timer) );
        ESP_ERROR_CHECK(esp_timer_start_once(firmware_update_reset_timer, 8000000));  //8 second delay before restart
    }
    else
    {
        ESP_LOGI(TAG, "Firmware update not successful, not restarting ESP32");
    }
}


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
                    g_wifi_connection_status = HTTP_SERVER_WIFI_STATUS_CONNECTING;
                    break;
                case HTTP_WIFI_CONNECT_SUCCESS:
                    ESP_LOGI(TAG, "HTTP server monitor task: WIFI connection success");
                    g_wifi_connection_status = HTTP_SERVER_WIFI_STATUS_CONNECT_SUCCESS;
                    break;
                case HTTP_WIFI_CONNECT_FAILED:
                    ESP_LOGI(TAG, "HTTP server monitor task: WIFI connection failed, stopping HTTP server");
                    g_wifi_connection_status = HTTP_SERVER_WIFI_STATUS_CONNECT_FAILED;
                    break;
                case HTTP_OTA_UPDATE_SUCCESS:
                    ESP_LOGI(TAG, "HTTP server monitor task: OTA update success");
                    g_ota_update_status = OTA_UPDATE_SUCCESS;
                    http_server_firmware_update_reset();
                    break;
                case HTTP_OTA_UPDATE_FAILED:
                    ESP_LOGI(TAG, "HTTP server monitor task: OTA update failed");
                    g_ota_update_status = OTA_UPDATE_FAILED;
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
OTA status handler responds with firmware update status and date/time when page is requested
*/
esp_err_t ota_status_post_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "OTA status handler called");

    char resp_str[128];
    sprintf(resp_str,"{\"ota_update_status\": %d, \"compile_time\": \"%s\", \"compile_date\": \"%s\"}", g_ota_update_status, __TIME__, __DATE__);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    return ESP_OK;
}

/*
Sensor data handler responds with temperature and humidity readings
*/
esp_err_t sensor_data_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Sensor data handler called");

    extern float getTemperature();
    extern float getHumidity();

    float temperature = getTemperature();
    float humidity = getHumidity();

    char resp_str[128];
    sprintf(resp_str,"{\"temperature\": %.1f, \"humidity\": %.1f}", temperature, humidity);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    return ESP_OK;
}

/*
function will receive the .bin file via the web page and handle the firmware update process
*/
esp_err_t ota_update_post_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "OTA update handler called");
    
    esp_ota_handle_t ota_handle;

    char ota_buffer[1024];
    int content_length = req->content_len;
    int content_received = 0;
    int rcvd_len; 
    bool b_req_body_started = false;
    bool b_flash_success = false; 

    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);

    do{

        //receive data from client
        rcvd_len = httpd_req_recv(req, ota_buffer, MIN(content_length, sizeof(ota_buffer)));
        if (rcvd_len < 0) 
        {

            if (rcvd_len == HTTPD_SOCK_ERR_TIMEOUT) {
                //timeout occurred
                ESP_LOGW(TAG, "OTA update: Receive timeout");
                continue;
            }
            ESP_LOGE(TAG, "OTA update: Error receiving data");
            return ESP_FAIL;
        }
        ESP_LOGI(TAG, "OTA update: content received: %d  of %d ", content_received, content_length);
            if (!b_req_body_started)
            {
                b_req_body_started = true;
                //get location of .bin file content (remove web form data)
                char *bin_start = strstr(ota_buffer, "\r\n\r\n")+4;
                int bin_size = rcvd_len - (bin_start - ota_buffer);
                ESP_LOGI(TAG," OTA update: Starting OTA update, size=%d", content_length);

                esp_err_t err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &ota_handle);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "OTA update: esp_ota_begin failed, error=%d", err);
                    return ESP_FAIL;
                }
                else{
                    ESP_LOGI(TAG, "Writing to partition subtype %d at offset 0x%08x",
                             update_partition->subtype, update_partition->address);
                }
                //write first chunk of data
                esp_ota_write(ota_handle, bin_start, bin_size);
                content_received += bin_size;
            }
            else{
                //write subsequent chunks of data
                esp_ota_write(ota_handle, ota_buffer, rcvd_len);
                content_received += rcvd_len;
            }
        
    }
    while(rcvd_len > 0 && content_received < content_length); 
    if (esp_ota_end(ota_handle) == ESP_OK) {
        if (esp_ota_set_boot_partition(update_partition) == ESP_OK) {
            const esp_partition_t *boot_partition = esp_ota_get_boot_partition();
            ESP_LOGI(TAG, "OTA update: Next boot partition subtype %d at offset 0x%08x",
                     boot_partition->subtype, boot_partition->address);
            b_flash_success = true;
        }
        else{
            ESP_LOGE(TAG, "OTA update: esp_ota_set_boot_partition failed!");
            //b_flash_success = false;

        }
        ESP_LOGI(TAG, "OTA update: OTA update successful, rebooting to new firmware");
    } 
    else {
        ESP_LOGE(TAG, "OTA update: esp_ota_end failed!");
        //b_flash_success = false;
    }
    if(b_flash_success)
    {
        //send message to monitor task
        http_server_send_message_to_queue(HTTP_OTA_UPDATE_SUCCESS);
    }
    else
    {
        //send message to monitor task
        http_server_send_message_to_queue(HTTP_OTA_UPDATE_FAILED);
    }
    return ESP_OK;
}

/*
WiFi connect handler receives SSID and password from web page and attempts to connect
*/
esp_err_t wifi_connect_post_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "WiFi connect handler called");

    char buf[256];
    int ret, remaining = req->content_len;

    // Read the request body
    if (remaining >= sizeof(buf)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Request too large");
        return ESP_FAIL;
    }

    ret = httpd_req_recv(req, buf, remaining);
    if (ret <= 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to read request");
        return ESP_FAIL;
    }

    buf[ret] = '\0'; // Null terminate

    // Parse JSON
    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }

    cJSON *ssid_json = cJSON_GetObjectItem(root, "ssid");
    cJSON *password_json = cJSON_GetObjectItem(root, "password");

    if (!cJSON_IsString(ssid_json) || !cJSON_IsString(password_json)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing ssid or password");
        return ESP_FAIL;
    }

    const char *ssid = ssid_json->valuestring;
    const char *password = password_json->valuestring;

    ESP_LOGI(TAG, "Attempting to connect to SSID: %s", ssid);

    // Here we would call a function to connect to the WiFi

    wifi_config_t* wifi_config = wifi_app_get_wifi_config();
    memset(wifi_config, 0x00, sizeof(wifi_config_t));
    memcpy(wifi_config->sta.ssid, ssid, strlen(ssid));
    memcpy(wifi_config->sta.password, password, strlen(password));
    wifi_app_send_message(WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER);

    char resp_str[128];
    sprintf(resp_str, "{\"status\": \"success\", \"message\": \"Connecting to %s\"}", ssid);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));

    cJSON_Delete(root);
    return ESP_OK;
}

/*
WiFi status handler returns current WiFi connection status
*/
esp_err_t wifi_status_get_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "WiFi status handler called");

    wifi_ap_record_t ap_info;
    esp_err_t ret = esp_wifi_sta_get_ap_info(&ap_info);

    char ssid[33] = "";
    int rssi = 0;
    char status_str[20] = "";

    if (ret == ESP_OK) {
        memcpy(ssid, ap_info.ssid, sizeof(ap_info.ssid));
        ssid[sizeof(ap_info.ssid)] = '\0';
        rssi = ap_info.rssi;
        strcpy(status_str, "connected");
    } else {
        strcpy(status_str, "disconnected");
    }

    char resp_str[256];
    sprintf(resp_str, "{\"status\": \"%s\", \"ssid\": \"%s\", \"rssi\": %d}", status_str, ssid, rssi);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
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
    xTaskCreatePinnedToCore(http_server_monitor_task, "http_server_monitor_task", HTTP_SERVER_MONITOR_STACK_SIZE, NULL, HTTP_SERVER_MONITOR_TASK_PRIORITY, &http_server_monitor_task_handle, HTTP_SERVER_MONITOR_TASK_CORE_ID);
    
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

        
        httpd_uri_t ota_update_uri = {
            .uri       = "/OTAupdate",
            .method    = HTTP_POST,
            .handler   = ota_update_post_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &ota_update_uri);

        httpd_uri_t ota_status_uri = {
            .uri       = "/OTAstatus",
            .method    = HTTP_POST,
            .handler   = ota_status_post_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &ota_status_uri);

        httpd_uri_t sensor_data_uri = {
            .uri       = "/sensordata",
            .method    = HTTP_GET,
            .handler   = sensor_data_get_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &sensor_data_uri);

        httpd_uri_t wifi_connect_uri = {
            .uri       = "/connectwifi",
            .method    = HTTP_POST,
            .handler   = wifi_connect_post_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &wifi_connect_uri);

        httpd_uri_t wifi_status_uri = {
            .uri       = "/wifistatus",
            .method    = HTTP_GET,
            .handler   = wifi_status_get_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(http_server_handle, &wifi_status_uri);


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
    if (http_server_monitor_task_handle)
    {
        ESP_LOGI(TAG, "Stopping HTTP server monitor task");
        vTaskDelete(http_server_monitor_task_handle);
        http_server_monitor_task_handle = NULL;
    }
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

void http_server_firmware_update_reset_callback(void *arg){
    ESP_LOGI(TAG, "Timedout expired, restarting ESP32...");
    esp_restart();
}