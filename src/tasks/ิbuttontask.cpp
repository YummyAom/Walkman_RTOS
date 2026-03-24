#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <./player/UIState.h>

#define BTN_PLAYPAUSE 14
#define BTN_NEXT 16
#define BTN_PREV 13
#define BTN_QR 27

// extern QueueHandle_t buttonQueue;

void button_task(void *pv)
{
    pinMode(BTN_PLAYPAUSE, INPUT_PULLUP);
    pinMode(BTN_NEXT, INPUT_PULLUP);
    pinMode(BTN_PREV, INPUT_PULLUP);
    pinMode(BTN_QR, INPUT_PULLUP);

    int lastPlay = 1, lastNext = 1, lastPrev = 1, lastQR = 1;
    bool isPlaying = false;

    while (1)
    {
        int play = digitalRead(BTN_PLAYPAUSE);
        int next = digitalRead(BTN_NEXT);
        int prev = digitalRead(BTN_PREV);
        int qr = digitalRead(BTN_QR);
        // -------- PLAY/PAUSE --------
        if (play == 0 && lastPlay == 1)
        {
            ButtonEvent ev = BTN_PLAY_PAUSE;
            xQueueSend(buttonQueue, &ev, 0);

            isPlaying = !isPlaying;

            Serial.print(">>> BUTTON: ");
            if (isPlaying)
                Serial.println("PLAY");
            else
                Serial.println("PAUSE");
        }

        // -------- NEXT --------
        if (next == 0 && lastNext == 1)
        {
            ButtonEvent ev = BTN_NEXT_SONG;
            xQueueSend(buttonQueue, &ev, 0);

            Serial.println(">>> BUTTON: NEXT");
        }

        // -------- PREV --------
        if (prev == 0 && lastPrev == 1)
        {
            ButtonEvent ev = BTN_PREV_SONG;
            xQueueSend(buttonQueue, &ev, 0);

            Serial.println(">>> BUTTON: PREV");
        }

        if (qr == 0 && lastQR == 1)
        {
            ButtonEvent ev = BTN_QR_TOGGLE;
            xQueueSend(buttonQueue, &ev, 0);

            Serial.println(">>> BUTTON: QR TOGGLE");
        }

        lastPlay = play;
        lastNext = next;
        lastPrev = prev;
        lastQR = qr;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}