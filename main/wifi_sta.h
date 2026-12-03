#ifndef WIFI_STA_H
#define WIFI_STA_H

#include <stdbool.h>

void wifi_sta_init(void);
bool wifi_sta_connected(void);
int  wifi_sta_rssi(void);

#endif
