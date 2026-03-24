#ifndef POT_TASK_H
#define POT_TASK_H

#include <Arduino.h>

#ifndef POTPIN
#define POTPIN 34
#endif

extern QueueHandle_t potQueue;


void pot_task(void *param);

#endif