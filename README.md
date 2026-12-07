# ZigBee Link Quality Monitor

A handheld Zigbee signal-quality tester (RSSI and LQI) built on the
[Waveshare ESP32-C6-LCD-1.69](https://www.waveshare.com/esp32-c6-lcd-1.69.htm) board.
It joins your Zigbee network as a router and shows, in real time, how well it hears its parent:
walk around with it to find dead spots or the best place for a new device.

## Features

- Joins the network as a Zigbee **router** (or end device, depending on the build mode).
- Local **RSSI** (dBm) and signal bars for the parent, refreshed every 5 s.
- On-demand **parent-reported LQI** (the value Zigbee2MQTT shows), via `Mgmt_Lqi_req`.
- Parent IEEE address, short address and depth (hops to the coordinator).
- Color LCD with battery gauge; the RSSI is also reported to your coordinator as an analog input.

## Screen layout

```
┌──────────────────────────┐
│        ZigBee Link       │
├──────────────────────────┤
│ PARENT                   │
│ IEEE MAC   0x00124b00... │   unique ID of the parent
│ SHORT ADDR      DEPTH    │   16-bit address / hops to coordinator
│ ──────────────────────── │
│ SIGNAL     -62 dBm ▂▄▆█  │   RSSI towards the parent
│ ──────────────────────── │
│ LQI Z2M       BATTERY    │   LQI as seen by Zigbee2MQTT / battery level
└──────────────────────────┘
```

## Buttons

| Button | Pin | Action | Effect |
| --- | --- | --- | --- |
| **BOOT** | GPIO9 | Click | Query the parent-reported LQI (Z2M-style) |
| **BOOT** | GPIO9 | Hold 3 s, release | Refresh parent (leave + rejoin through the best router) |
| **BOOT** | GPIO9 | Hold 10 s | Factory reset (forgets the current Zigbee network) |
| **PWR** | GPIO18 | Click | Backlight on / off |
| **PWR** | GPIO18 | Hold | Cycle brightness (100 % → 60 % → 30 %) |

The physical **RST** button is a plain hardware reboot (the network association is kept).

## Usage

1. Enable pairing ("Permit join") on your Zigbee coordinator / gateway.
2. Flash the firmware (see below).
3. Wait until the device has joined (status shown on the screen).
4. Walk around and read the values. Click **BOOT** to force an LQI request.

After a factory reset the device must be paired again.

## Building (Arduino IDE)

### Requirements

- Arduino IDE 2.x with the **esp32** board package by Espressif (3.3.0 tested; 3.1.1 and 3.2.0 lack some `ZigbeeAnalog` methods).
  Add this URL under *File → Preferences → Additional boards manager URLs*:
  `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
- Libraries (Library Manager):
  - **OneButton** 2.6.2 (Matthias Hertel)
  - **GFX Library for Arduino** 1.7.0 (moononournation)

![Board selection](pictures/setup_v02.png)

### Tools menu settings

![Tools menu](pictures/setup_v03.png)

- **Board**: ESP32C6 Dev Module
- **USB CDC On Boot**: Enabled
- **Erase All Flash Before Sketch Upload**: Disabled
- **Flash Size**: 4MB (32Mb)
- **Partition Scheme**: Zigbee 4MB with spiffs
- **Zigbee Mode**: Zigbee ZCZR (coordinator/router)

Open `zigbee_scanner/zigbee_scanner.ino`, select the board's serial port, and upload.
The serial monitor (115200 baud) mirrors the values shown on the screen.

## Project layout

```
zigbee_scanner/
├── zigbee_scanner.ino   # setup/loop, buttons, Zigbee endpoint
├── link_quality.h       # neighbor table, Mgmt_Lqi_req, rejoin
├── display.h            # ST7789 UI
└── battery.h            # battery voltage → percentage
```

## License

[MIT](LICENSE)
