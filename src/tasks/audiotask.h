#ifndef AUDIOTASK_H
#define AUDIOTASK_H

#include <Arduino.h>
#include <Audio.h>
#include "../player/UIState.h"

extern Audio audio;
extern volatile bool isChangingSong;
extern volatile int  audioVolume;

struct AudioState {
    volatile uint32_t currentTime = 0;
    volatile uint32_t duration    = 0;
    volatile bool     isRunning   = false;
    volatile bool     isPaused    = false; 
};
extern AudioState audioState;

void audio_task(void *param);

#endif
