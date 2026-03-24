#include <Arduino.h>
#include "./player/UIState.h"
#define POTPIN 34

void pot_task(void *param)
{
    pinMode(POTPIN, INPUT);
    int lastVolume = -1;
    while (1)
    {
        int rawValue = analogRead(POTPIN);
        int currentVolume = map(rawValue, 0, 4095, 0, 100);
        if(currentVolume != lastVolume){
            xQueueSend(pottenQueue, &currentVolume, 0);
            lastVolume = currentVolume;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}