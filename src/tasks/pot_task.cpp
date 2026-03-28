#include <Arduino.h>
#include "../player/UIState.h"
#include "../tasks/pot_task.h"
#include "../tasks/audiotask.h"

#define POTPIN 34

void pot_task(void *param)
{
    pinMode(POTPIN, INPUT);
    int lastVol = -1;

    while (1) {
        int raw = analogRead(POTPIN);
        int vol = map(raw, 0, 4095, 0, 100);

        if (vol != lastVol) {
            xQueueSend(pottenQueue, &vol, 0);
            // อัปเดต audioVolume โดยตรง (atomic int, ไม่ต้องใช้ mutex)
            audioVolume = vol / 10; // 0–100 → 0–10
            lastVol = vol;
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
