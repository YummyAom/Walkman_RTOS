#ifndef DOWNLOAD_ENGINE_H
#define DOWNLOAD_ENGINE_H

#include <Arduino.h>

static bool downloadMp3(const String &url, const String &filename);
void download_client_task(void *param);
static void sendAck(const String &filename);

#endif
