#ifndef DOWNLOAD_ENGINE_H
#define DOWNLOAD_ENGINE_H

#include <Arduino.h>

void downloadFile(String url, String filename);
void downloadWorkflowTask(void *param);
void downloadEngineInit();

#endif
