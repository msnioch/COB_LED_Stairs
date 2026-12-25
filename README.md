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
3. Receiving a valid ESP-NOW message also requests the local LED to turn on.
   Messages contain an `EspNowMessage` structure with the sender's configured
   MAC address as 17 characters plus a null terminator (18 bytes total).
   Both controllers must use this message format; older payloads are rejected.
4. The LED ramps up to the configured brightness, stays on for up to the
   configured timeout, then ramps down. A new trigger resets
   the on-time; a trigger during ramp-down starts the ramp-up again.

## Configuration

### Static Configuration

Edit `Device_Config.hpp` and `Config_Handler.hpp` for the installation:

- `device_id`: `0` for the ground floor or `1` for the first floor. Configure
  the two controllers with opposite IDs. This value is no longer sent in the
  message or used for recipient selection.
- `GROUND_FLOOR_MAC` and `FIRST_FLOOR_MAC`: set these to the ESP-NOW MAC
  addresses of the corresponding peer boards. The recipient is selected at
  configuration loading using `device_mac` from the saved configuration:
  a case-insensitive match with `GROUND_FLOOR_MAC` selects `FIRST_FLOOR_MAC`;
  any other valid MAC selects `GROUND_FLOOR_MAC`. An invalid or unavailable
  MAC prevents ESP-NOW initialization and sending; local lighting still works.
- `MIN_DIST` / `MAX_DIST`: detection range in millimetres.
- `DEFAULT_MAX_BRIGHT`, `DEFAULT_TURN_ON_DELAY_MS`,
  `DEFAULT_TURN_OFF_DELAY_MS`: initial LED settings, overridden by saved
  runtime configuration.
- `I2C_SDA_PIN`, `I2C_SCL_PIN`, `LED_PWM_PIN`: wiring assignments.

### Runtime Configuration (LittleFS)

The firmware stores the LED settings and the device's station MAC address in
`/config.json` on the ESP32's flash storage (LittleFS):

| JSON field | Allowed range | Default | Meaning |
| --- | --- | --- | --- |
| `max_enable_s` | 1–600 | 120 | Time before fading out, in seconds |
| `max_bright` | 1–255 | 175 | Maximum PWM brightness; 255 is full brightness |
| `turn_on_delay_ms` | 1–255 | 30 | Delay per fade-in step, in milliseconds |
| `turn_off_delay_ms` | 1–255 | 90 | Delay per fade-out step, in milliseconds |
| `device_mac` | MAC address | Read from device | ESP32 station interface MAC address |
| `send_mac` | MAC address | Derived from `device_mac` | ESP-NOW recipient address |

- **First run**: If `/config.json` is missing, saves all default settings
  using the same verified write as configuration updates.
- **Subsequent runs**: Loads the saved value from `/config.json`.
- **Updating**: Use the authenticated `/config` page to edit all four settings.
  Saving updates LittleFS and the running configuration together only after
  the complete file has been written and verified.

Older files containing only `max_enable_s` remain supported: missing LED fields
use their defaults and are included in the next save. Invalid existing fields
are rejected without replacing the file, including LED fields set to 0.
If `device_mac` is absent, the firmware reads the station MAC and adds it to the
configuration once. Existing valid MAC values are retained on subsequent boots
and configuration updates. Both the device MAC and the recipient MAC are
displayed on the `/config` page.
`deduce_send_mac()` selects the recipient immediately after reading the device
MAC or loading it from JSON. The derived `send_mac` is saved with the other
settings; missing or outdated values are corrected once during loading.
ESP-NOW uses the prepared `send_MAC` pointer without repeating the selection.

The configuration is loaded before Wi-Fi initialization in `setup()`. After
connecting, open `http://<device-ip>/config` in a browser and sign in with the
same credentials used for `/update`. The IP address is printed on the serial
monitor and may vary. The page and OTA are available during the 120-second
startup window only; Wi-Fi is disconnected afterwards. The header on `/config`
shows the seconds remaining in that same update window. JavaScript counts down
from the remaining time reported by the firmware; refreshing the page does not
restart the window. When it reaches zero, the page displays "Setup window ended"
and disables the form.

The firmware uses `LittleFS.begin(true)` to mount the filesystem. If mounting
fails with a filesystem error (`ESP_FAIL`), it attempts to format the filesystem
partition and mount it again. Formatting deletes all files on that partition,
including any saved configuration. After successful recovery, the firmware
creates `/config.json` with all default settings. The partition
is not formatted on normal startup.

If mounting still fails or the configuration cannot be loaded, the configuration
page returns an error and does not allow saving; see the serial monitor.
Automatic formatting does not fix a missing filesystem partition or an invalid
configuration file on a successfully mounted filesystem.
Existing configurations with a value above 600 seconds are rejected without
changing the file; update `/config.json` on the device to a value from 1 to 600.
`config.json` shows the default file format. It is an example only:
editing it in the repository does not update `/config.json` on a device.

The configuration page uses the same credentials as `/update`, provided by
`IoT_Lib`. HTTP does not encrypt traffic; use only on a trusted network and do
not expose the device to the internet.

To preview the configuration page without a device, run `python preview_config.py`
from this directory and open the generated `config_preview.html` in a browser.
The preview uses the firmware's default values and cannot save settings.
The live countdown is available only on the device, not in the preview.

Both controllers must use the same ESP-NOW Wi-Fi channel. The firmware sets
channel 6 in `init_esp_now()`.

## Software and dependencies

- Arduino IDE or Arduino CLI with the ESP32 Arduino core and an ESP32-S2 board
  definition. Select **ESP32S2 Dev Module**.
- `Adafruit_VL53L0X` library.
- `ArduinoJson` library (7.x) for JSON configuration parsing.
- The project-specific `IoT_Lib.hpp` library, which supplies the Wi-Fi,
  firmware-update, timer, and logging helpers used by the sketch. Use a
  version that supports route registration callbacks in `init_firmware_update`
  and provides `firmware_update_remaining_ms()` for the configuration countdown.
- ElegantOTA 3.1.7 and its recommended async dependencies, if provided by
  `IoT_Lib.hpp`:
  - ESP32: `AsyncTCP` 3.3.7 and `ESPAsyncWebServer` 3.7.3
  - ESP8266: `ESPAsyncTCP` 2.0.0 and `ESPAsyncWebServer` 3.7.3

For ElegantOTA async mode, enable
`#define ELEGANTOTA_USE_ASYNC_WEBSERVER 1` in `ElegantOTA.h`, as required by
the library's setup instructions. The ESP8266 dependency is listed for
reference by the existing ElegantOTA setup; this project targets ESP32-S2.

## ESP32S2 Dev Module Configuration

Configure the board options in Arduino IDE as follows:

| Option | Value |
| --- | --- |
| USB CDC On Boot | Enabled |
| CPU Frequency | 80MHz (WiFi) |
| Core Debug Level | None |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Flash Frequency | 80MHz |
| Flash Mode | QIO |
| Flash Size | 4MB (32Mb) |
| JTAG Adapter | Disabled |
| USB Firmware MSC On Boot | Disabled |
| Partition Scheme | Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS) |
| PSRAM | Disabled |
| Upload Mode | Internal USB |
| Upload Speed | 115200 |
| Zigbee Mode | Disabled |
