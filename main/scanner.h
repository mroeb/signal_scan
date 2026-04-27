#pragma once
#include <stdint.h>

#define MAX_NETWORKS 20

typedef struct {
    char  ssid[33];
    int8_t rssi;
    uint8_t channel;
    uint8_t authmode;   // esp_wifi authmode enum value
} wifi_network_t;

typedef struct {
    wifi_network_t networks[MAX_NETWORKS];
    int count;
    int best_channel;    // 1, 6, or 11 — least congested
} scan_result_t;

void scanner_init(void);
scan_result_t scanner_run(void);   // blocking ~2s scan