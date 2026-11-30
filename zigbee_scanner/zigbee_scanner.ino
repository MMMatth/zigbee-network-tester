#include "Zigbee.h"
#include "link_quality.h"
#include "OneButton.h"
#include "battery.h"
#include "display.h"

#if !defined(ZIGBEE_MODE_ED) && !defined(ZIGBEE_MODE_ZCZR)
#error "Please select Zigbee ED (End Device) or ZCZR (Coordinator/Router) mode in Tools->Zigbee mode"
#endif

#define LINK_QUALITY_ENDPOINT 10
#define ZB_REPORT_INTERVAL_MS 10000
#define SCREEN_REFRESH_INTERVAL_MS 5000

#define PWR_BUTTON_PIN 18
#define REJOIN_HOLD_MS 3000
#define FACTORY_RESET_HOLD_MS 10000

ZigbeeAnalog zbLinkQuality = ZigbeeAnalog(LINK_QUALITY_ENDPOINT);

bool haveReportedLqi = false;
uint8_t lastReportedLqi = 0;

OneButton bootButton(BOOT_PIN, true, true);
OneButton pwrButton(PWR_BUTTON_PIN, true, true);

bool getCurrentStatus(ParentLinkInfo &parent, float &batteryVoltage, uint8_t &batteryPercent) {
    if (!getParentLinkInfo(parent)) {
        return false;
    }
    batteryVoltage = readBatteryVoltage();
    batteryPercent = batteryVoltageToPercent(batteryVoltage);
    return true;
}

void printLinkStatus() {
    ParentLinkInfo parent;
    float batteryVoltage;
    uint8_t batteryPercent;
    if (!getCurrentStatus(parent, batteryVoltage, batteryPercent)) {
        Serial.println("No parent found in neighbor table yet...");
        displayMessage("No parent found yet...");
        return;
    }

    Serial.printf(
        "Parent 0x%04X [%s] (depth %u) | RSSI %4d dBm %s %-9s", parent.shortAddr,
        formatIEEEAddressHex(parent.ieeeAddr), parent.depth, parent.rssi,
        rssiBar(parent.rssi).c_str(), rssiQualityLabel(parent.rssi)
    );
    if (haveReportedLqi) {
        Serial.printf(" | LQI(Z2M-style) %3u/255", lastReportedLqi);
    }
    Serial.printf(" | Battery %3u%% (%.2fV)\n", batteryPercent, batteryVoltage);

    displayLinkStatus(parent, haveReportedLqi, lastReportedLqi, batteryVoltage, batteryPercent);
}

void refreshDisplayOnly() {
    ParentLinkInfo parent;
    float batteryVoltage;
    uint8_t batteryPercent;
    if (getCurrentStatus(parent, batteryVoltage, batteryPercent)) {
        displayLinkStatus(parent, haveReportedLqi, lastReportedLqi, batteryVoltage, batteryPercent);
    }
}

void requestReportedLqiNow() {
    ParentLinkInfo parent;
    if (!getParentLinkInfo(parent)) {
        Serial.println("No parent to query yet...");
        displayMessage("No parent to query yet...");
        return;
    }

    Serial.println("Asking parent for the Z2M-style LQI...");
    displayMessage("Asking parent for LQI...");
    uint8_t reportedLqi;
    if (getParentReportedLqi(parent.shortAddr, reportedLqi)) {
        haveReportedLqi = true;
        lastReportedLqi = reportedLqi;
        Serial.printf("Parent reports LQI %u/255 for us\n", reportedLqi);
    } else {
        Serial.println("Parent did not answer the LQI request (Mgmt_Lqi_req timed out)");
        displayMessage("LQI request timed out");
        return;
    }
    printLinkStatus();
}

void onBootClick() {
    if (!isDisplayOn()) {
        setDisplayPower(true);
    }
    requestReportedLqiNow();
}

bool bootResetFired = false;

void onBootLongPressStart() {
    if (!isDisplayOn()) {
        setDisplayPower(true);
    }
    bootResetFired = false;
}

void onBootDuringLongPress() {
    if (!bootResetFired && bootButton.getPressedMs() >= FACTORY_RESET_HOLD_MS) {
        bootResetFired = true;
        Serial.println("\nFactory reset requested, rebooting in 1s...");
        displayMessage("Factory reset...\nrebooting");
        delay(1000);
        Zigbee.factoryReset();
    }
}

void onBootLongPressStop() {
    // forceParentRejoin() triggers a leave+rejoin, which the Zigbee library turns into an
    // immediate ESP.restart(). Only fire it on release so it can't cut short a hold that's
    // headed for the factory-reset threshold in onBootDuringLongPress.
    if (bootResetFired) {
        return;
    }
    Serial.println("Forcing parent update (leave + rejoin)...");
    displayMessage("Updating parent...\nRejoining...");
    delay(1000);
    forceParentRejoin();
}

void onPwrClick() {
    if (isDisplayOn()) {
        setDisplayPower(false);
    } else {
        setDisplayPower(true);
        refreshDisplayOnly();
    }
}

void onPwrLongPressStart() {
    uint8_t percent = cycleBrightness();
    char message[24];
    snprintf(message, sizeof(message), "Brightness %u%%", percent);
    displayMessage(message);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\nZigbee Link Quality Monitor starting...");

#if defined(ZIGBEE_MODE_ZCZR)
    Serial.println("Compiled role: ROUTER (ZCZR)");
#else
    Serial.println("Compiled role: END DEVICE (ED)");
#endif

    bootButton.setPressMs(REJOIN_HOLD_MS);
    bootButton.attachClick(onBootClick);
    bootButton.attachLongPressStart(onBootLongPressStart);
    bootButton.attachDuringLongPress(onBootDuringLongPress);
    bootButton.attachLongPressStop(onBootLongPressStop);
    pwrButton.attachClick(onPwrClick);
    pwrButton.attachLongPressStart(onPwrLongPressStart);

    initBattery();
    initDisplay();
    displayMessage("Starting...");

    zbLinkQuality.setManufacturerAndModel("DIY", "ZigbeeLinkProbe");
    zbLinkQuality.addAnalogInput();
    zbLinkQuality.setAnalogInputDescription("Parent RSSI (dBm)");
    zbLinkQuality.setAnalogInputMinMax(-100, 0);
    zbLinkQuality.setPowerSource(ZB_POWER_SOURCE_BATTERY);

    Zigbee.addEndpoint(&zbLinkQuality);

#if defined(ZIGBEE_MODE_ZCZR)
    zigbee_role_t role = ZIGBEE_ROUTER;
#else
    zigbee_role_t role = ZIGBEE_END_DEVICE;
#endif

    if (!Zigbee.begin(role)) {
        Serial.println("Zigbee failed to start! Rebooting...");
        displayMessage("Zigbee failed!\nRebooting...");
        ESP.restart();
    }

    Serial.println("Joining network...");
    displayMessage("Joining network...");
    while (!Zigbee.connected()) {
        bootButton.tick();
        Serial.print(".");
        delay(200);
    }
    Serial.println("\nJoined the network.");
    printLinkStatus();

    setCpuFrequencyMhz(80);
}

void loop() {
    static unsigned long lastZbReport = 0;
    static unsigned long lastScreenRefresh = 0;
    unsigned long now = millis();

    bootButton.tick();
    pwrButton.tick();

    if (!Zigbee.connected()) {
        Serial.println("\nLost connection to the network, trying to rejoin...");
        delay(1000);
        return;
    }

    if (now - lastZbReport >= ZB_REPORT_INTERVAL_MS) {
        lastZbReport = now;
        ParentLinkInfo parent;
        if (getParentLinkInfo(parent)) {
            zbLinkQuality.setAnalogInput((float)parent.rssi);
            zbLinkQuality.reportAnalogInput();
        }

        float batteryVoltage = readBatteryVoltage();
        zbLinkQuality.setBatteryPercentage(batteryVoltageToPercent(batteryVoltage));
        zbLinkQuality.setBatteryVoltage((uint8_t)(batteryVoltage * 10));
        zbLinkQuality.reportBatteryPercentage();
    }

    if (isDisplayOn() && now - lastScreenRefresh >= SCREEN_REFRESH_INTERVAL_MS) {
        lastScreenRefresh = now;
        refreshDisplayOnly();
    }

    delay(10);
}
