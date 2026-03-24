#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>

#include "./tasks/audiotask.h"
#include "./tasks/storagetask.h"
#include "./tasks/displaytask.h"
#include "./tasks/buttontask.h"
#include "./tasks/pot_task.h"
#include "./drivers/download_engine.h"
#include "./player/UIState.h"

#define SD_CS 5

// Task handles
TaskHandle_t audio_h = NULL;
TaskHandle_t display_h = NULL;
TaskHandle_t storage_h = NULL;
TaskHandle_t button_h = NULL;
TaskHandle_t potten_h = NULL;

// Queue
QueueHandle_t buttonQueue;
QueueHandle_t pottenQueue;

UIState playerState;

#define WIFI_NAME "Moogo_2.4G"
#define WIFI_PASSWORD "Moo326112"

void WiFiEvent(WiFiEvent_t event)
{
    switch (event)
    {
    case SYSTEM_EVENT_STA_GOT_IP:
        Serial.print("WiFi Connected! IP: ");
        Serial.println(WiFi.localIP());
        break;
    case SYSTEM_EVENT_STA_DISCONNECTED:
        Serial.println("WiFi Lost... Retrying");
        WiFi.begin();
        break;
    }
}

void setup()
{
    Serial.begin(115200);
    playerState.volume = 30;

    // ---------- WIFI ----------
    WiFi.onEvent(WiFiEvent);
    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);

    // ---------- SD ----------
    SD.begin(SD_CS);

    // ---------- DOWNLOAD ENGINE ----------
    downloadEngineInit();

    // ---------- QUEUE ----------
    buttonQueue = xQueueCreate(10, sizeof(ButtonEvent));
    assert(buttonQueue);

    pottenQueue = xQueueCreate(5, sizeof(int));
    assert(pottenQueue);

    Serial.println("Queues created successfully!");

    // ---------- TASKS ----------
    xTaskCreate(button_task, "button", 2048, NULL, 2, &button_h);
    xTaskCreate(pot_task, "potten", 2048, NULL, 2, &potten_h);
    xTaskCreate(display_task, "display", 4096, NULL, 1, &display_h);
    xTaskCreate(storage_task, "storage", 4096, NULL, 1, &storage_h);
    Serial.println("All tasks created and running!");
}

// ---------- LOOP ----------
void loop()
{
    vTaskDelay(portMAX_DELAY);
}