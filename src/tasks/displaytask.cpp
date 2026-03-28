#include "displaytask.h"
#include "../drivers/display.h"
#include "../drivers/sdcard.h"
#include "../tasks/audiotask.h"
#include "../player/UIState.h"

void display_task(void *param)
{
    display_init();

    UIState state;
    state.playing     = false;
    state.progress    = 0;
    state.currentTime = 0;
    state.duration    = 1;
    state.volume      = 15;

    while (1) {
        // อ่านจาก audioState (volatile struct) — ไม่แตะ audio object ตรงๆ
        String name = getCurrentSong();
        strncpy(state.song, name.c_str(), sizeof(state.song) - 1);
        state.song[sizeof(state.song) - 1] = '\0';

        state.currentTime = audioState.currentTime;
        state.duration    = (audioState.duration > 0) ? audioState.duration : 1;
        state.playing     = audioState.isRunning;
        state.progress    = (state.currentTime * 100) / state.duration;

        display_update(state);

        vTaskDelay(pdMS_TO_TICKS(100)); // 10fps — เบา SPI
    }
}
