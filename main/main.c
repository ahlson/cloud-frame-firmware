#include "esp_log.h"
#include "nvs_flash.h"
#include "app_config.h"
#include "wifi_sta.h"
#include "storage.h"
#include "frame_app.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, " ESP32-S3 Cloud PhotoFrame Firmware %s", FIRMWARE_VERSION);
    ESP_LOGI(TAG, " Chip: ESP32-S3 N16R8 (16MB Flash / 8MB PSRAM)");
    ESP_LOGI(TAG, "========================================");

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    storage_init();
    wifi_sta_init();
    frame_app_start();

    ESP_LOGI(TAG, "setup complete, entering poll loop");
}
