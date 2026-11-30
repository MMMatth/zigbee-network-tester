#ifndef ZIGBEE_SCANNER_BATTERY_H
#define ZIGBEE_SCANNER_BATTERY_H

#include <Arduino.h>

#define BAT_ADC_PIN 0
#define BAT_EN_PIN 15

void initBattery() {
    pinMode(BAT_EN_PIN, OUTPUT);
    digitalWrite(BAT_EN_PIN, HIGH);
    analogReadResolution(12);
}

float readBatteryVoltage() {
    return analogReadMilliVolts(BAT_ADC_PIN) * 3 / 1000.0f;
}

uint8_t batteryVoltageToPercent(float voltage) {
    struct Point {
        float volts;
        uint8_t percent;
    };
    static const Point curve[] = {
        {4.20f, 100}, {4.06f, 90}, {3.98f, 80}, {3.92f, 70}, {3.87f, 60}, {3.82f, 50},
        {3.79f, 40},  {3.77f, 30}, {3.74f, 20}, {3.68f, 10}, {3.45f, 5},  {3.00f, 0},
    };
    const int pointCount = sizeof(curve) / sizeof(curve[0]);

    if (voltage >= curve[0].volts) return 100;
    if (voltage <= curve[pointCount - 1].volts) return 0;

    for (int i = 0; i < pointCount - 1; i++) {
        if (voltage <= curve[i].volts && voltage >= curve[i + 1].volts) {
            float span = curve[i].volts - curve[i + 1].volts;
            float fraction = (voltage - curve[i + 1].volts) / span;
            return curve[i + 1].percent + (uint8_t)(fraction * (curve[i].percent - curve[i + 1].percent));
        }
    }
    return 0;
}

#endif  // ZIGBEE_SCANNER_BATTERY_H
