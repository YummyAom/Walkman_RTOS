#ifndef UI_STATE_H
#define UI_STATE_H

struct UIState
{
    char song[32];
    char artist[32];
    int progress;
    bool playing;
    int currentTime;
    int duration;
    int volume;
    bool showQR = false;
};

enum ButtonEvent
{
    BTN_NONE,
    BTN_PLAY_PAUSE,
    BTN_NEXT_SONG,
    BTN_PREV_SONG,
    BTN_QR_TOGGLE
};

extern QueueHandle_t buttonQueue;
extern QueueHandle_t pottenQueue;

extern UIState playerState;

#endif