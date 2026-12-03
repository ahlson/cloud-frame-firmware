#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "mbedtls/sha256.h"
#include "app_config.h"
#include "cloud_client.h"

static const char *TAG = "cloud";

/* 统一的 HTTP 响应收集上下文：事件回调把 body 与指定响应头收集到内存 */
typedef struct {
    char  *body;
    size_t body_len;
    size_t body_cap;
    char   sha[65];
    bool   has_sha;
} resp_ctx_t;

static void resp_ctx_init(resp_ctx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->body_cap = 512;
    ctx->body = malloc(ctx->body_cap);
    if (ctx->body) ctx->body[0] = '\0';
}

static void resp_ctx_free(resp_ctx_t *ctx)
{
    free(ctx->body);
    ctx->body = NULL;
}

static esp_err_t resp_event_handler(esp_http_client_event_t *evt)
{
    resp_ctx_t *ctx = (resp_ctx_t *)evt->user_data;
    if (!ctx) return ESP_OK;
    if (evt->event_id == HTTP_EVENT_ON_HEADER && evt->header_key && evt->header_value) {
        if (strcasecmp(evt->header_key, "X-Photo-SHA256") == 0) {
            strncpy(ctx->sha, evt->header_value, sizeof(ctx->sha) - 1);
            ctx->has_sha = true;
        }
    } else if (evt->event_id == HTTP_EVENT_ON_DATA && evt->data && evt->data_len > 0) {
        size_t need = ctx->body_len + evt->data_len + 1;
        if (need > ctx->body_cap) {
            size_t new_cap = ctx->body_cap;
            while (new_cap < need) new_cap *= 2;
            char *nb = realloc(ctx->body, new_cap);
            if (nb) { ctx->body = nb; ctx->body_cap = new_cap; }
        }
        if (ctx->body) {
            memcpy(ctx->body + ctx->body_len, evt->data, evt->data_len);
            ctx->body_len += evt->data_len;
            ctx->body[ctx->body_len] = '\0';
        }
    }
    return ESP_OK;
}

void cloud_client_init(void)
{
    ESP_LOGI(TAG, "cloud endpoint: http://%s:%d%s", CLOUD_HOST, CLOUD_PORT, CLOUD_BASE_PATH);
}

/* 执行请求：method / body 可为 NULL；返回 HTTP 状态码，响应收集到 ctx */
static int do_request(const char *path, const cloud_state_t *st,
                      esp_http_client_method_t method, const char *payload,
                      resp_ctx_t *ctx)
{
    char url[256];
    snprintf(url, sizeof(url), "http://%s:%d%s", CLOUD_HOST, CLOUD_PORT, path);
    esp_http_client_config_t cfg = {
        .url = url,
        .timeout_ms = HTTP_TIMEOUT_MS,
        .event_handler = resp_event_handler,
        .user_data = ctx,
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return 0;
    if (st->registered && st->token[0]) {
        char auth[192];
        snprintf(auth, sizeof(auth), "Bearer %s", st->token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    esp_http_client_set_method(c, method);
    if (payload) {
        esp_http_client_set_header(c, "Content-Type", "application/json");
        esp_http_client_set_post_field(c, payload, strlen(payload));
    }
    esp_err_t err = esp_http_client_perform(c);
    int code = (err == ESP_OK) ? esp_http_client_get_status_code(c) : 0;
    if (err != ESP_OK) ESP_LOGW(TAG, "http %s failed: %s", path, esp_err_to_name(err));
    esp_http_client_cleanup(c);
    return code;
}

bool cloud_register(cloud_state_t *st)
{
    resp_ctx_t ctx;
    resp_ctx_init(&ctx);
    char body[512];
    snprintf(body, sizeof(body),
        "{\"device_id\":\"%s\",\"device_name\":\"%s\",\"chip_model\":\"ESP32-S3\","
        "\"firmware_version\":\"%s\",\"mac_address\":\"8C:45:98:8A:29:44\","
        "\"capabilities\":[\"wifi\",\"spiffs\",\"8mb_psram\"]}",
        DEVICE_ID, DEVICE_NAME, FIRMWARE_VERSION);
    int status = do_request(CLOUD_BASE_PATH "/register", st, HTTP_METHOD_POST, body, &ctx);
    ESP_LOGI(TAG, "register status=%d bodylen=%d", status, ctx.body_len);
    bool ok = false;
    if (status == 200 && ctx.body) {
        cJSON *root = cJSON_Parse(ctx.body);
        if (root) {
            cJSON *tok = cJSON_GetObjectItemCaseSensitive(root, "device_token");
            cJSON *hb  = cJSON_GetObjectItemCaseSensitive(root, "heartbeat_interval");
            if (cJSON_IsString(tok) && tok->valuestring) {
                strncpy(st->token, tok->valuestring, sizeof(st->token) - 1);
                st->registered = true;
                ok = true;
                ESP_LOGI(TAG, "registered OK, token saved (len=%d)", strlen(st->token));
            } else {
                ESP_LOGE(TAG, "device_token missing in response: %s", ctx.body);
            }
            if (cJSON_IsNumber(hb)) st->heartbeat_interval = hb->valueint;
            cJSON_Delete(root);
        } else {
            ESP_LOGE(TAG, "register response JSON parse failed: %.100s", ctx.body);
        }
    }
    resp_ctx_free(&ctx);
    return ok;
}

bool cloud_heartbeat(cloud_state_t *st, const char *photo_id, const char *status,
                     int rssi, int free_heap, unsigned int uptime)
{
    resp_ctx_t ctx;
    resp_ctx_init(&ctx);
    char body[512];
    snprintf(body, sizeof(body),
        "{\"device_id\":\"%s\",\"current_photo_id\":\"%s\",\"playback_status\":\"%s\","
        "\"wifi_rssi\":%d,\"free_heap\":%d,\"uptime\":%u,\"firmware_version\":\"%s\"}",
        DEVICE_ID, photo_id ? photo_id : "", status, rssi, free_heap, uptime, FIRMWARE_VERSION);
    char path[128];
    snprintf(path, sizeof(path), "%s/heartbeat", CLOUD_BASE_PATH);
    int code = do_request(path, st, HTTP_METHOD_POST, body, &ctx);
    resp_ctx_free(&ctx);
    if (code != 200) { ESP_LOGW(TAG, "heartbeat failed code=%d", code); return false; }
    return true;
}

bool cloud_get_commands(cloud_state_t *st)
{
    resp_ctx_t ctx;
    resp_ctx_init(&ctx);
    char path[128];
    snprintf(path, sizeof(path), "%s/commands", CLOUD_BASE_PATH);
    int code = do_request(path, st, HTTP_METHOD_GET, NULL, &ctx);
    if (code != 200 || !ctx.body) { resp_ctx_free(&ctx); return false; }
    free(st->commands_json);
    st->commands_json = ctx.body;   // 转移所有权
    st->commands_len = ctx.body_len;
    ctx.body = NULL;
    resp_ctx_free(&ctx);
    return true;
}

bool cloud_command_result(cloud_state_t *st, const char *command_id,
                          const char *status, const char *photo_id, const char *err_msg)
{
    resp_ctx_t ctx;
    resp_ctx_init(&ctx);
    char body[512];
    const char *safe_err = err_msg ? err_msg : "";
    snprintf(body, sizeof(body),
        "{\"command_id\":\"%s\",\"device_id\":\"%s\",\"status\":\"%s\","
        "\"current_photo_id\":\"%s\",\"error_message\":\"%s\"}",
        command_id, DEVICE_ID, status, photo_id ? photo_id : "", safe_err);
    char path[128];
    snprintf(path, sizeof(path), "%s/command-result", CLOUD_BASE_PATH);
    int code = do_request(path, st, HTTP_METHOD_POST, body, &ctx);
    resp_ctx_free(&ctx);
    ESP_LOGI(TAG, "command-result %s -> %d", command_id, code);
    return (code == 200);
}

bool cloud_download_photo(cloud_state_t *st, const char *photo_id,
                          unsigned char **out_data, size_t *out_len)
{
    resp_ctx_t ctx;
    resp_ctx_init(&ctx);
    char path[160];
    snprintf(path, sizeof(path), "%s/photos/%s", CLOUD_BASE_PATH, photo_id);
    int code = do_request(path, st, HTTP_METHOD_GET, NULL, &ctx);
    if (code != 200) {
        ESP_LOGW(TAG, "download %s -> HTTP %d", photo_id, code);
        resp_ctx_free(&ctx);
        return false;
    }
    size_t len = ctx.body_len;
    const char *sha_hdr = ctx.has_sha ? ctx.sha : NULL;

    unsigned char digest[32];
    char digest_hex[65];
    mbedtls_sha256((const unsigned char *)ctx.body, len, digest, 0);
    for (int i = 0; i < 32; i++) sprintf(digest_hex + i * 2, "%02x", digest[i]);
    digest_hex[64] = '\0';
    if (sha_hdr && strcasecmp(sha_hdr, digest_hex) != 0) {
        ESP_LOGE(TAG, "SHA256 mismatch! expected=%s got=%s", sha_hdr, digest_hex);
        resp_ctx_free(&ctx);
        return false;
    }
    ESP_LOGI(TAG, "photo %s downloaded %d bytes, sha256 %s", photo_id, len,
             sha_hdr ? "verified" : "(no header)");
    *out_data = (unsigned char *)ctx.body;  // 转移所有权给调用方
    *out_len = len;
    ctx.body = NULL;
    resp_ctx_free(&ctx);
    return true;
}
