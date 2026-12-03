#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_littlefs.h"
#include "app_config.h"
#include "storage.h"

static const char *TAG = "storage";

void storage_init(void)
{
    esp_vfs_littlefs_conf_t conf = {
        .base_path = STORAGE_BASE,
        .partition_label = STORAGE_PARTITION_LABEL,
        .format_if_mount_failed = true,
        .dont_mount = false,
        .grow_on_mount = true,
    };
    esp_err_t err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "littlefs register failed: %s", esp_err_to_name(err));
        return;
    }
    size_t total = 0, used = 0;
    if (esp_littlefs_info(STORAGE_PARTITION_LABEL, &total, &used) == ESP_OK) {
        ESP_LOGI(TAG, "LittleFS mounted: total=%u used=%u free=%u bytes",
                 total, used, total - used);
    }
}

static void make_path(char *out, size_t n, const char *name)
{
    snprintf(out, n, "%s/%s", STORAGE_BASE, name);
}

bool storage_write(const char *name, const unsigned char *data, size_t len)
{
    char path[128];
    make_path(path, sizeof(path), name);
    FILE *f = fopen(path, "wb");
    if (!f) { ESP_LOGE(TAG, "open for write failed: %s", name); return false; }
    size_t written = fwrite(data, 1, len, f);
    fclose(f);
    if (written != len) { ESP_LOGE(TAG, "short write: %s", name); return false; }
    ESP_LOGI(TAG, "saved %s (%d bytes)", name, len);
    return true;
}

unsigned char *storage_read(const char *name, size_t *out_len)
{
    char path[128];
    make_path(path, sizeof(path), name);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0) { fclose(f); return NULL; }
    unsigned char *buf = malloc(size);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, size, f);
    fclose(f);
    if (n != (size_t)size) { free(buf); return NULL; }
    *out_len = n;
    return buf;
}

bool storage_exists(const char *name)
{
    char path[128];
    make_path(path, sizeof(path), name);
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); return true; }
    return false;
}

bool storage_remove(const char *name)
{
    char path[128];
    make_path(path, sizeof(path), name);
    return unlink(path) == 0;
}

void storage_list(void)
{
    DIR *d = opendir(STORAGE_BASE);
    if (!d) return;
    struct dirent *e;
    ESP_LOGI(TAG, "--- local photos ---");
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        ESP_LOGI(TAG, "  %s", e->d_name);
    }
    closedir(d);
}

size_t storage_used_bytes(void)
{
    size_t total = 0, used = 0;
    if (esp_littlefs_info(STORAGE_PARTITION_LABEL, &total, &used) != ESP_OK) return 0;
    return used;
}
