#ifndef UI_STATE_H
#define UI_STATE_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <freertos/semphr.h> 

// ─── Player state (display_task reads, audio_task writes via audioState) ───
struct UIState {
    char song[32]   = "Loading...";
    char artist[32] = "";
    int  progress   = 0;
    bool playing    = false;
    int  currentTime = 0;
    int  duration    = 1;
    int  volume      = 15;
    bool showQR      = false;
};

// ─── Button events ────────────────────────────────────────────────────────
enum ButtonEvent {
    BTN_NONE = 0,
    BTN_PLAY_PAUSE,
    BTN_NEXT_SONG,
    BTN_PREV_SONG,
    BTN_QR_TOGGLE
};

// ─── Audio commands (display/button → audio_task) ─────────────────────────
enum AudioCmd {
    CMD_NONE = 0,
    CMD_PLAYPAUSE,
    CMD_NEXT,
    CMD_PREV,
    CMD_PLAY_FIRST
};

// ─── Queues ───────────────────────────────────────────────────────────────
extern QueueHandle_t buttonQueue;
extern QueueHandle_t pottenQueue;
extern QueueHandle_t audioCmdQueue;

// ─── Mutex ────────────────────────────────────────────────────────────────
extern SemaphoreHandle_t sdMutex;

#endif
