#include <Arduino.h>
#include "Audio.h"
#include <SD.h>
#include "./drivers/sdcard.h"

Audio audio;

extern std::vector<String> songs;
extern int currentSong;

void playSong(int index)
{
    if (songs.empty())
        return;

    audio.stopSong();

    String path = songs[index];

    Serial.print("Playing: ");
    Serial.println(path);

    audio.connecttoFS(SD, path.c_str());
}

void audio_task(void *param)
{
    // I2S → PCM5102
    audio.setPinout(26, 25, 22);
    audio.setVolume(10);

    if (!songs.empty())
    {
        playSong(currentSong);
    }

    while (1)
    {
        audio.loop();

        vTaskDelay(1);
    }
}

void nextSong()
{
    if (songs.empty())
        return;

    currentSong++;
    if (currentSong >= songs.size())
        currentSong = 0;

    playSong(currentSong);
}

void prevSong()
{
    if (songs.empty())
        return;

    currentSong--;
    if (currentSong < 0)
        currentSong = songs.size() - 1;

    playSong(currentSong);
}