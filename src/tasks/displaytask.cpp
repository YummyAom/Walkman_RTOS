#include <Arduino.h>
#include <./drivers/display.h>


void display_task(void *param)
{
    display_init();

    UIState state; 

    state.playing = false;
    state.progress = 0;
    strcpy(state.song, "No Song");
    strcpy(state.artist, "Unknown");

    while (1)
    {
        display_update(state); 

        vTaskDelay(pdMS_TO_TICKS(60)); 
    }
}