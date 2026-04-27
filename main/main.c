#include "wifi_ap.h"
#include "scanner.h"
#include "webserver.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void) {
    wifi_ap_init();
    scanner_init();
    webserver_start();

    // Nothing else needed — webserver runs in its own task
    while (1) vTaskDelay(pdMS_TO_TICKS(10000));
}