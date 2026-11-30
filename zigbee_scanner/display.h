#ifndef ZIGBEE_SCANNER_DISPLAY_H
#define ZIGBEE_SCANNER_DISPLAY_H

#include <Arduino_GFX_Library.h>
#include <string.h>
#include "link_quality.h"

#define LCD_SCK 1
#define LCD_DIN 2
#define LCD_CS 5
#define LCD_DC 3
#define LCD_RST 4
#define LCD_BL 6

#define SCREEN_W 240
#define SCREEN_H 280
#define PAD 16
#define HEADER_H 56

#define COLOR_BG RGB565(241, 244, 249)
#define COLOR_HEADER_BG RGB565(25, 29, 50)
#define COLOR_DIVIDER RGB565(210, 214, 222)
#define COLOR_LABEL RGB565(120, 130, 145)
#define COLOR_VALUE RGB565(25, 29, 50)

#define COLOR_GOOD RGB565(34, 153, 84)
#define COLOR_WARN RGB565(230, 168, 23)
#define COLOR_BAD RGB565(214, 69, 65)

static Arduino_DataBus *displayBus = new Arduino_HWSPI(LCD_DC, LCD_CS, LCD_SCK, LCD_DIN);
static Arduino_GFX *gfx = new Arduino_ST7789(
    displayBus, LCD_RST, 0, true, SCREEN_W, SCREEN_H, 0, 20, 0, 20
);

uint16_t rssiColor(int8_t rssi) {
    switch (rssiLevel(rssi)) {
        case 4:
        case 3: return COLOR_GOOD;
        case 2: return COLOR_WARN;
        default: return COLOR_BAD;
    }
}

void drawHeader() {
    gfx->fillRect(0, 0, SCREEN_W, HEADER_H, COLOR_HEADER_BG);
    const char *title = "ZigBee Link";
    const int16_t charW = 6 * 3, charH = 8 * 3;
    gfx->setTextSize(3);
    gfx->setTextColor(RGB565_WHITE, COLOR_HEADER_BG);
    gfx->setCursor((SCREEN_W - strlen(title) * charW) / 2, (HEADER_H - charH) / 2);
    gfx->print(title);
}

void drawSectionLabel(int16_t x, int16_t y, const char *label, uint8_t size = 1) {
    gfx->setTextSize(size);
    gfx->setTextColor(COLOR_LABEL, COLOR_BG);
    gfx->setCursor(x, y);
    gfx->print(label);
}

void drawDivider(int16_t y) {
    gfx->drawFastHLine(PAD, y, SCREEN_W - 2 * PAD, COLOR_DIVIDER);
}

void drawSignalBars(int16_t x, int16_t baselineY, int level, uint16_t color) {
    const int barW = 6, gap = 4;
    const int heights[4] = {7, 12, 17, 22};
    for (int i = 0; i < 4; i++) {
        int16_t bx = x + i * (barW + gap);
        int16_t by = baselineY - heights[i];
        gfx->fillRect(bx, by, barW, heights[i], COLOR_BG);
        if (i < level) {
            gfx->fillRect(bx, by, barW, heights[i], color);
        } else {
            gfx->drawRect(bx, by, barW, heights[i], COLOR_DIVIDER);
        }
    }
}

void drawBatteryIcon(int16_t x, int16_t y, uint8_t percent) {
    const int16_t w = 34, h = 16, nubW = 3, nubH = 8;
    gfx->drawRect(x, y, w, h, COLOR_VALUE);
    gfx->fillRect(x + w, y + (h - nubH) / 2, nubW, nubH, COLOR_VALUE);

    uint16_t fillColor = percent > 50 ? COLOR_GOOD : (percent > 20 ? COLOR_WARN : COLOR_BAD);
    int16_t innerW = w - 4;
    int16_t fillW = (int16_t)((innerW * (int32_t)percent) / 100);
    gfx->fillRect(x + 2, y + 2, innerW, h - 4, COLOR_BG);
    if (fillW > 0) {
        gfx->fillRect(x + 2, y + 2, fillW, h - 4, fillColor);
    }
}

static bool displayPoweredOn = true;
static const uint8_t BRIGHTNESS_LEVELS[] = {100, 60, 30};
static const uint8_t BRIGHTNESS_LEVEL_COUNT = sizeof(BRIGHTNESS_LEVELS) / sizeof(BRIGHTNESS_LEVELS[0]);
static uint8_t brightnessLevelIndex = 0;

enum ScreenMode { SCREEN_NONE, SCREEN_MESSAGE, SCREEN_STATUS };
static ScreenMode currentScreen = SCREEN_NONE;

void applyBacklight() {
    uint8_t percent = displayPoweredOn ? BRIGHTNESS_LEVELS[brightnessLevelIndex] : 0;
    analogWrite(LCD_BL, (int)((uint16_t)percent * 255 / 100));
}

void initDisplay() {
    gfx->begin();
    applyBacklight();
    gfx->fillScreen(COLOR_BG);
}

bool isDisplayOn() {
    return displayPoweredOn;
}

void setDisplayPower(bool on) {
    displayPoweredOn = on;
    applyBacklight();
}

uint8_t cycleBrightness() {
    brightnessLevelIndex = (brightnessLevelIndex + 1) % BRIGHTNESS_LEVEL_COUNT;
    displayPoweredOn = true;
    applyBacklight();
    return BRIGHTNESS_LEVELS[brightnessLevelIndex];
}

void displayMessage(const char *message) {
    gfx->fillScreen(COLOR_BG);
    drawHeader();
    currentScreen = SCREEN_MESSAGE;

    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_VALUE, COLOR_BG);

    int16_t y = HEADER_H + 40;
    char line[40];
    const char *lineStart = message;
    for (const char *p = message;; p++) {
        if (*p == '\n' || *p == '\0') {
            size_t diff = p - lineStart;
            size_t len = (diff < sizeof(line) - 1) ? diff : sizeof(line) - 1;
            memcpy(line, lineStart, len);
            line[len] = '\0';
            gfx->setCursor(PAD, y);
            gfx->print(line);
            y += 20;
            if (*p == '\0') break;
            lineStart = p + 1;
        }
    }
}

void drawStatusChrome() {
    gfx->fillScreen(COLOR_BG);
    drawHeader();

    // PARENT title (size 2)
    drawSectionLabel(PAD, HEADER_H + 8, "PARENT", 2);

    // Sub-labels (size 1, IEEE first)
    drawSectionLabel(PAD, HEADER_H + 28, "IEEE MAC");
    drawSectionLabel(PAD, HEADER_H + 60, "SHORT ADDR");
    drawSectionLabel(130, HEADER_H + 60, "DEPTH");

    // Other section labels (size 2)
    drawSectionLabel(PAD, HEADER_H + 100, "SIGNAL", 2);
    drawSectionLabel(PAD, HEADER_H + 160, "LQI Z2M", 2);
    drawSectionLabel(130, HEADER_H + 160, "BATTERY", 2);

    drawDivider(HEADER_H + 92);
    drawDivider(HEADER_H + 152);
}

void displayLinkStatus(
    const ParentLinkInfo &parent, bool haveReportedLqi, uint8_t reportedLqi, float batteryVoltage, uint8_t batteryPercent
) {
    if (currentScreen != SCREEN_STATUS) {
        drawStatusChrome();
        currentScreen = SCREEN_STATUS;
    }

    const int16_t valueW = SCREEN_W - 2 * PAD;

    // Parent section values (IEEE first)
    gfx->fillRect(PAD, HEADER_H + 40, valueW, 16, COLOR_BG);
    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_VALUE);
    gfx->setCursor(PAD, HEADER_H + 40);
    gfx->print(formatIEEEAddressHex(parent.ieeeAddr));

    gfx->fillRect(PAD, HEADER_H + 72, valueW, 16, COLOR_BG);
    gfx->setCursor(PAD, HEADER_H + 72);
    gfx->printf("0x%04X", parent.shortAddr);
    gfx->setCursor(130, HEADER_H + 72);
    gfx->printf("%u", parent.depth);

    uint16_t signalColor = rssiColor(parent.rssi);
    gfx->fillRect(PAD, HEADER_H + 120, valueW, 30, COLOR_BG);
    gfx->setTextSize(2);
    gfx->setTextColor(signalColor);
    gfx->setCursor(PAD, HEADER_H + 120);
    gfx->printf("%d dBm", parent.rssi);

    gfx->setTextSize(1);
    gfx->setTextColor(signalColor);
    gfx->setCursor(PAD, HEADER_H + 138);
    gfx->print(rssiQualityLabel(parent.rssi));
    drawSignalBars(150, HEADER_H + 138, rssiLevel(parent.rssi), signalColor);

    gfx->fillRect(PAD, HEADER_H + 180, 100, 16, COLOR_BG);
    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_VALUE);
    gfx->setCursor(PAD, HEADER_H + 180);
    if (haveReportedLqi) {
        gfx->printf("%u", reportedLqi);
    } else {
        gfx->setTextColor(COLOR_LABEL);
        gfx->print("--");
    }

    gfx->fillRect(130, HEADER_H + 180, valueW - 130 + PAD, 30, COLOR_BG);
    drawBatteryIcon(130, HEADER_H + 180, batteryPercent);
    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_VALUE);
    gfx->setCursor(130 + 48, HEADER_H + 180);
    gfx->printf("%u%%", batteryPercent);

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_LABEL);
    gfx->setCursor(130, HEADER_H + 200);
    gfx->printf("%.2fV", batteryVoltage);
}

#endif  // ZIGBEE_SCANNER_DISPLAY_H
