idf_component_register(
    SRCS "main.c" "wifi_ap.c" "scanner.c" "webserver.c" "led.c"
    INCLUDE_DIRS "."
    REQUIRES esp_wifi esp_http_server nvs_flash esp_netif esp_driver_gpio
)