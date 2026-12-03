idf_component_register(
    SRCS "main.c" "wifi_sta.c" "cloud_client.c" "storage.c" "frame_app.c"
    INCLUDE_DIRS "."
    REQUIRES esp_wifi esp_event esp_http_client nvs_flash spi_flash joltwallet__littlefs esp_timer json mbedtls
)
