#include <Arduino.h>
#include "../player/UIState.h"
#include "../tasks/buttontask.h"

#define BTN_PLAYPAUSE 14
#define BTN_NEXT 16
#define BTN_PREV 13
#define BTN_QR 27

void button_task(void *param)
{
    pinMode(BTN_PLAYPAUSE, INPUT_PULLUP);
    pinMode(BTN_NEXT, INPUT_PULLUP);
    pinMode(BTN_PREV, INPUT_PULLUP);
    pinMode(BTN_QR, INPUT_PULLUP);

    int lastPlay = 1, lastNext = 1, lastPrev = 1, lastQR = 1;

    while (1)
    {
        int play = digitalRead(BTN_PLAYPAUSE);
        int next = digitalRead(BTN_NEXT);
        int prev = digitalRead(BTN_PREV);
        int qr = digitalRead(BTN_QR);

        if (play == 0 && lastPlay == 1)
        {
            ButtonEvent ev = BTN_PLAY_PAUSE;
            xQueueSend(buttonQueue, &ev, 0);
            Serial.println(">>> BTN: PLAY/PAUSE");
        }
        if (next == 0 && lastNext == 1)
        {
            ButtonEvent ev = BTN_NEXT_SONG;
            xQueueSend(buttonQueue, &ev, 0);
            Serial.println(">>> BTN: NEXT");
        }
        if (prev == 0 && lastPrev == 1)
        {
            ButtonEvent ev = BTN_PREV_SONG;
            xQueueSend(buttonQueue, &ev, 0);
            Serial.println(">>> BTN: PREV");
        }
        if (qr == 0 && lastQR == 1)
        {
            ButtonEvent ev = BTN_QR_TOGGLE;
            xQueueSend(buttonQueue, &ev, 0);
            Serial.println(">>> BTN: QR");
        }

        lastPlay = play;
        lastNext = next;
        lastPrev = prev;
        lastQR = qr;

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
