# Lab 2 Smart Home

Three ESP32 boards form a BLE Mesh network. The sensor node measures light for the relay automation and logs temperature and humidity. The Wi-Fi gateway serves an ON/OFF page.

## How the three boards work

- The S3 gateway accepts ON/OFF commands from a browser on the same Wi-Fi network and sends them over Bluetooth Mesh.
- The sensor node reads the TSL2561 once per second. Moving below 30 lux sends ON. Moving above 30 lux sends OFF. Exactly 30 lux keeps the last light state. A manual command stays in effect until the next light-state change or another command.
- The switch drives an active-high relay on GPIO25. The BME280 is an extra sensor that logs temperature and humidity locally.
- Each node blinks its own LED during Mesh Identify. The gateway also lights its LED steadily for three seconds at startup.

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

Clone the whole repository, including the shared drivers. In VS Code, open [Lab 2 - Making Your Home Smart.code-workspace](Lab%202%20-%20Making%20Your%20Home%20Smart.code-workspace) to see all three projects. Connect only the target board during each upload.

| Folder | PlatformIO environment | Main connections |
| --- | --- | --- |
| `gateway/` | `esp32-s3-devkitc-1` | Wi-Fi and the ON/OFF page. Use the S3 COM/UART USB port when using GPIO19 as the indicator. |
| `light_sensor/` | `az-delivery-devkit-v4` | TSL2561 and BME280 share SDA on GPIO23 and SCL on GPIO22. Indicator LED on GPIO16. |
| `switch/` | `az-delivery-devkit-v4` | GPIO25 to the compatible relay input and common GND. Power the relay at its rated voltage. Indicator LED on GPIO26. |

The shared LED and mesh code and the TSL2561 driver are in `shared/`. The sensor firmware also bundles the [Bosch BME280 SensorAPI](https://github.com/boschsensortec/BME280_SensorAPI/tree/c90d419492e26dd95586598a794e65eb2760753a).

1. For a new setup, copy [the Wi-Fi template](gateway/include/wifi_config.example.h) to `gateway/include/wifi_config.h` and edit only the ignored local copy. Keep an existing private file if you have one. The template alone lets you compile, but the gateway needs real Wi-Fi settings to get an address.
2. Open a PlatformIO terminal in the corresponding project folder. Run `pio run` to compile without flashing. The default targets match the table above. To flash one board and view its serial output, use the matching command below.

   ```bash
   # From gateway/
   pio run -e esp32-s3-devkitc-1 -t upload -t monitor

   # From light_sensor/ or switch/
   pio run -e az-delivery-devkit-v4 -t upload -t monitor
   ```

3. At 115200 baud, check for `Lux:` and `BME280:` in the sensor monitor. The BME280 logs temperature and relative humidity about every five seconds. The S3 prints the local address after `Gateway page` each time Wi-Fi connects.

## Test the lab

1. Power all three boards. Use nRF Mesh to identify and provision them on one mesh network. Check that only the selected board blinks and that its LED turns off when identification ends. Bind the same application key to the models below. For a fresh setup use one key per model.

   | Node | App key binding |
   | --- | --- |
   | Gateway | Generic OnOff Client |
   | Switch | Generic OnOff Client and Server |
   | Light sensor | Generic OnOff Server, publication set to All Nodes |

2. Open the printed gateway URL on the same Wi-Fi network. With the relay load terminals empty and steady lighting, send ON, OFF, then ON in quick succession. Confirm each change on the switch board's GPIO25 log or relay indicator. The webpage submits a mesh command without waiting for acknowledgement from the switch.
3. Start above 30 lux, cover the TSL2561 until the reading falls below 30, then uncover it until it rises above 30. Confirm ON then OFF on the switch. Keeping the light steady should produce no repeated commands.
4. Briefly disconnect and restore Wi-Fi. Open the latest URL and repeat the manual test. If the page reports that a command is unavailable, check provisioning and the Generic OnOff Client binding. If the page reloads but the relay does not change, check both switch bindings and the sensor publication address.

Record the observed light levels and relay changes for the demonstration. A successful build verifies compilation only.

Starter firmware adapted from [Chapter 9 of Packt's Internet of Things with ESP32](https://github.com/PacktPublishing/Internet-of-Things-with-ESP32/tree/main/ch9). The source and bundled drivers retain their licenses.
