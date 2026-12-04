# TRI NETRA — ESP32 Smart Detection & Alert Car

This folder contains the consolidated Arduino sketch for TRI NETRA.

## Important: what “run” means

Your friend can extract this ZIP and open the project immediately, but the robot cannot run from software alone. They must have the ESP32 and modules wired, install the Arduino IDE and required libraries, enter their own Wi-Fi / ThingSpeak / phone details in `config.h`, then upload the sketch to the board.

## 1. Files

- `TRI_NETRA.ino` — main ESP32 program
- `config.h` — credentials/settings to edit
- `README.md` — setup and wiring guide

## 2. Required software

1. Install Arduino IDE 2.x: https://www.arduino.cc/en/software
2. In Arduino IDE, open **Tools → Board → Boards Manager**.
3. Search for **esp32 by Espressif Systems** and install it.
4. Install these libraries using **Sketch → Include Library → Manage Libraries**:
   - **TinyGPSPlus** (by Mikal Hart)
   - **DHT sensor library** (by Adafruit)
   - **Adafruit Unified Sensor** (by Adafruit), if requested by the DHT library

`BluetoothSerial`, `WiFi`, `HTTPClient`, and `HardwareSerial` are included with the ESP32 Arduino core.

## 3. Configure your credentials

Open `config.h` and replace:
- `YOUR_WIFI_NAME`
- `YOUR_WIFI_PASSWORD`
- `YOUR_THINGSPEAK_WRITE_API_KEY`
- `+COUNTRYCODEXXXXXXXXXX`

Do not share your real credentials in a public repository or group chat. Each person should use their own ThingSpeak Write API Key and phone number.

## 4. Open and upload

1. Extract the ZIP.
2. Open the `TRI_NETRA` folder.
3. Open `TRI_NETRA.ino` in Arduino IDE.
4. Connect the ESP32 using a USB data cable.
5. Select **Tools → Board → ESP32 Arduino → ESP32 Dev Module** (or the exact ESP32 model you own).
6. Select the correct port under **Tools → Port**.
7. Click **Verify** (✓). Fix any missing-library prompts.
8. Click **Upload** (→).
9. Open **Tools → Serial Monitor**, set baud rate to **115200**.
10. Pair a phone with Bluetooth device **TRI_NETRA** and send single-character commands.

## 5. Bluetooth commands

| Character | Action |
|---|---|
| `F` | Forward |
| `B` | Backward |
| `L` | Left |
| `R` | Right |
| `S` | Stop |

The final supplied sketch had `F` and `B` reversed. This packaged version uses the conventional mapping above. If the physical car moves in the opposite direction, swap the motor wiring or reverse the corresponding motor logic.

## 6. Pin mapping

| Module / signal | ESP32 pin |
|---|---:|
| Motor driver IN1 | GPIO 14 |
| Motor driver IN2 | GPIO 27 |
| Motor driver IN3 | GPIO 26 |
| Motor driver IN4 | GPIO 25 |
| MQ-2 analog output | GPIO 32 |
| Hall sensor analog output | GPIO 33 |
| Metal sensor digital output | GPIO 13 |
| DHT11 data | GPIO 4 |
| SIM800L TX → ESP32 RX | GPIO 19 |
| ESP32 TX → SIM800L RX | GPIO 18 |
| GPS TX → ESP32 RX | GPIO 16 |
| ESP32 TX → GPS RX | GPIO 17 |

UART wiring note: connect each module's TX to the ESP32 RX pin shown, and module RX to ESP32 TX where required. Check the voltage requirements of each module.

## 7. ThingSpeak fields

The sketch sends an update every 15 seconds:

| ThingSpeak field | Value |
|---|---|
| Field 1 | MQ-2 analog reading |
| Field 2 | Hall sensor analog reading |
| Field 3 | Metal sensor digital state |
| Field 4 | Temperature in °C |
| Field 5 | Latitude |
| Field 6 | Longitude |

Create a ThingSpeak channel with these fields enabled, then copy its **Write API Key** into `config.h`. The free channel update interval is commonly 15 seconds; do not reduce this interval unless your account/plan allows it.

## 8. Sensor logic and calibration

The code follows the polarity assumptions from the latest code you supplied:
- Gas: MQ-2 reading greater than `2800`
- Magnet: Hall reading less than `2000`
- Metal: digital output is `HIGH`
- Temperature: above `40.0 °C`

These are not universal values. Sensor modules vary, and the metal/Hall output polarity may be opposite on your hardware. Check readings in Serial Monitor and adjust the constants / polarity before relying on alerts. MQ-2 sensors require warm-up and calibration; raw ADC values are not a calibrated gas concentration.

If GPS has no valid fix, the sketch uses the fallback coordinates in the `.ino` file (currently Pune example coordinates). This is not the robot's live location. Change or remove the fallback if inappropriate.

## 9. Hardware and safety notes

- **Do not power motors from ESP32 GPIO pins.** Use a suitable motor driver and a separate motor supply.
- **SIM800L needs a stable supply capable of high current bursts** (often around 2 A peak, depending on board/module). Do not power it from the ESP32 3.3 V pin. Follow the exact SIM800L breakout's voltage requirements.
- Connect grounds together (ESP32, motor driver, sensors, GPS, GSM) while keeping power rails appropriate for each module.
- ESP32 GPIOs are **3.3 V logic** and are not 5 V tolerant. Ensure sensor outputs do not exceed safe GPIO voltage.
- Check your SIM800L carrier/network compatibility. Many regions/operators have shut down 2G; SMS will not work if 2G service is unavailable.
- Test with wheels lifted and a safe power setup first. The sketch stops the car when a sensor alert triggers, but it is not a certified safety controller.

## 10. Troubleshooting

- **BluetoothSerial compile error:** confirm the selected board is a Bluetooth Classic-capable ESP32. ESP32-S2, ESP32-C3 and ESP32-S3 do not support Bluetooth Classic SPP in the same way; this sketch expects a compatible original ESP32 board.
- **No Bluetooth device:** check board compatibility and power; reset the ESP32 and scan again.
- **Wi-Fi does not connect:** verify `config.h`, 2.4 GHz Wi-Fi availability, and router credentials. The program times out and retries later.
- **GPS shows fallback location:** move the GPS antenna outdoors with a clear sky view; allow time for a fix.
- **SMS not received:** check SIM balance/service, antenna, network registration, 2G availability, power supply, and serial AT responses.
- **ThingSpeak not updating:** verify channel fields and Write API Key; check Serial Monitor HTTP response. A response of `0` commonly means the update was not accepted (for example, rate limit or invalid key).
- **Wrong sensor alerts:** inspect raw values and adjust thresholds and HIGH/LOW polarity.

## 11. Before first use checklist

- [ ] Correct ESP32 board selected
- [ ] Required libraries installed
- [ ] `config.h` filled with your own details
- [ ] Wiring checked against the pin table
- [ ] SIM800L and motors have suitable external power
- [ ] Common ground connected
- [ ] Sensor thresholds/polarities verified
- [ ] Tested with wheels lifted
