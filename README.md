# Lab 2 Smart Home

Three ESP32 boards form a BLE Mesh network. The sensor node measures light for the relay automation and logs temperature and humidity. The Wi-Fi gateway serves an ON/OFF page.

## What changed

- Added BME280 temperature and humidity readings. It shares GPIO23 (SDA) and GPIO22 (SCL) with the TSL2561.
- Moved the relay input to GPIO25. It turns on below 30 lux and off above 30 lux. The gateway webpage also provides manual ON/OFF control.
- Set the Mesh Identify LEDs to GPIO19 on the gateway, GPIO16 on the sensor and GPIO26 on the switch. GPIO19 also passed a temporary startup test.
- Saved the sensor's Mesh setup across restarts.

## What you need

- An ESP32-S3 DevKitC-1 for the gateway and two ESP32-WROOM development boards for the sensor and switch
- One TSL2561 light sensor breakout and one 3.3 V-compatible BME280 temperature and humidity sensor breakout
- One relay module with a 3.3 V-compatible, active-high input
- Breadboards, jumper wires, and a USB data cable for each board
- An indicator LED and 220 Ω resistor per board for Mesh Identify
- VS Code with PlatformIO, a 2.4 GHz Wi-Fi network, and nRF Mesh on a phone

## Wiring

Connect both sensors to the same I²C bus on the ESP32-WROOM board running `light_sensor/`.

| Part | Pin on the part | Sensor board pin |
| --- | --- | --- |
| BME280 | VCC / VIN | 3V3 |
| BME280 | SDA / SDI | GPIO23 |
| BME280 | SCL / SCK | GPIO22 |
| BME280 | GND | GND |
| TSL2561 | VCC | 3V3 |
| TSL2561 | SDA | GPIO23 |
| TSL2561 | SCL | GPIO22 |
| TSL2561 | GND | GND |
| TSL2561 | ADDR, if exposed | Leave unconnected (address `0x39`) |
| Indicator LED | Anode (long leg) | GPIO16 |

The firmware checks both BME280 addresses (`0x76` and `0x77`). If your breakout exposes `CSB`, tie it to 3V3 for I²C. If `SDO` is exposed and its address is selectable, tie it to GND for `0x76` or 3V3 for `0x77`.

Connect the indicator LED's anode (long leg) to GPIO19 on the gateway, GPIO16 on the sensor board, and GPIO26 on the switch board. On all three boards, connect the LED's cathode (short leg) through a 220 Ω resistor to GND.

On the switch board, connect GPIO25 to the relay module's IN pin, connect the grounds, and power the module at its rated voltage.

## Open and upload

Clone the whole repo. Open the matching folder in VS Code and plug in one board at a time.

| Folder | PlatformIO environment | Main connections |
| --- | --- | --- |
| `gateway/` | `esp32-s3-devkitc-1` | Wi-Fi and the ON/OFF page. Use the S3 COM/UART USB port when using GPIO19 as the indicator. |
| `light_sensor/` | `az-delivery-devkit-v4` | TSL2561 and BME280 share SDA on GPIO23 and SCL on GPIO22. Indicator LED on GPIO16. |
| `switch/` | `az-delivery-devkit-v4` | GPIO25 to the compatible relay input and common GND. Power the relay at its rated voltage. Indicator LED on GPIO26. |

The shared LED and mesh code and the TSL2561 driver are in `shared/`. The sensor firmware also bundles the [Bosch BME280 SensorAPI](https://github.com/boschsensortec/BME280_SensorAPI/tree/c90d419492e26dd95586598a794e65eb2760753a).

1. Before building the gateway, copy `gateway/include/wifi_config.example.h` to `gateway/include/wifi_config.h` and enter your Wi-Fi settings locally. Git ignores the local file.
2. Open a terminal in the selected project folder and run the matching command.

   ```bash
   # From gateway/
   pio run -e esp32-s3-devkitc-1 -t upload -t monitor

   # From light_sensor/ or switch/
   pio run -e az-delivery-devkit-v4 -t upload -t monitor
   ```

3. At 115200 baud, check for `Lux:` and `BME280:` in the sensor monitor and `sta ip:` in the gateway monitor. The BME280 logs temperature and relative humidity about every five seconds.

## Test the lab

1. Power all three boards. Provision them in nRF Mesh on one network and bind the same app key to the models below.

   | Node | App key binding |
   | --- | --- |
   | Gateway | Generic OnOff Client |
   | Switch | Generic OnOff Client and Server |
   | Light sensor | Generic OnOff Server, publication set to All Nodes |

2. From a device on the gateway Wi-Fi network, open `http://` followed by the gateway IP from `sta ip:`. Try ON and OFF with the relay's load terminals empty for the first click test.
3. Cover the TSL2561, then uncover it or shine a light on it. Check that changes across 30 lux reach the switch.

Starter firmware adapted from [Chapter 9 of Packt's Internet of Things with ESP32](https://github.com/PacktPublishing/Internet-of-Things-with-ESP32/tree/main/ch9). The source and bundled drivers retain their licenses.
