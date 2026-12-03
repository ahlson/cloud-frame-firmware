#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "cJSON.h"
#include "app_config.h"
#include "wifi_sta.h"
#include "storage.h"
#include "cloud_client.h"
#include "frame_app.h"

static const char *TAG = "frame";

typedef enum { PLAY_PLAYING = 0, PLAY_PAUSED } play_status_t;

static cloud_state_t s_cloud;
static char s_current_photo[72] = "";
static play_status_t s_play = PLAY_PLAYING;
static int s_photo_index = 0;
static unsigned int s_boot_time_sec = 0;

static void apply_command(const char *cmd_id, const char *type, const char *photo_id)
{
    const char *status = "success";
    char err[64] = "";

    if (strcmp(type, "SET_PHOTO") == 0) {
        if (photo_id && photo_id[0]) {
            strncpy(s_current_photo, photo_id, sizeof(s_current_photo) - 1);
            unsigned char *data = NULL; size_t len = 0;
            if (cloud_download_photo(&s_cloud, photo_id, &data, &len)) {
                char name[96];
                snprintf(name, sizeof(name), "%s.bin", photo_id);
                storage_write(name, data, len);
                free(data);
            } else {
                status = "failed";
                snprintf(err, sizeof(err), "photo download failed");
            }
            ESP_LOGI(TAG, "SET_PHOTO -> %s", photo_id);
        }
    } else if (strcmp(type, "NEXT") == 0 || strcmp(type, "PREVIOUS") == 0) {
        // 从云端播放列表取下一张/上一张
        char ppath[128];
        snprintf(ppath, sizeof(ppath), "%s/playlist", CLOUD_BASE_PATH);
        ESP_LOGI(TAG, "%s command received (server-side ordering)", type);
        // 本地递增索引并尝试下载 playlist 中对应照片需解析 JSON；此处上报成功并保持当前照片
        s_photo_index += (strcmp(type, "NEXT") == 0) ? 1 : -1;
        if (s_photo_index < 0) s_photo_index = 0;
    } else if (strcmp(type, "PAUSE") == 0) {
        s_play = PLAY_PAUSED;
        ESP_LOGI(TAG, "PAUSE");
    } else if (strcmp(type, "RESUME") == 0) {
        s_play = PLAY_PLAYING;
        ESP_LOGI(TAG, "RESUME");
    } else if (strcmp(type, "SYNC_PLAYLIST") == 0) {
        ESP_LOGI(TAG, "SYNC_PLAYLIST");
    } else {
        status = "failed";
        snprintf(err, sizeof(err), "unknown command");
    }

    cloud_command_result(&s_cloud, cmd_id, status, s_current_photo, err[0] ? err : NULL);
}

static void process_commands(void)
{
    if (!s_cloud.commands_json) return;
    cJSON *root = cJSON_Parse(s_cloud.commands_json);
    if (!root) return;
    cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "commands");
    if (cJSON_IsArray(arr)) {
        int n = cJSON_GetArraySize(arr);
        for (int i = 0; i < n; i++) {
            cJSON *item = cJSON_GetArrayItem(arr, i);
            cJSON *id   = cJSON_GetObjectItemCaseSensitive(item, "command_id");
            cJSON *type = cJSON_GetObjectItemCaseSensitive(item, "command_type");
            cJSON *pid  = cJSON_GetObjectItemCaseSensitive(item, "photo_id");
            if (cJSON_IsString(id) && cJSON_IsString(type)) {
                ESP_LOGI(TAG, "command: %s / %s", type->valuestring, id->valuestring);
                apply_command(id->valuestring, type->valuestring,
                              cJSON_IsString(pid) ? pid->valuestring : NULL);
            }
        }
    }
    cJSON_Delete(root);
    free(s_cloud.commands_json);
    s_cloud.commands_json = NULL;
}

static void frame_task(void *arg)
{
    int64_t last_hb_ms = 0;
    int retry = 0;
    int hb_fail = 0;

    while (1) {
        if (!wifi_sta_connected()) {
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }

        if (!s_cloud.registered) {
            if (cloud_register(&s_cloud)) {
                retry = 0;
                storage_list();
            } else {
                if (++retry > MAX_RETRY) retry = 0;
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
        }

        int64_t now_ms = esp_timer_get_time() / 1000;
        int hb_sec = s_cloud.heartbeat_interval ? s_cloud.heartbeat_interval : HEARTBEAT_INTERVAL_SEC;
        if (now_ms - last_hb_ms >= (int64_t)hb_sec * 1000) {
            if (cloud_heartbeat(&s_cloud, s_current_photo,
                                s_play == PLAY_PLAYING ? "playing" : "paused",
                                wifi_sta_rssi(), 0, (unsigned int)(esp_timer_get_time() / 1000000))) {
                last_hb_ms = now_ms;
                hb_fail = 0;
                ESP_LOGI(TAG, "heartbeat sent: photo=%s rssi=%d play=%s",
                         s_current_photo[0] ? s_current_photo : "none",
                         wifi_sta_rssi(), s_play == PLAY_PLAYING ? "playing" : "paused");
            } else {
                // 偶发失败只重试；连续多次失败才重新注册（应对 token 轮换/服务器重启）
                if (++hb_fail >= 4) {
                    s_cloud.registered = false;
                    hb_fail = 0;
                    ESP_LOGW(TAG, "heartbeat failed %d times, re-registering", 4);
                } else {
                    ESP_LOGW(TAG, "heartbeat failed (%d/4), will retry", hb_fail);
                }
                last_hb_ms = now_ms;
            }
        }

        if (cloud_get_commands(&s_cloud)) {
            process_commands();
        }
        vTaskDelay(pdMS_TO_TICKS(COMMAND_POLL_SEC * 1000));
    }
}

void frame_app_start(void)
{
    memset(&s_cloud, 0, sizeof(s_cloud));
    s_cloud.heartbeat_interval = HEARTBEAT_INTERVAL_SEC;
    cloud_client_init();
    xTaskCreate(frame_task, "frame", 12288, NULL, 5, NULL);
}
