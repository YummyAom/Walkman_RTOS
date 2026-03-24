#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h> // ต้องลง Library เพิ่ม
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <SD.h>
#include <ArduinoJson.h>
#include "qrcode.h" // สำหรับวาด QR Code
#include "./sdcard.h"

// --- Configuration ---

const char *cloudServer = "http://192.168.1.155:3000/get-audio";
const char *apiKey = "MY_WALKMAN_KEY_123";

AsyncWebServer server(80);

struct DownloadStatus
{
    int percent = 0;
    bool isDownloading = false;
    char currentFileName[64] = "";
};
DownloadStatus dlStatus;

// --- Web Page (Sony Style) ---1qq
const char *HTML_INDEX = R"=====(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Walkman Web Downloader</title>
    <link href="https://fonts.googleapis.com/css2?family=Oswald:wght@600&family=Inter:wght@400;800&display=swap" rel="stylesheet">
    <style>
        body {
            background-color: #050505;
            display: flex;
            justify-content: center;
            align-items: center;
            min-height: 100vh;
            margin: 0;
            font-family: 'Inter', sans-serif;
        }

        /* จำลองตัวเครื่อง Walkman */
        .walkman-device {
            width: 360px;
            background-color: #244182; /* Walkman Blue */
            border-radius: 12px;
            overflow: hidden;
            box-shadow: 0 40px 80px rgba(0,0,0,0.8), inset 0 0 10px rgba(255,255,255,0.1);
            position: relative;
            border: 2px solid #1a1a1a;
        }

        /* แถบเงินด้านบน (Brushed Aluminum) */
        .silver-plate {
            height: 70px;
            background: linear-gradient(180deg, #f5f5f5 0%, #d1d1d1 48%, #888 50%, #b1b1b1 52%, #e0e0e0 100%);
            border-bottom: 3px solid #444;
            display: flex;
            justify-content: space-between;
            align-items: center;
            padding: 0 20px;
            position: relative;
            box-shadow: inset 0 2px 2px white;
        }

        .silver-plate::before {
            content: '';
            position: absolute; top:0; left:0; right:0; bottom:0;
            background-image: repeating-linear-gradient(90deg, transparent, transparent 2px, rgba(0,0,0,0.03) 3px);
        }

        .plate-text {
            color: #222;
            font-size: 12px;
            font-weight: 900;
            letter-spacing: 1px;
            z-index: 1;
        }

        .led {
            width: 10px; height: 10px;
            background-color: #ff0000;
            border-radius: 50%;
            box-shadow: 0 0 10px #ff0000, inset 0 0 3px black;
            display: inline-block;
            margin-right: 5px;
        }

        /* โลโก้ด้านข้าง */
        .branding {
            position: absolute;
            color: rgba(255,255,255,0.15);
            font-family: 'Oswald', sans-serif;
            text-transform: uppercase;
            pointer-events: none;
            white-space: nowrap;
        }
        .sony { left: 10px; bottom: 80px; transform: rotate(-90deg) translateX(50%); font-size: 38px; letter-spacing: 12px; }
        .walkman { right: 10px; bottom: 80px; transform: rotate(-90deg) translateX(-50%); font-size: 28px; letter-spacing: 4px; }

        /* ส่วนฟอร์ม */
        .content {
            padding: 40px 30px;
            text-align: center;
            position: relative;
            z-index: 2;
        }

        h2 { color: white; margin-bottom: 5px; font-weight: 800; text-shadow: 0 2px 4px rgba(0,0,0,0.3); }
        p { color: rgba(255,255,255,0.5); font-size: 13px; margin-bottom: 25px; }

        /* ช่อง Input เหมือนร่องในตัวเครื่อง */
        input[type="text"] {
            width: 100%;
            padding: 15px;
            background-color: #152a55; /* ร่องน้ำเงินเข้ม */
            border: none;
            border-radius: 8px;
            color: white;
            font-family: 'Inter', sans-serif;
            margin-bottom: 20px;
            box-shadow: inset 0 4px 10px rgba(0,0,0,0.5), 0 1px 0 rgba(255,255,255,0.1);
            outline: none;
            box-sizing: border-box;
        }

        /* ปุ่มสีส้ม Walkman */
        button {
            width: 100%;
            padding: 18px;
            background: linear-gradient(180deg, #FF9800, #E65100);
            border: none;
            border-radius: 30px;
            color: white;
            font-weight: 800;
            text-transform: uppercase;
            letter-spacing: 2px;
            cursor: pointer;
            box-shadow: 0 10px 20px rgba(0,0,0,0.3), inset 0 2px 4px rgba(255,255,255,0.4);
            transition: transform 0.1s;
        }

        button:active { transform: scale(0.97); }

        /* หัวสกรู */
        .screw {
            width: 10px; height: 10px;
            background: radial-gradient(circle, #888, #444);
            border-radius: 50%;
            position: absolute;
            box-shadow: 1px 1px 2px rgba(0,0,0,0.5);
        }
        .screw::after { content: '+'; color: rgba(0,0,0,0.3); position: absolute; left: 2px; top: -1px; font-size: 8px; }
    </style>
</head>
<body>
    <div class="walkman-device">
        <div class="silver-plate">
            <div class="plate-text">STEREO</div>
            <div class="plate-text"><div class="led"></div>BATT/OPR</div>
            <div class="plate-text">WM-2 PRO</div>
        </div>

        <div class="branding sony">SONY</div>
        <div class="branding walkman">WALKMAN</div>

        <div class="screw" style="top: 80px; left: 15px;"></div>
        <div class="screw" style="top: 80px; right: 15px;"></div>

        <div class="content">
            <h2>YOUTUBE LINK</h2>
            <p>Paste your URL and press the action button</p>
            <form action="/dl">
                <input type="text" name="url" placeholder="https://youtube.com/..." required>
                <button type="submit">Download Now</button>
            </form>
        </div>
    </div>
</body>
</html>
)=====";
// --- Download Engine (ฟังก์ชันที่คุณเขียนไว้) ---
void downloadFile(String url, String filename)
{
    Serial.println("--- [2] File Download Start ---");
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.begin(client, url);

    Serial.println("Requesting file stream...");
    int httpCode = http.GET();

    if (httpCode == HTTP_CODE_OK)
    {
        int totalSize = http.getSize();
        int downloadedSize = 0;
        Serial.print("File Size: ");
        Serial.print(totalSize / 1024);
        Serial.println(" KB");

        File file = SD.open(filename, FILE_WRITE);
        if (file)
        {
            Serial.print("Saving to: ");
            Serial.println(filename);
            WiFiClient *stream = http.getStreamPtr();
            uint8_t buffer[2048];

            int lastPercent = -1; // เอาไว้เช็กไม่ให้ Log พ่นซ้ำเกินไป

            while (http.connected() && (downloadedSize < totalSize || totalSize == -1))
            {
                if (stream->available())
                {
                    int readBytes = stream->readBytes(buffer, std::min((int)stream->available(), (int)sizeof(buffer)));
                    file.write(buffer, readBytes);
                    downloadedSize += readBytes;

                    dlStatus.percent = (downloadedSize * 100) / totalSize;

                    // พ่น % ทุกๆ 10% เพื่อให้รู้ว่ายังโหลดอยู่
                    if (dlStatus.percent % 10 == 0 && dlStatus.percent != lastPercent)
                    {
                        Serial.print("Progress: ");
                        Serial.print(dlStatus.percent);
                        Serial.println("%");
                        lastPercent = dlStatus.percent;
                    }
                }
                vTaskDelay(1);
            }
            file.close();
            dlStatus.isDownloading = false;
            Serial.println("--- [DONE] Music saved to SD Card! ---");
        }
        else
        {
            Serial.println("ERROR: Could not open file for writing (Check SD Card/Folder)");
        }
    }
    else
    {
        Serial.print("ERROR: Could not get file. Code: ");
        Serial.println(httpCode);
    }
    http.end();
    sdcard_load_songs();
}

// --- Workflow Task (คุยกับ Cloud ก่อนโหลด) ---
void downloadWorkflowTask(void *param)
{
    String ytUrl = *((String *)param);
    delete (String *)param;

    Serial.println("\n--- [1] API Connection Start ---");
    Serial.print("Target URL: ");
    Serial.println(ytUrl);

    HTTPClient http;
    WiFiClient client;
    http.begin(client, cloudServer);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-api-key", apiKey);

    Serial.println("Sending POST request to Cloud...");
    String jsonBody = "{\"url\":\"" + ytUrl + "\"}";
    int httpCode = http.POST(jsonBody);

    if (httpCode == 200)
    {
        Serial.println("Success! API returned 200 OK");
        DynamicJsonDocument doc(1024);
        deserializeJson(doc, http.getString());

        String title = doc["title"];
        String streamUrl = doc["download_url"];

        Serial.print("Music Title: ");
        Serial.println(title);
        // Serial.print("Stream URL: "); Serial.println(streamUrl); // เปิดไว้อันนี้ถ้าอยากเช็ก URL ยาวๆ

        dlStatus.isDownloading = true;
        strncpy(dlStatus.currentFileName, title.c_str(), 63);

        // เริ่มโหลดไฟล์
        downloadFile(streamUrl, "/music/" + title + ".mp3");
    }
    else
    {
        Serial.print("FAILED! HTTP Error Code: ");
        Serial.println(httpCode);
        if (httpCode == -1)
            Serial.println("Check: Server IP / Wi-Fi Connection");
        if (httpCode == 401)
            Serial.println("Check: API Key (WALKMAN_SECRET)");
    }
    http.end();
    vTaskDelete(NULL);
}

void downloadEngineInit()
{
    // Web Server Setup
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(200, "text/html", HTML_INDEX); });

    server.on("/dl", HTTP_GET, [](AsyncWebServerRequest *request)
              {
        if (request->hasParam("url")) {
            String *url = new String(request->getParam("url")->value());
            xTaskCreate(downloadWorkflowTask, "dl_task", 8192, (void*)url, 1, NULL);
            request->send(200, "text/plain", "Download Started!");
        } });

    server.begin();
}