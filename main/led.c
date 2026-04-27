#include "led.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LED_GPIO 2

static int g_blink_ms = 1000;  // default: slow blink

static void led_task(void *arg) {
    while (1) {
        gpio_set_level(LED_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(g_blink_ms));
        gpio_set_level(LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(g_blink_ms));
    }
}

void led_init(void) {
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << LED_GPIO),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    xTaskCreate(led_task, "led", 1024, NULL, 5, NULL);
}

// Called after each scan with the network count
// 0-3 networks  -> slow blink (1000ms)
// 4-7 networks  -> medium blink (400ms)
// 8-12 networks -> fast blink (150ms)
// 13+  networks -> solid on (50ms = essentially always on)
void led_set_congestion(int network_count) {
    if      (network_count <= 3)  g_blink_ms = 1000;
    else if (network_count <= 7)  g_blink_ms = 400;
    else if (network_count <= 12) g_blink_ms = 150;
    else                          g_blink_ms = 50;
}