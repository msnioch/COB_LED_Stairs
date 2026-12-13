#include "Device_Config.hpp"
#include "Config_Handler.hpp"
#include "Config_Web.hpp"
#include "Esp_Now.hpp"
#include "VL53L0X_Sensor.hpp"
#include "LED_Handling.hpp"

void setup()
{
  Serial.begin(SERIAL_SPEED);
  #ifdef DEBUG_MODE_1
    delay(2000);
  #endif
  init_led_handling();
  const bool config_ready = load_config();
  connect_WiFi(false, [config_ready]()
  {
    init_firmware_update([config_ready](ELEGANTOTA_WEBSERVER &server,
                                        const char *username, const char *password)
    {
      register_config_routes(server, username, password, config_ready);
    });
  });
  init_esp_now();
  init_vl53l0x_sensor();
  xTaskCreate(led_handling_loop, "led_handling_loop", 2500, nullptr, 0, &task);
}

void loop()
{
  const uint16_t distance = get_distance();
  if (distance >= MIN_DIST && distance < MAX_DIST)
  {
    esp_now_send(send_MAC, (uint8_t *) &device_id, sizeof(device_id));
    req_turn_on_led = true;
  }
  Printf()
}
