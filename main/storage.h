#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>
#include <stdbool.h>

#define STORAGE_BASE "/spiffs"

void     storage_init(void);
bool     storage_write(const char *name, const unsigned char *data, size_t len);
unsigned char *storage_read(const char *name, size_t *out_len);
bool     storage_exists(const char *name);
bool     storage_remove(const char *name);
void     storage_list(void);
size_t   storage_used_bytes(void);

#endif
