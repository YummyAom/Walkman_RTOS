/**
 * main.cpp — Walkman ESP32
 *
 * Core 0: audio_task only (priority 19) — I2S uninterrupted
 * Core 1: display, button, pot, storage, wifi (lower priority)
 *
 * SPI buses:
 *   VSPI (default) SCK=18 MISO=19 MOSI=23 → SD Card (CS=5)
 *   HSPI            SCK=14 MISO=12 MOSI=13 → TFT ST7735 (CS=15)
 */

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
#include "./player/sysevents.h"

// ─── WiFi ───────────────────────────────────────────────
#define WIFI_SSID "realme X7 Pro 5G"
#define WIFI_PASSWORD "h4gtgr9p"

// ─── SD ─────────────────────────────────────────────────
#define SD_CS 5
#define SD_SCK 18
#define SD_MISO 19
#define SD_MOSI 23

// ─── Task handles ────────────────────────────────────────
static TaskHandle_t audio_h = NULL;
static TaskHandle_t display_h = NULL;
static TaskHandle_t storage_h = NULL;
static TaskHandle_t button_h = NULL;
static TaskHandle_t pot_h = NULL;

// ─── Shared resources (defined here, extern elsewhere) ───
QueueHandle_t buttonQueue = NULL;
QueueHandle_t pottenQueue = NULL;
QueueHandle_t audioCmdQueue = NULL;
SemaphoreHandle_t sdMutex = NULL;
EventGroupHandle_t sysEvents = NULL;

// ─── WiFi event ──────────────────────────────────────────
static bool serverStarted = false;  // ← เพิ่มตรงนี้

void onWiFiEvent(WiFiEvent_t event)
{
    switch (event)
    {
    case SYSTEM_EVENT_STA_GOT_IP:
        Serial.printf("[WiFi] Connected — IP: %s\n",
                      WiFi.localIP().toString().c_str());
        if (!serverStarted) {          // ← เพิ่ม
            downloadEngineInit();      // ← ย้ายมาที่นี่
            serverStarted = true;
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
void setup()
{
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[BOOT] Starting Walkman...");

    // ── SD Card on VSPI ──────────────────────────────────
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (!SD.begin(SD_CS, SPI, 16000000))
    {
        Serial.println("[BOOT] SD FAIL — halting");
        while (1)
            vTaskDelay(1000);
    }
    Serial.println("[BOOT] SD OK");

    // ── Shared primitives ────────────────────────────────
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

    // ── WiFi (Core 1 handles it via event) ───────────────
    WiFi.onEvent(onWiFiEvent);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    // // ── Download web server ──────────────────────────────
    // downloadEngineInit();

    // ── Tasks ────────────────────────────────────────────
    xTaskCreatePinnedToCore(audio_task, "audio", 1024 * 16, NULL, 19, &audio_h, 1); 
    xTaskCreatePinnedToCore(storage_task, "storage", 1024 * 6, NULL, 4, &storage_h, 1);
    xTaskCreatePinnedToCore(display_task, "display", 1024 * 5, NULL, 3, &display_h, 1);
    xTaskCreatePinnedToCore(button_task, "button", 1024 * 2, NULL, 2, &button_h, 1);
    // xTaskCreatePinnedToCore(pot_task,     "pot",     1024*2,  NULL, 2,  &pot_h,     1);

    Serial.println("[BOOT] All tasks started");
}

void loop()
{
    vTaskDelay(portMAX_DELAY);
}
