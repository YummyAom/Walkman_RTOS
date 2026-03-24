#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <WiFi.h>
#include "display.h"
#include "./tasks/audiotask.h"
#include "qrcode.h"
extern QueueHandle_t buttonQueue;
extern QueueHandle_t pottenQueue;
#define TFT_CS 15
#define TFT_DC 32
#define TFT_RST 4
#define BTN_PLAY 14

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

// Colors
#define WM_BLUE 0x2230
#define WM_SILVER_HI 0xE71C
#define WM_SILVER_LO 0x8410
#define WM_ORANGE 0xFC00
#define WM_GLASS 0x0000
#define LED_RED 0xF800
#define TEXT_SILK 0xFFFF
#define WHITE 0xFFFF
#define BLACK 0x0000

int reelAngle = 0;

// ---------- STATIC ----------
void drawScrew(int x, int y)
{
    tft.fillCircle(x, y, 2, 0x52AA);
    tft.drawLine(x - 1, y - 1, x + 1, y + 1, BLACK);
}
void drawQRCodeScreen(const char *text)
{
    tft.fillScreen(BLACK);

    QRCode qrcode;

    const uint8_t version = 3; // 29x29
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
                tft.fillRect(
                    offsetX + x * scale,
                    offsetY + y * scale,
                    scale,
                    scale,
                    WHITE);
            }
        }
    }

    // label
    tft.setTextColor(WHITE);
    tft.setTextSize(1);
    tft.setCursor(10, 5);
    tft.print("SCAN TO CONNECT");
}
void drawTapeReel(int x, int y, int a)
{
    tft.fillCircle(x, y, 9, BLACK);
    tft.drawCircle(x, y, 9, 0x2104);

    float rad = a * 3.14 / 180;
    int x1 = cos(rad) * 7;
    int y1 = sin(rad) * 7;

    tft.drawLine(x - x1, y - y1, x + x1, y + y1, WM_SILVER_HI);
    tft.drawLine(x + y1, y - x1, x - y1, y + x1, WM_SILVER_HI);
}

void drawPlayIcon(int x, int y)
{
    // ▶
    tft.fillTriangle(
        x, y,
        x, y + 10,
        x + 8, y + 5,
        WM_ORANGE);
}

void drawPauseIcon(int x, int y)
{
    // ⏸
    tft.fillRect(x, y, 3, 10, WM_ORANGE);
    tft.fillRect(x + 6, y, 3, 10, WM_ORANGE);
}

void drawStaticHardware()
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
    // tft.setCursor(100, 8);
    // tft.print("WM-2 PRO");

    drawScrew(6, 12);
    drawScrew(154, 12);

    tft.setTextColor(TEXT_SILK);
    tft.setTextSize(2);

    tft.setCursor(10, 50);
    tft.print("S");
    tft.setCursor(10, 65);
    tft.print("O");
    tft.setCursor(10, 80);
    tft.print("N");
    tft.setCursor(10, 95);
    tft.print("Y");

    tft.setTextSize(1);
    tft.setCursor(144, 30);
    tft.print("W");
    tft.setCursor(144, 45);
    tft.print("A");
    tft.setCursor(144, 60);
    tft.print("L");
    tft.setCursor(144, 75);
    tft.print("K");
    tft.setCursor(144, 90);
    tft.print("M");
    tft.setCursor(144, 105);
    tft.print("A");
    tft.setCursor(144, 120);
    tft.print("N");

    tft.drawRect(28, 32, 104, 64, 0x1084);
    tft.fillRect(30, 34, 100, 60, WM_GLASS);

    tft.fillRect(0, 80, 4, 30, WM_ORANGE);
}

// ---------- DYNAMIC ----------
void updateDynamic(const UIState &state)
{

    tft.fillRect(100, 8, 30, 10, WM_BLUE);
    tft.setCursor(100, 8);
    tft.print(state.volume);
    // LED blink
    if ((millis() / 500) % 2 == 0)
        tft.fillCircle(65, 12, 1, LED_RED);
    else
        tft.fillCircle(65, 12, 1, 0x4000);

    // reels
    drawTapeReel(55, 80, reelAngle);
    drawTapeReel(105, 80, reelAngle);

    // song label
    tft.fillRect(35, 40, 90, 25, WHITE);
    tft.setTextColor(BLACK);
    tft.setTextSize(1);

    // กันข้อความล้น
    char songBuf[16];
    strncpy(songBuf, state.song, 15);
    songBuf[15] = '\0';

    char artistBuf[16];
    strncpy(artistBuf, state.artist, 15);
    artistBuf[15] = '\0';

    tft.setCursor(40, 45);
    tft.print(songBuf);

    tft.setCursor(40, 54);
    tft.print(artistBuf);

    // status
    tft.fillRect(60, 105, 50, 12, WM_BLUE); // clear display

    if (state.playing)
    {
        drawPauseIcon(70, 106); // ⏸
    }
    else
    {
        drawPlayIcon(70, 106); // ▶
    }

    // progress
    tft.fillRect(32, 118, 96, 2, 0x110A);
    int w = (state.progress * 96) / 100;
    tft.fillRect(32, 118, w, 2, WM_ORANGE);
}

// ---------- PUBLIC ----------
void display_init()
{

    SPI.begin(18, -1, 23);

    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1);

    drawStaticHardware();
}

void display_update(UIState &state)
{
    ButtonEvent evBt;
    int PotVolume;

    if (xQueueReceive(buttonQueue, &evBt, 0))
    {
        switch (evBt)
        {
        case BTN_PLAY_PAUSE:
            state.playing = !state.playing;
            break;

        case BTN_NEXT_SONG:
            nextSong();
            break;

        case BTN_PREV_SONG:
            prevSong();
            break;
        case BTN_QR_TOGGLE:
            state.showQR = !state.showQR;
            tft.fillScreen(BLACK);

            if (!state.showQR)
            {
                drawStaticHardware(); // 🔥 กลับ UI ปกติ
            }
            break;
        }
    }

    while (xQueueReceive(pottenQueue, &PotVolume, 0))
    {
        state.volume = PotVolume;
    }

    if (state.playing)
    {
        reelAngle += 6;
        if (reelAngle >= 360)
            reelAngle = 0;
    }

    if (state.showQR)
    {
        static bool drawn = false;

        if (!drawn)
        {
            String url = "http://" + WiFi.localIP().toString();
            drawQRCodeScreen(url.c_str());
            drawn = true;
        }

        return;
    }
    else
    {
        static bool drawn = false;
        drawn = false; // reset
    }
    updateDynamic(state);
}