#ifndef SYSEVENTS_H
#define SYSEVENTS_H

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

extern EventGroupHandle_t sysEvents;

#define EVT_SONGS_READY  BIT0   // storage_task โหลดเพลงเสร็จ
#define EVT_WIFI_READY   BIT1   // WiFi ได้ IP แล้ว

#endif
