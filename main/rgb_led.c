#include <stdbool.h>
#include "driver/ledc.h"
#include "rgb_led.h"

ledc_info_t ledc_channels[RGB_LED_CHANNEL_NUM]; 
bool g_pwm_init_handle = false;
/*
Initialize RGB LED settings per channel
*/
static void rgb_pwm_init(void){
    ledc_channels[0].channel = LEDC_CHANNEL_0;
    ledc_channels[0].gpio = RGB_RED_GPIO;
    ledc_channels[0].mode = LEDC_LOW_SPEED_MODE;
    ledc_channels[0].timer_index = LEDC_TIMER_0;

    ledc_channels[1].channel = LEDC_CHANNEL_1;
    ledc_channels[1].gpio = RGB_GREEN_GPIO;
    ledc_channels[1].mode = LEDC_LOW_SPEED_MODE;
    ledc_channels[1].timer_index = LEDC_TIMER_0;

    ledc_channels[2].channel = LEDC_CHANNEL_2;
    ledc_channels[2].gpio = RGB_BLUE_GPIO;
    ledc_channels[2].mode = LEDC_LOW_SPEED_MODE;
    ledc_channels[2].timer_index = LEDC_TIMER_0;

    ledc_timer_config_t ledc_timer = {
        .duty_resolution = LEDC_TIMER_8_BIT,
        .freq_hz = 100,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
    };
    ledc_timer_config(&ledc_timer);

    for(int i = 0; i < RGB_LED_CHANNEL_NUM; i++){
        ledc_channel_config_t ledc_channel = {
            .channel    = ledc_channels[i].channel,
            .duty       = 0,
            .gpio_num   = ledc_channels[i].gpio,
            .speed_mode = ledc_channels[i].mode,
            .hpoint     = 0,
            .timer_sel  = ledc_channels[i].timer_index,
            .intr_type  = LEDC_INTR_DISABLE
        };
        ledc_channel_config(&ledc_channel);
    }
    g_pwm_init_handle = true;
}

/* 
Set the RGB LED color 
*/
static void rgb_set_color(uint8_t red, uint8_t green, uint8_t blue){
    ledc_set_duty(ledc_channels[0].mode, ledc_channels[0].channel, red);
    ledc_update_duty(ledc_channels[0].mode, ledc_channels[0].channel);

    ledc_set_duty(ledc_channels[1].mode, ledc_channels[1].channel, green);
    ledc_update_duty(ledc_channels[1].mode, ledc_channels[1].channel);

    ledc_set_duty(ledc_channels[2].mode, ledc_channels[2].channel, blue);
    ledc_update_duty(ledc_channels[2].mode, ledc_channels[2].channel);
}

void rgb_wifi_app_started(void){

    if(!g_pwm_init_handle)
    {
        rgb_pwm_init();
    }
    rgb_set_color(255, 0, 0); // Red
    
}

void rgb_http_server_start(void){

    if(!g_pwm_init_handle)
    {
        rgb_pwm_init();
    }
    rgb_set_color(0, 0, 255); // Blue
}

void rgb_wifi_connected(void){

    if(!g_pwm_init_handle)
    {
        rgb_pwm_init();
    }
    rgb_set_color(0, 255, 0); // Green
}