#include <Arduino.h>
#include <SD.h>
#include "sdcard.h"

std::vector<String> songs;
int currentSong = 0;

bool sdcard_init()
{
    // SD already init'd in main.cpp via SPI.begin()
    // ฟังก์ชันนี้ไว้ใช้ถ้าต้องการ re-mount
    return SD.begin(5);
}

void sdcard_load_songs()
{
    File root = SD.open("/Music");
    if (!root || !root.isDirectory()) {
        Serial.println("[SD] Cannot open /Music folder");
        return;
    }

    songs.clear();
    int index = 0;
    Serial.println("\n[SD] ===== SONG LIST =====");

    File file = root.openNextFile();
    while (file) {
        if (!file.isDirectory()) {
            String name = file.name();
            if (name.endsWith(".mp3")) {
                songs.push_back("/Music/" + name);
                Serial.printf("  %d -> %s\n", index++, name.c_str());
            }
        }
        file = root.openNextFile();
    }
    root.close();
    Serial.printf("[SD] Total: %d songs\n\n", (int)songs.size());
}

String getCurrentSong()
{
    if (songs.empty()) return "No Song";
    const String& path = songs[currentSong];
    int idx = path.lastIndexOf('/');
    String name = (idx != -1) ? path.substring(idx + 1) : path;
    // ตัด .mp3 ออก
    if (name.endsWith(".mp3")) name = name.substring(0, name.length() - 4);
    return name;
}
