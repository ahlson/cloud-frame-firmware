#ifndef CLOUD_CLIENT_H
#define CLOUD_CLIENT_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char command_id[64];
    char command_type[32];
    char photo_id[72];
} cloud_command_t;

typedef struct {
    char token[128];
    bool registered;
    int  heartbeat_interval;
    char *commands_json;   // 需调用方 free
    size_t commands_len;
} cloud_state_t;

void cloud_client_init(void);
bool cloud_register(cloud_state_t *st);
bool cloud_heartbeat(cloud_state_t *st, const char *photo_id, const char *status,
                     int rssi, int free_heap, unsigned int uptime);
bool cloud_get_commands(cloud_state_t *st);
bool cloud_command_result(cloud_state_t *st, const char *command_id,
                          const char *status, const char *photo_id, const char *err);
bool cloud_download_photo(cloud_state_t *st, const char *photo_id,
                          unsigned char **out_data, size_t *out_len);

#endif
