/**
 * download_engine.cpp
 * 
 * Web server รับ URL → คุยกับ Cloud → โหลด MP3 ลง SD
 * ใช้ sdMutex ทุกครั้งที่เขียน SD เพื่อไม่ชนกับ audio_task
 */

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <SD.h>
#include <ArduinoJson.h>

#include "download_engine.h"
#include "sdcard.h"
#include "../player/global_state.h"
#include "../player/UIState.h"  // for sdMutex

// ─── Config ───────────────────────────────────────────────────────────────
static const char *cloudServer = "http://10.47.141.148:3000/get-audio";
static const char *apiKey      = "MY_WALKMAN_KEY_123";

// ─── Web UI ───────────────────────────────────────────────────────────────
static const char *HTML_INDEX = R"=====(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Walkman Downloader</title>
  <link href="https://fonts.googleapis.com/css2?family=Oswald:wght@600&family=Inter:wght@400;800&display=swap" rel="stylesheet">
  <style>
    body { background:#050505; display:flex; justify-content:center; align-items:center; min-height:100vh; margin:0; font-family:'Inter',sans-serif; }
    .device { width:360px; background:#244182; border-radius:12px; overflow:hidden; box-shadow:0 40px 80px rgba(0,0,0,.8); border:2px solid #1a1a1a; }
    .silver { height:70px; background:linear-gradient(180deg,#f5f5f5,#d1d1d1 48%,#888 50%,#b1b1b1 52%,#e0e0e0); display:flex; justify-content:space-between; align-items:center; padding:0 20px; }
    .plate-text { color:#222; font-size:12px; font-weight:900; letter-spacing:1px; }
    .led { width:10px;height:10px;background:#f00;border-radius:50%;box-shadow:0 0 10px #f00;display:inline-block;margin-right:5px; }
    .content { padding:40px 30px; text-align:center; }
    h2 { color:#fff; font-weight:800; margin-bottom:5px; }
    p  { color:rgba(255,255,255,.5); font-size:13px; margin-bottom:25px; }
    input { width:100%; padding:15px; background:#152a55; border:none; border-radius:8px; color:#fff; margin-bottom:20px; box-shadow:inset 0 4px 10px rgba(0,0,0,.5); outline:none; }
    button { width:100%; padding:18px; background:linear-gradient(180deg,#FF9800,#E65100); border:none; border-radius:30px; color:#fff; font-weight:800; cursor:pointer; }

    .progress-box { margin-top:20px; }
    .bar-bg { width:100%; height:10px; background:#333; border-radius:5px; overflow:hidden; }
    .bar-fill { height:10px; background:orange; width:0%; transition:width 0.3s; }

    #status { margin-top:10px; color:#fff; font-size:13px; }
  </style>
</head>
<body>
  <div class="device">
    <div class="silver">
      <div class="plate-text">STEREO</div>
      <div class="plate-text"><div class="led"></div>BATT/OPR</div>
      <div class="plate-text">WM-2 PRO</div>
    </div>

    <div class="content">
      <h2>YOUTUBE DOWNLOADER</h2>
      <p>Paste your URL and press the button</p>

      <!-- 👇 เปลี่ยนเป็น JS submit -->
      <form onsubmit="startDownload(event)">
        <input id="url" type="text" placeholder="https://youtube.com/..." required>
        <button type="submit">Download Now</button>
      </form>

      <!-- 👇 progress -->
      <div class="progress-box">
        <div class="bar-bg">
          <div id="bar" class="bar-fill"></div>
        </div>
        <div id="status">Idle</div>
      </div>
    </div>
  </div>

<script>
function startDownload(e) {
  e.preventDefault();
  const url = document.getElementById("url").value;

  fetch("/dl?url=" + encodeURIComponent(url))
    .then(() => {
      document.getElementById("status").innerText = "Starting download...";
    });
}

// 👇 polling status ทุก 1 วิ
setInterval(() => {
  fetch('/status')
    .then(res => res.json())
    .then(data => {
      if (data.downloading) {
        document.getElementById("status").innerText =
          "Downloading: " + data.percent + "% (" + data.file + ")";
        document.getElementById("bar").style.width = data.percent + "%";
      } else {
        document.getElementById("status").innerText = "Idle";
        document.getElementById("bar").style.width = "0%";
      }
    });
}, 1000);
</script>

</body>
</html>
)=====";

AsyncWebServer server(80);
DownloadStatus dlStatus;

// ─── Download file to SD (with mutex) ────────────────────────────────────
void downloadFile(String url, String filename)
{
    Serial.println("[DL] Starting download...");

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.begin(client, url);

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("[DL] HTTP error: %d\n", httpCode);
        http.end();
        return;
    }

    int   totalSize      = http.getSize();
    int   downloadedSize = 0;
    int   lastPercent    = -1;

    Serial.printf("[DL] File size: %d KB\n", totalSize / 1024);

    // SD mutex — audio_task ต้องรอ
    if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(10000)) != pdTRUE) {
        Serial.println("[DL] ERROR: cannot acquire sdMutex");
        http.end();
        return;
    }

    File file = SD.open(filename, FILE_WRITE);
    if (!file) {
        xSemaphoreGive(sdMutex);
        Serial.println("[DL] ERROR: cannot open file for writing");
        http.end();
        return;
    }

    WiFiClient *stream = http.getStreamPtr();
    uint8_t buffer[2048];

    while (http.connected() && (downloadedSize < totalSize || totalSize == -1)) {
        if (stream->available()) {
            int n = stream->readBytes(buffer,
                    std::min((int)stream->available(), (int)sizeof(buffer)));
            file.write(buffer, n);
            downloadedSize += n;

            if (totalSize > 0) {
                dlStatus.percent = (downloadedSize * 100) / totalSize;
                if (dlStatus.percent % 10 == 0 && dlStatus.percent != lastPercent) {
                    Serial.printf("[DL] Progress: %d%%\n", dlStatus.percent);
                    lastPercent = dlStatus.percent;
                }
            }
        }
        vTaskDelay(1);
    }

    file.close();
    xSemaphoreGive(sdMutex);  // คืน mutex ก่อน reload songs

    dlStatus.isDownloading = false;
    Serial.println("[DL] Done! Reloading song list...");

    // Reload songs (sdcard_load_songs ต้องใช้ mutex เองด้วย)
    if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(3000)) == pdTRUE) {
        sdcard_load_songs();
        xSemaphoreGive(sdMutex);
    }

    http.end();
}

// ─── Workflow task ────────────────────────────────────────────────────────
void downloadWorkflowTask(void *param)
{
    String ytUrl = *((String *)param);
    delete (String *)param;

    Serial.printf("[DL] Requesting: %s\n", ytUrl.c_str());

    HTTPClient http;
    WiFiClient client;
    http.begin(client, cloudServer);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-api-key", apiKey);

    String body = "{\"url\":\"" + ytUrl + "\"}";
    int code = http.POST(body);

    if (code == 200) {
        DynamicJsonDocument doc(1024);
        deserializeJson(doc, http.getString());

        String title     = doc["title"].as<String>();
        String streamUrl = doc["download_url"].as<String>();

        Serial.printf("[DL] Title: %s\n", title.c_str());

        dlStatus.isDownloading = true;
        strncpy(dlStatus.currentFileName, title.c_str(), 63);

        downloadFile(streamUrl, "/Music/" + title + ".mp3");
    } else {
        Serial.printf("[DL] API error: %d\n", code);
    }

    http.end();
    vTaskDelete(NULL);
}

// ─── Init web server ──────────────────────────────────────────────────────
void downloadEngineInit()
{
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
        req->send(200, "text/html", HTML_INDEX);
    });

    server.on("/dl", HTTP_GET, [](AsyncWebServerRequest *req) {
        if (req->hasParam("url")) {
            String *url = new String(req->getParam("url")->value());
            xTaskCreatePinnedToCore(downloadWorkflowTask, "dl_task",
                                    8192, (void *)url, 1, NULL, 1);
            req->send(200, "text/plain", "Download started!");
        } else {
            req->send(400, "text/plain", "Missing url param");
        }
    });

    server.on("/status", HTTP_GET, [](AsyncWebServerRequest *req) {
        String json = "{\"downloading\":" + String(dlStatus.isDownloading ? "true" : "false") +
                      ",\"percent\":" + String(dlStatus.percent) +
                      ",\"file\":\"" + String(dlStatus.currentFileName) + "\"}";
        req->send(200, "application/json", json);
    });

    server.begin();
    Serial.println("[DL] Web server started on port 80");
}
