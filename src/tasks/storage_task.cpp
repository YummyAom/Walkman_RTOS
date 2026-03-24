#include <Arduino.h>
#include <./drivers/sdcard.h>
#include "./storagetask.h"

void storage_task(void *param)
{
    if (!sdcard_init())
    {
        Serial.println("SD init failed");
        vTaskDelete(NULL);
    }

    while (1)
    {
        Serial.println("Listing files...");
        sdcard_load_songs();
        vTaskDelete(NULL);
    }
}