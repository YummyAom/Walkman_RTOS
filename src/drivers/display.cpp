/**
 * display.cpp
 *
 * TFT ST7735 ใช้ HSPI แยกจาก SD (VSPI)
 *   HSPI: SCK=14, MISO=12, MOSI=13
 *   TFT:  CS=15,  DC=32,   RST=4
 *
 * ไม่เรียก audio object โดยตรง — ส่ง AudioCmd ผ่าน audioCmdQueue เท่านั้น
 */

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <WiFi.h>
#include "display.h"
#include "qrcode.h"
#include "../player/UIState.h"

// ─── TFT pins (ฃฃฃฃฃฃบวว) ──────────────────────────────────────────────────────
#define TFT_CS 15
#define TFT_DC 32 // A0
#define TFT_RST 4
#define TFT_SCLK 33 // HSPI SCK
#define TFT_MOSI 21 // HSPI SDA

// HSPI instance แยกจาก VSPI ที่ SD ใช้
static SPIClass hspi(HSPI);
static bool qrDrawn = false;
Adafruit_ST7735 tft = Adafruit_ST7735(&hspi, TFT_CS, TFT_DC, TFT_RST);

// ─── Colors ───────────────────────────────────────────────────────────────
#define WM_BLUE 0x2230
#define WM_SILVER_HI 0xE71C
#define WM_SILVER_LO 0x8410
#define WM_ORANGE 0xFC00
#define LED_RED 0xF800
#define TEXT_SILK 0xFFFF
#define WHITE 0xFFFF
#define BLACK 0x0000

static int reelAngle = 0;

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
    int x1 = (int)(cosf(rad) * 7);
    int y1 = (int)(sinf(rad) * 7);
    tft.drawLine(x - x1, y - y1, x + x1, y + y1, WM_SILVER_HI);
    tft.drawLine(x + y1, y - x1, x - y1, y + x1, WM_SILVER_HI);
}

static void drawPlayIcon(int x, int y)
{
    tft.fillTriangle(x, y, x, y + 10, x + 8, y + 5, WM_ORANGE);
}

static void drawPauseIcon(int x, int y)
{
    tft.fillRect(x, y, 3, 10, WM_ORANGE);
    tft.fillRect(x + 6, y, 3, 10, WM_ORANGE);
}

// ─── Static hardware (วาดครั้งเดียวตอน init) ─────────────────────────────
static void drawStaticHardware()
{
    tft.fillScreen(WM_BLUE);

    for (int i = 0; i < 25; i++)
    {
        uint16_t color = (i < 12) ? WM_SILVER_HI : WM_SILVER_LO;
        tft.drawFastHLine(0, i, 160, color);
    }

    tft.setTextColor(BLACK);
    tft.setCursor(12, 8);
    tft.print("STEREO");

    drawScrew(6, 12);
    drawScrew(154, 12);

    // SONY vertical
    tft.setTextColor(TEXT_SILK);
    tft.setTextSize(2);
    const char *sony = "SONY";
    for (int i = 0; i < 4; i++)
    {
        tft.setCursor(10, 50 + i * 15);
        tft.print(sony[i]);
    }

    // WALKMAN vertical
    tft.setTextSize(1);
    const char *wm = "WALKMAN";
    for (int i = 0; i < 7; i++)
    {
        tft.setCursor(144, 30 + i * 15);
        tft.print(wm[i]);
    }

    // Display window
    tft.drawRect(28, 32, 104, 64, 0x1084);
    tft.fillRect(30, 34, 100, 60, BLACK);

    // Orange side accent
    tft.fillRect(0, 80, 4, 30, WM_ORANGE);
}

// ─── QR Code screen ───────────────────────────────────────────────────────
static void drawQRCodeScreen(const char *text)
{
    tft.fillScreen(BLACK);
    QRCode qrcode;
    const uint8_t version = 3;
    uint8_t qrcodeData[qrcode_getBufferSize(version)];
    qrcode_initText(&qrcode, qrcodeData, version, 0, text);

    int scale = 3;
    int qrSize = qrcode.size * scale;
    int offsetX = (160 - qrSize) / 2;
    int offsetY = (128 - qrSize) / 2;

    for (int y = 0; y < qrcode.size; y++)
    {
        for (int x = 0; x < qrcode.size; x++)
        {
            if (qrcode_getModule(&qrcode, x, y))
            {
                tft.fillRect(offsetX + x * scale, offsetY + y * scale, scale, scale, WHITE);
            }
        }
    }

    tft.setTextColor(WHITE);
    tft.setTextSize(1);
    tft.setCursor(10, 5);
    tft.print("SCAN TO CONNECT");
}

// ─── Dynamic update (เรียกทุก 100ms) ─────────────────────────────────────
static void updateDynamic(const UIState &state)
{
    // Volume
    tft.fillRect(100, 8, 30, 10, WM_BLUE);
    tft.setTextColor(TEXT_SILK);
    tft.setTextSize(1);
    tft.setCursor(100, 8);
    tft.print(state.volume);

    // LED blink
    uint16_t ledColor = ((millis() / 500) % 2 == 0) ? LED_RED : 0x4000;
    tft.fillCircle(65, 12, 2, ledColor);

    // Reels (เฉพาะตอนเล่น)
    drawTapeReel(55, 80, reelAngle);
    drawTapeReel(105, 80, reelAngle);

    // Song name
    tft.fillRect(35, 40, 90, 25, WHITE);
    tft.setTextColor(BLACK);
    tft.setTextSize(1);

    char songBuf[16];
    strncpy(songBuf, state.song, 15);
    songBuf[15] = '\0';
    tft.setCursor(40, 48);
    tft.print(songBuf);

    // Play/Pause icon
    tft.fillRect(60, 105, 50, 12, WM_BLUE);
    if (state.playing)
        drawPauseIcon(70, 106);
    else
        drawPlayIcon(70, 106);

    // Progress bar
    tft.fillRect(32, 118, 96, 3, 0x110A);
    int w = (state.progress * 96) / 100;
    if (w > 0)
        tft.fillRect(32, 118, w, 3, WM_ORANGE);

    // Time
    tft.fillRect(32, 122, 96, 6, WM_BLUE);
    tft.setTextColor(TEXT_SILK);
    char timeBuf[12];
    snprintf(timeBuf, sizeof(timeBuf), "%d:%02d / %d:%02d",
             state.currentTime / 60, state.currentTime % 60,
             state.duration / 60, state.duration % 60);
    tft.setCursor(32, 122);
    tft.print(timeBuf);
}

// ─── Public API ───────────────────────────────────────────────────────────
void display_init()
{
    // HSPI init แยกจาก VSPI ที่ SD ใช้
    hspi.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1);
    drawStaticHardware();
    Serial.println("[DISPLAY] TFT ready on HSPI");
}

void display_update(UIState &state)
{
    // ── Process button events ─────────────────────────────────────────────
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
            tft.fillScreen(BLACK);
            if (!state.showQR)
                drawStaticHardware();
            break;
        default:
            break;
        }
    }

    // ── Process pot (volume) ──────────────────────────────────────────────
    int vol;
    while (xQueueReceive(pottenQueue, &vol, 0))
    {
        state.volume = vol;
        // ส่ง volume ไป audio ผ่าน queue ไม่ได้ตรงๆ
        // ใช้ global audioVolume แทน (audio_task อ่านเอง)
        extern volatile int audioVolume;
        audioVolume = vol / 10; // 0-100 → 0-10
    }

    // ── Update reel angle ─────────────────────────────────────────────────
    if (state.playing)
    {
        reelAngle += 6;
        if (reelAngle >= 360)
            reelAngle = 0;
    }

    // ── Draw ──────────────────────────────────────────────────────────────
    if (state.showQR)
    {
        if (!qrDrawn)
        {
            String url = "http://" + WiFi.localIP().toString();
            drawQRCodeScreen(url.c_str());
            qrDrawn = true;
        }
        return;
    }

    // reset เมื่อออกจากโหมด QR
    qrDrawn = false;

    updateDynamic(state);
}
