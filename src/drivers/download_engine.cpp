#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <SD.h>
#include <ArduinoJson.h>

#include "download_engine.h"
#include "sdcard.h"
#include "../player/global_state.h"
#include "../player/UIState.h"

#define LOGI(tag, fmt, ...) Serial.printf("[INFO][%s] " fmt "\n", tag, ##__VA_ARGS__)
#define LOGW(tag, fmt, ...) Serial.printf("[WARN][%s] " fmt "\n", tag, ##__VA_ARGS__)
#define LOGE(tag, fmt, ...) Serial.printf("[ERR ][%s] " fmt "\n", tag, ##__VA_ARGS__)
#define LOG_HEAP() Serial.printf("[HEAP] free=%d min=%d\n", ESP.getFreeHeap(), ESP.getMinFreeHeap())

// ─── Config ───────────────────────────────────────────────────────────────
static const String BACKEND_BASE = domain + ":3001";
static const uint32_t POLL_MS    = 5000;

// ─── แชร์กับ audio_task: เพิ่ม flag ว่า audio กำลังใช้ SD อยู่ ─────────
// ถ้าต้องการใช้ feature นี้ เพิ่ม `volatile bool sdBusyByAudio = false;`
// ใน audiotask.cpp และ `extern volatile bool sdBusyByAudio;` ใน audiotask.h
// แล้ว set ก่อน/หลัง connecttoFS() ใน playSong()

DownloadStatus dlStatus;

void triggerNextJob()
{
    HTTPClient http;
    WiFiClient client;
    String url = String(BACKEND_BASE) + "/esp/next";
    LOGI("DL", "Trigger: %s", url.c_str());
    http.begin(client, url);
    http.setTimeout(5000);
    int code = http.GET();
    LOGI("DL", "Trigger code: %d", code);
    LOG_HEAP();
    http.end();
}

// ─── คืนค่า bytes ที่โหลดได้ทั้งหมด (รวม startByte) ─────────────────────
// โหลดครบ  → return totalSize
// ขาดกลาง → return ตำแหน่งที่หยุด (ใช้เป็น startByte รอบถัดไป)
// error    → return -1 (เริ่มใหม่ตั้งแต่ต้น)
static int downloadChunk(const String &url, const String &filename,
                         int startByte, int &outTotalSize)
{
    LOGI("DL", "Download: %s (from byte %d)", filename.c_str(), startByte);
    LOG_HEAP();

    HTTPClient http;
    WiFiClient client;
    client.setTimeout(10);
    http.setReuse(false);
    http.begin(client, url);
    http.setTimeout(30000);

    // ── ส่ง Range header ถ้า resume ──────────────────────────────────────
    if (startByte > 0)
        http.addHeader("Range", "bytes=" + String(startByte) + "-");

    int code = http.GET();
    LOGI("DL", "HTTP code: %d", code);

    // 200 = full, 206 = partial content (resume สำเร็จ)
    if (code != HTTP_CODE_OK && code != 206) {
        LOGE("DL", "HTTP error %d", code);
        http.end();
        return -1;
    }

    int chunkSize = http.getSize();
    if (outTotalSize <= 0) {
        // รอบแรก: server ตอบ 200 → chunkSize = ขนาดไฟล์ทั้งหมด
        outTotalSize = chunkSize;
    }
    // รอบ resume: server ตอบ 206 → chunkSize = ส่วนที่เหลือ, outTotalSize ถูก set แล้ว
    LOGI("DL", "Total: %d | This session: %d", outTotalSize, chunkSize);

    // ── เปิดไฟล์ (append ถ้า resume, write ถ้าเริ่มใหม่) ─────────────────
    if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(5000)) != pdTRUE) {
        LOGE("DL", "sdMutex timeout (open)");
        http.end();
        return startByte;
    }
    File file = SD.open("/Music/" + filename, (startByte > 0) ? FILE_APPEND : FILE_WRITE);
    xSemaphoreGive(sdMutex);

    if (!file) {
        LOGE("DL", "Open file fail");
        http.end();
        return -1;
    }

    WiFiClient *stream = http.getStreamPtr();
    uint8_t buf[4096];

    int got        = startByte;  // นับจากต้นไฟล์
    int lastGot    = got;
    uint32_t lastLog   = millis();
    uint32_t lastData  = millis();
    uint32_t startTime = millis();

    LOGI("DL", "Streaming...");

    while (http.connected() && (outTotalSize < 0 || got < outTotalSize))
    {
        int avail = stream->available();

        if (avail > 0) {
            int n = stream->readBytes(buf, min(avail, (int)sizeof(buf)));
            if (n > 0) {
                if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
                    file.write(buf, n);
                    xSemaphoreGive(sdMutex);
                } else {
                    LOGW("DL", "sdMutex busy — chunk skipped");
                }
                got      += n;
                lastData  = millis();
                if (outTotalSize > 0)
                    dlStatus.percent = (got * 100) / outTotalSize;
            }
        } else {
            if (millis() - lastData > 8000) {
                LOGE("DL", "Stream timeout");
                break;
            }
        }

        if (got == lastGot) {
            if (millis() - lastData > 8000) {
                LOGE("DL", "Download stuck");
                break;
            }
        } else {
            lastGot = got;
        }

        if (millis() - startTime > 120000) {
            LOGE("DL", "Hard timeout");
            break;
        }

        if (millis() - lastLog > 1000) {
            LOGI("DL", "Progress: %d/%d (%d%%)", got, outTotalSize, dlStatus.percent);
            LOG_HEAP();
            lastLog = millis();
        }

        vTaskDelay(2);
    }

    if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(3000)) == pdTRUE) {
        file.close();
        xSemaphoreGive(sdMutex);
    } else {
        file.close();
        LOGW("DL", "sdMutex timeout (close)");
    }

    http.end();
    LOGI("DL", "Session done: %d / %d bytes", got, outTotalSize);
    return got;
}

static void sendAck(const String &filename)
{
    LOGI("DL", "Send ACK: %s", filename.c_str());
    HTTPClient http;
    WiFiClient client;
    http.begin(client, String(BACKEND_BASE) + "/esp/ack");
    http.addHeader("Content-Type", "application/json");
    int code = http.POST("{\"filename\":\"" + filename + "\"}");
    LOGI("DL", "ACK code: %d", code);
    http.end();
}

void download_client_task(void *param)
{
    LOGI("DL", "Poll task started");
    LOG_HEAP();

    while (1)
    {
        if (WiFi.status() == WL_CONNECTED && !dlStatus.isDownloading)
        {
            triggerNextJob();

            HTTPClient http;
            WiFiClient client;
            client.setTimeout(10);
            http.setReuse(false);

            String url = String(BACKEND_BASE) + "/esp/status";
            LOGI("DL", "Poll: %s", url.c_str());
            http.begin(client, url);
            http.setTimeout(8000);

            int code = http.GET();

            if (code == HTTP_CODE_OK)
            {
                String payload = http.getString();
                DynamicJsonDocument doc(512);

                if (!deserializeJson(doc, payload) && doc["pending"].as<bool>())
                {
                    String fileUrl = doc["url"].as<String>();
                    String file    = doc["filename"].as<String>();
                    http.end();

                    dlStatus.isDownloading = true;
                    dlStatus.percent       = 0;
                    strncpy(dlStatus.currentFileName, file.c_str(), 63);

                    // ── Resume loop: retry สูงสุด 10 ครั้ง ──────────────
                    // แต่ละรอบต่อจาก byte ที่ค้างไว้ ไม่เริ่มใหม่จาก 0
                    bool ok        = false;
                    int  resumeAt  = 0;
                    int  totalSize = -1;

                    for (int attempt = 0; attempt < 10 && !ok; attempt++)
                    {
                        if (attempt > 0) {
                            LOGW("DL", "Retry %d — resume from byte %d", attempt, resumeAt);
                            vTaskDelay(pdMS_TO_TICKS(2000));
                        }

                        int result = downloadChunk(fileUrl, file, resumeAt, totalSize);

                        if (result < 0) {
                            // HTTP error → เริ่มใหม่จาก 0 ลบไฟล์เดิม
                            LOGE("DL", "Fatal error — restart from 0");
                            resumeAt  = 0;
                            totalSize = -1;
                            if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(3000)) == pdTRUE) {
                                SD.remove("/Music/" + file);
                                xSemaphoreGive(sdMutex);
                            }
                        } else if (totalSize > 0 && result >= totalSize) {
                            LOGI("DL", "Complete! %d bytes", result);
                            ok = true;
                        } else {
                            // โหลดได้บางส่วน → resume จากตรงนี้รอบหน้า
                            resumeAt = result;
                            LOGW("DL", "Partial %d/%d — will resume", resumeAt, totalSize);
                        }
                    }

                    LOGI("DL", "Download result: %d", ok);

                    if (ok) {
                        if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(5000)) == pdTRUE) {
                            sdcard_load_songs();
                            xSemaphoreGive(sdMutex);
                        }
                        sendAck(file);
                    } else {
                        // ล้มเหลวทุก attempt → ลบไฟล์กึ่งสำเร็จ
                        LOGE("DL", "All attempts failed — deleting partial file");
                        if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(3000)) == pdTRUE) {
                            SD.remove("/Music/" + file);
                            xSemaphoreGive(sdMutex);
                        }
                    }

                    dlStatus.isDownloading        = false;
                    dlStatus.percent              = 0;
                    dlStatus.currentFileName[0]   = '\0';
                } else {
                    http.end();
                }
            } else {
                http.end();
            }
        }

        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}