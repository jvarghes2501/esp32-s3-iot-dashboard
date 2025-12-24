#include "rgb_led.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
void app_main(void)
{
    while (true){
        rgb_wifi_app_started();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        rgb_wifi_connected();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        rgb_http_server_start();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}
