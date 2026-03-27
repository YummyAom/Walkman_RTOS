#include <Arduino.h>
#include "../drivers/sdcard.h"
#include "../player/sysevents.h"
#include "../player/UIState.h"
#include "storagetask.h"

extern std::vector<String> songs;

void storage_task(void *param)
{
    // SD mutex: ป้องกัน audio_task ที่กำลังจะ start เข้า SD พร้อมกัน
    if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(5000)) == pdTRUE) {
        sdcard_load_songs();
        xSemaphoreGive(sdMutex);
    } else {
        Serial.println("[STORAGE] ERROR: cannot acquire sdMutex");
    }

    // Signal ให้ audio_task รู้ว่าเพลงพร้อมแล้ว
    xEventGroupSetBits(sysEvents, EVT_SONGS_READY);
    Serial.printf("[STORAGE] %d songs ready\n", (int)songs.size());

    vTaskDelete(NULL); // task นี้ทำงานครั้งเดียวแล้วตาย
}
