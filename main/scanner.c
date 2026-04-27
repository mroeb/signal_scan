#include "led.h"
#include "scanner.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include <string.h>

static const char *TAG = "scanner";

// Classic non-overlapping 2.4GHz channels
static const int NONOVERLAP[] = {1, 6, 11};

void scanner_init(void) {
    // Nothing needed — wifi_ap_init() already started wifi
}

// Count how many networks are on or adjacent to a channel
static int channel_congestion(scan_result_t *r, int ch) {
    int score = 0;
    for (int i = 0; i < r->count; i++) {
        int diff = r->networks[i].channel - ch;
        if (diff < 0) diff = -diff;
        if (diff <= 2) score++;   // channels within ±2 interfere
    }
    return score;
}

scan_result_t scanner_run(void) {
    scan_result_t result = {0};

    // Temporarily switch to AP+STA so we can scan
    esp_wifi_set_mode(WIFI_MODE_APSTA);

    wifi_scan_config_t scan_cfg = {
        .ssid        = NULL,
        .bssid       = NULL,
        .channel     = 0,       // all channels
        .show_hidden = true,
        .scan_type   = WIFI_SCAN_TYPE_ACTIVE,
    };

    esp_err_t err = esp_wifi_scan_start(&scan_cfg, true); // blocking
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Scan failed: %s", esp_err_to_name(err));
        esp_wifi_set_mode(WIFI_MODE_AP);
        return result;
    }

    uint16_t count = MAX_NETWORKS;
    wifi_ap_record_t ap_records[MAX_NETWORKS];
    esp_wifi_scan_get_ap_records(&count, ap_records);

    result.count = count;
    for (int i = 0; i < count; i++) {
        strlcpy(result.networks[i].ssid, (char*)ap_records[i].ssid, 33);
        result.networks[i].rssi    = ap_records[i].rssi;
        result.networks[i].channel = ap_records[i].primary;
        result.networks[i].authmode = ap_records[i].authmode;
    }

    // Pick best non-overlapping channel
    int best_ch = 1, best_score = 999;
    for (int i = 0; i < 3; i++) {
        int score = channel_congestion(&result, NONOVERLAP[i]);
        ESP_LOGI(TAG, "Channel %d congestion: %d", NONOVERLAP[i], score);
        if (score < best_score) {
            best_score = score;
            best_ch = NONOVERLAP[i];
        }
    }
    result.best_channel = best_ch;

    esp_wifi_set_mode(WIFI_MODE_AP); // back to AP only
    led_set_congestion(result.count);
    return result;
}