#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <WiFi.h>
#include "display.h"
#include "qrcode.h"
#include "../player/UIState.h"
#include "../player/global_state.h" // dlStatus
#include "../drivers/sdcard.h"      // sdcard_load_songs, getCurrentSong

#define TFT_CS 15
#define TFT_DC 32
#define TFT_RST 4
#define TFT_SCLK 33
#define TFT_MOSI 21

static SPIClass hspi(HSPI);
Adafruit_ST7735 tft = Adafruit_ST7735(&hspi, TFT_CS, TFT_DC, TFT_RST);

#define WM_BLUE 0x2230
#define WM_SILVER_HI 0xE71C
#define WM_SILVER_LO 0x8410
#define WM_ORANGE 0xFC00
#define LED_RED 0xF800
#define TEXT_SILK 0xFFFF
#define WHITE 0xFFFF
#define BLACK 0x0000

static int reelAngle = 0;
static bool wifiStarted = false; // เรียก wifi_start() แล้วหรือยัง
static bool qrDrawn = false;     // วาด QR frame นี้แล้วหรือยัง
static const String Frontend = "http://" + domain + ":3001";

// wifi_start() และ dl_task_handle อยู่ใน main.cpp
extern void wifi_start();
extern TaskHandle_t dl_task_handle;

// ─── Helpers ──────────────────────────────────────────────────────────────
static void sendAudioCmd(AudioCmd cmd)
{
    if (audioCmdQueue)
        xQueueSend(audioCmdQueue, &cmd, 0);
}

static void drawScrew(int x, int y)
{
    tft.fillCircle(x, y, 2, 0x52AA);
    tft.drawLine(x - 1, y - 1, x + 1, y + 1, BLACK);
}

static void drawTapeReel(int x, int y, int a)
{
    tft.fillCircle(x, y, 9, BLACK);
    tft.drawCircle(x, y, 9, 0x2104);
    float rad = a * 3.14f / 180.0f;
    int x1 = (int)(cosf(rad) * 7), y1 = (int)(sinf(rad) * 7);
    tft.drawLine(x - x1, y - y1, x + x1, y + y1, WM_SILVER_HI);
    tft.drawLine(x + y1, y - x1, x - y1, y + x1, WM_SILVER_HI);
}

static void drawPlayIcon(int x, int y) { tft.fillTriangle(x, y, x, y + 10, x + 8, y + 5, WM_ORANGE); }
static void drawPauseIcon(int x, int y)
{
    tft.fillRect(x, y, 3, 10, WM_ORANGE);
    tft.fillRect(x + 6, y, 3, 10, WM_ORANGE);
}

// ─── Static layout (วาดครั้งเดียว) ───────────────────────────────────────
static void drawStaticHardware()
{
    tft.fillScreen(WM_BLUE);
    for (int i = 0; i < 25; i++)
        tft.drawFastHLine(0, i, 160, i < 12 ? WM_SILVER_HI : WM_SILVER_LO);

    tft.setTextColor(BLACK);
    tft.setCursor(12, 8);
    tft.print("STEREO");
    drawScrew(6, 12);
    drawScrew(154, 12);

    tft.setTextColor(TEXT_SILK);
    tft.setTextSize(2);
    const char *sony = "SONY";
    for (int i = 0; i < 4; i++)
    {
        tft.setCursor(10, 50 + i * 15);
        tft.print(sony[i]);
    }

    tft.setTextSize(1);
    const char *wm = "WALKMAN";
    for (int i = 0; i < 7; i++)
    {
        tft.setCursor(144, 30 + i * 15);
        tft.print(wm[i]);
    }

    tft.drawRect(28, 32, 104, 64, 0x1084);
    tft.fillRect(30, 34, 100, 60, BLACK);
    tft.fillRect(0, 80, 4, 30, WM_ORANGE);
}

// ─── QR screen ────────────────────────────────────────────────────────────
static void drawConnectingScreen()
{
    tft.fillScreen(BLACK);
    tft.setTextColor(WM_ORANGE);
    tft.setTextSize(1);
    tft.setCursor(18, 56);
    tft.print("Connecting WiFi...");
}

static void drawQRScreen(const char *url)
{
    tft.fillScreen(BLACK);
    QRCode qr;
    uint8_t buf[qrcode_getBufferSize(3)];
    qrcode_initText(&qr, buf, 3, 0, url);

    int scale = 3, sz = qr.size * scale;
    int ox = (160 - sz) / 2, oy = (128 - sz) / 2;
    for (int y = 0; y < qr.size; y++)
        for (int x = 0; x < qr.size; x++)
            if (qrcode_getModule(&qr, x, y))
                tft.fillRect(ox + x * scale, oy + y * scale, scale, scale, WHITE);

    tft.setTextColor(WHITE);
    tft.setTextSize(1);
    tft.setCursor(10, 5);
    tft.print("SCAN TO CONNECT");
}

// ─── Download progress screen (แสดงแทน QR ขณะกำลังโหลด) ─────────────────
static void drawDownloadScreen()
{
    tft.fillScreen(BLACK);

    // ชื่อไฟล์ (ตัดให้พอดีจอ)
    tft.setTextColor(WM_ORANGE);
    tft.setTextSize(1);
    char nameBuf[22];
    strncpy(nameBuf, dlStatus.currentFileName, 21);
    nameBuf[21] = '\0';
    tft.setCursor(4, 30);
    tft.print(nameBuf);

    // เปอร์เซ็นต์ตัวใหญ่
    tft.setTextColor(WHITE);
    tft.setTextSize(2);
    char pctBuf[8];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", (int)dlStatus.percent);
    int pw = strlen(pctBuf) * 12; // textSize=2 → ~12px/char
    tft.setCursor((160 - pw) / 2, 55);
    tft.print(pctBuf);

    // Progress bar
    tft.drawRect(10, 85, 140, 10, WHITE);
    int barW = (dlStatus.percent * 136) / 100;
    if (barW > 0)
        tft.fillRect(12, 87, barW, 6, WM_ORANGE);

    // Label
    tft.setTextSize(1);
    tft.setTextColor(TEXT_SILK);
    tft.setCursor(35, 102);
    tft.print("Downloading...");
}

// ─── Player dynamic update ────────────────────────────────────────────────
static void updateDynamic(const UIState &state)
{
    tft.fillRect(100, 8, 30, 10, WM_BLUE);
    tft.setTextColor(TEXT_SILK);
    tft.setTextSize(1);
    tft.setCursor(100, 8);
    tft.print(state.volume);

    uint16_t led = ((millis() / 500) % 2 == 0) ? LED_RED : 0x4000;
    tft.fillCircle(65, 12, 2, led);

    drawTapeReel(55, 80, reelAngle);
    drawTapeReel(105, 80, reelAngle);

    tft.fillRect(35, 40, 90, 25, WHITE);
    tft.setTextColor(BLACK);
    tft.setTextSize(1);
    char songBuf[16];
    strncpy(songBuf, state.song, 15);
    songBuf[15] = '\0';
    tft.setCursor(40, 48);
    tft.print(songBuf);

    tft.fillRect(60, 105, 50, 12, WM_BLUE);
    if (state.playing)
        drawPauseIcon(70, 106);
    else
        drawPlayIcon(70, 106);

    tft.fillRect(32, 118, 96, 3, 0x110A);
    int w = (state.progress * 96) / 100;
    if (w > 0)
        tft.fillRect(32, 118, w, 3, WM_ORANGE);

    tft.fillRect(32, 122, 96, 6, WM_BLUE);
    tft.setTextColor(TEXT_SILK);
    char t[12];
    snprintf(t, sizeof(t), "%d:%02d / %d:%02d",
             state.currentTime / 60, state.currentTime % 60,
             state.duration / 60, state.duration % 60);
    tft.setCursor(32, 122);
    tft.print(t);
}

// ─── Public API ───────────────────────────────────────────────────────────
void display_init()
{
    hspi.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1);
    drawStaticHardware();
    Serial.println("[DISPLAY] TFT ready");
}

void display_update(UIState &state)
{
    // ── Button events ─────────────────────────────────────────────────────
    ButtonEvent evBt;
    while (xQueueReceive(buttonQueue, &evBt, 0))
    {
        switch (evBt)
        {
        case BTN_PLAY_PAUSE:
            sendAudioCmd(CMD_PLAYPAUSE);
            break;
        case BTN_NEXT_SONG:
            sendAudioCmd(CMD_NEXT);
            break;
        case BTN_PREV_SONG:
            sendAudioCmd(CMD_PREV);
            break;

        case BTN_QR_TOGGLE:
            state.showQR = !state.showQR;
            qrDrawn = false; // บังคับ redraw

            if (state.showQR)
            {
                // เปิด QR: เริ่ม WiFi ครั้งแรก
                if (!wifiStarted)
                {
                    wifi_start();
                    wifiStarted = true;
                }
                tft.fillScreen(BLACK);
            }
            else
            {
                // ปิด QR: reload เพลงจาก SD (รับเพลงใหม่ที่ download มา)
                if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(2000)) == pdTRUE)
                {
                    sdcard_load_songs();
                    xSemaphoreGive(sdMutex);
                }
                drawStaticHardware();
            }
            break;

        default:
            break;
        }
    }

    // ── Volume ────────────────────────────────────────────────────────────
    int vol;
    while (xQueueReceive(pottenQueue, &vol, 0))
    {
        state.volume = vol;
        extern volatile int audioVolume;
        audioVolume = vol / 10;
    }

    // ── Reel angle ────────────────────────────────────────────────────────
    if (state.playing)
    {
        reelAngle += 6;
        if (reelAngle >= 360)
            reelAngle = 0;
    }

    // ── Draw ──────────────────────────────────────────────────────────────
    if (state.showQR)
    {
        if (dlStatus.isDownloading)
        {
            // กำลัง download — วาด progress ทุก frame (% เปลี่ยนตลอด)
            drawDownloadScreen();
        }
        else if (WiFi.status() == WL_CONNECTED)
        {
            // WiFi พร้อม แต่ไม่ได้ download — วาด QR ครั้งเดียว
            if (!qrDrawn)
            {
                String url = domain + ":3000";
                drawQRScreen(url.c_str());
                qrDrawn = true;
            }
        }
        else
        {
            // WiFi ยังไม่ได้ IP
            if (!qrDrawn)
            {
                drawConnectingScreen();
                qrDrawn = true;
            }
            // เคลียร์ qrDrawn เมื่อ WiFi status เปลี่ยน เพื่อ redraw
            static wl_status_t lastWifi = WL_IDLE_STATUS;
            wl_status_t cur = WiFi.status();
            if (cur != lastWifi)
            {
                qrDrawn = false;
                lastWifi = cur;
            }
        }
        return;
    }

    qrDrawn = false;
    updateDynamic(state);
    // Serial.println("[DISPLAY] running");
}