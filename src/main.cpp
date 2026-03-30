
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include "./tasks/audiotask.h"
#include "./tasks/storagetask.h"
#include "./tasks/displaytask.h"
#include "./tasks/buttontask.h"
#include "./drivers/download_engine.h"
#include "./player/UIState.h"
#include "./player/sysevents.h"

#define WIFI_SSID "Moogo_2.4G"
#define WIFI_PASSWORD "Moo326112"
#define SD_CS 5
#define SD_SCK 18
#define SD_MISO 19
#define SD_MOSI 23

QueueHandle_t buttonQueue = NULL;
QueueHandle_t pottenQueue = NULL;
QueueHandle_t audioCmdQueue = NULL;
SemaphoreHandle_t sdMutex = NULL;
EventGroupHandle_t sysEvents = NULL;
TaskHandle_t dl_task_handle = NULL;

static void onWiFiEvent(WiFiEvent_t event)
{
    switch (event)
    {
    case SYSTEM_EVENT_STA_GOT_IP:
        Serial.printf("[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());
        // สร้าง download task ครั้งเดียวหลัง WiFi ได้ IP
        if (dl_task_handle == NULL)
        {
            xTaskCreatePinnedToCore(
                download_client_task, "dl_client",
                1024 * 10, NULL, 2, &dl_task_handle, 1);
        }
        break;
    case SYSTEM_EVENT_STA_DISCONNECTED:
        Serial.println("[WiFi] Disconnected — retrying...");
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        break;
    default:
        break;
    }
}

// เรียกจาก display.cpp ตอนกด QR ครั้งแรก
void wifi_start()
{
    WiFi.onEvent(onWiFiEvent);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.println("[WiFi] Starting (QR triggered)...");
}

void setup()
{
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[BOOT] Walkman starting...");
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (!SD.begin(SD_CS, SPI, 16000000))
    {
        Serial.println("[BOOT] SD FAIL");
        while (1)
            vTaskDelay(1000);
    }

    Serial.println("[BOOT] SD OK");
    buttonQueue = xQueueCreate(10, sizeof(ButtonEvent));
    pottenQueue = xQueueCreate(5, sizeof(int));
    audioCmdQueue = xQueueCreate(5, sizeof(AudioCmd));
    sdMutex = xSemaphoreCreateMutex();
    sysEvents = xEventGroupCreate();

    configASSERT(buttonQueue);
    configASSERT(pottenQueue);
    configASSERT(audioCmdQueue);
    configASSERT(sdMutex);
    configASSERT(sysEvents);

    // ไม่มี WiFi.begin() ที่นี่ — lazy init ตอนกด QR

    xTaskCreatePinnedToCore(audio_task, "audio", 1024 * 16, NULL, 19, NULL, 0);
    xTaskCreatePinnedToCore(storage_task, "storage", 1024 * 6, NULL, 4, NULL, 1);
    xTaskCreatePinnedToCore(display_task, "display", 1024 * 5, NULL, 3, NULL, 1);
    xTaskCreatePinnedToCore(button_task, "button", 1024 * 2, NULL, 2, NULL, 1);
    Serial.println("[BOOT] Ready — WiFi starts on QR press");
}

void loop() { vTaskDelay(portMAX_DELAY); }