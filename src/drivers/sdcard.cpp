#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include "sdcard.h"
#include <vector>

#define SD_CS 5
std::vector<String> songs;
int currentSong = 0;

bool sdcard_init()
{
    if (!SD.begin(SD_CS))
    {
        Serial.println("SD Card Mount Failed");
        return false;
    }

    Serial.println("SD Card Ready");
    return true;
}

void sdcard_load_songs()
{
    File root = SD.open("/Music");

    if (!root || !root.isDirectory())
    {
        Serial.println("❌ Open /Music fail");
        return;
    }

    Serial.println("\n🎵 ===== SONG LIST =====");

    songs.clear(); // 🔥 กันซ้ำ

    File file = root.openNextFile();
    int index = 0;

    while (file)
    {
        if (!file.isDirectory())
        {
            String name = file.name();

            if (name.endsWith(".mp3"))
            {
                String path = "/Music/" + name;
                songs.push_back(path);

                Serial.print(index);
                Serial.print(" -> ");
                Serial.println(name);

                index++;
            }
        }
        file = root.openNextFile();
    }

    Serial.print("✅ Total songs: ");
    Serial.println(songs.size());
    Serial.println("========================\n");
}