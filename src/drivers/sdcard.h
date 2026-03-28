#ifndef SDCARD_H
#define SDCARD_H

#include <Arduino.h>
#include <vector>

extern std::vector<String> songs;
extern int currentSong;

bool   sdcard_init();
void   sdcard_load_songs();
String getCurrentSong();

#endif
