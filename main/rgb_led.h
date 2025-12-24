#define RGB_RED_GPIO   4
#define RGB_GREEN_GPIO 5
#define RGB_BLUE_GPIO  6

#define RGB_LED_CHANNEL_NUM 3

typedef struct {
    int channel; 
    int gpio; 
    int mode; 
    int timer_index; 
}ledc_info_t;

/*
Color to indictate wifi application started
*/
void rgb_wifi_app_started(void);

/*
Color to indicate http server started
*/
void rgb_http_server_start(void);

/*
Color to indicate ESP32 connected to access point
*/

void rgb_wifi_connected(void);
