# COB LED Stairs

Firmware for a pair of ESP32-S2 controllers that switch stair lighting when a
VL53L0X time-of-flight distance sensor detects a nearby object. The controllers
notify one another over ESP-NOW so that either end of the stairs can trigger
the lighting.

## Hardware

- ESP32-S2 development board
- VL53L0X distance sensor
- COB LED and a suitable external LED driver/MOSFET

The pin assignments in `Device_Config.hpp` are:

| Signal | ESP32-S2 GPIO |
| --- | ---: |
| VL53L0X SDA | 33 |
| VL53L0X SCL | 35 |
| LED driver PWM input | 18 |

Use a common ground between the controller, sensor, and LED driver. Power the
sensor according to its module specifications and ensure its logic levels are
compatible with the ESP32-S2. Do not connect a COB LED directly to an ESP32 pin.

## How it works

1. The VL53L0X takes continuous range measurements. The firmware averages four
   readings.
2. A measured distance from 100 mm (inclusive) to 1000 mm (exclusive) triggers
   the local LED and sends the local device ID to its ESP-NOW peer.
3. Receiving an ESP-NOW message also requests the local LED to turn on.
4. The LED ramps up to the configured brightness, stays on for up to 120
   seconds, then ramps down. A new trigger resets the on-time; a trigger during
   ramp-down starts the ramp-up again.

## Configuration

Edit `Device_Config.hpp` and `Esp_Now.hpp` for the installation:

- `device_id`: `0` for the ground floor or `1` for the first floor. Configure
  the two controllers with opposite IDs.
- `GROUND_FLOOR_MAC` and `FIRST_FLOOR_MAC`: set these to the ESP-NOW MAC
  addresses of the corresponding peer boards.
- `MIN_DIST` / `MAX_DIST`: detection range in millimetres.
- `MAX_ENABLE_S`: maximum LED on-time in seconds.
- `MAX_BRIGHT`: PWM brightness (0–255).
- `TURN_ON_DELAY_MS` / `TURN_OFF_DELAY_MS`: ramp timing.
- `I2C_SDA_PIN`, `I2C_SCL_PIN`, `LED_PWM_PIN`: wiring assignments.

Both controllers must use the same ESP-NOW Wi-Fi channel. The firmware sets
channel 6 in `init_esp_now()`.

## Software and dependencies

- Arduino IDE or Arduino CLI with the ESP32 Arduino core and an ESP32-S2 board
  definition. Select **ESP32S2 Dev Module**.
- `Adafruit_VL53L0X` library.
- The project-specific `IoT_Lib.hpp` library, which supplies the Wi-Fi,
  firmware-update, timer, and logging helpers used by the sketch.
- ElegantOTA 3.1.7 and its recommended async dependencies, if provided by
  `IoT_Lib.hpp`:
  - ESP32: `AsyncTCP` 3.3.7 and `ESPAsyncWebServer` 3.7.3
  - ESP8266: `ESPAsyncTCP` 2.0.0 and `ESPAsyncWebServer` 3.7.3

For ElegantOTA async mode, enable
`#define ELEGANTOTA_USE_ASYNC_WEBSERVER 1` in `ElegantOTA.h`, as required by
the library's setup instructions. The ESP8266 dependency is listed for
reference by the existing ElegantOTA setup; this project targets ESP32-S2.

## Build and upload

1. Install the board core and libraries above, including the project-specific
   `IoT_Lib.hpp` dependency.
2. Open `COB_LED_Stairs.ino` in Arduino IDE and select **ESP32S2 Dev Module**.
3. Set the device ID and peer MAC address for this controller.
4. Connect the hardware and build/upload the sketch to each board, using the
   corresponding configuration on each.

The `build/` directory contains generated compiler outputs; it is not required
to build the firmware and should generally be excluded from version control.
