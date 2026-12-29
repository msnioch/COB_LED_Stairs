#include "Device_Config.hpp"
#include "Config_Handler.hpp"
#include "LED_Handling.hpp"
#include "Esp_Now.hpp"
#include "Config_Web.hpp"
#include "VL53L0X_Sensor.hpp"

void setup()
{
  Serial.begin(SERIAL_SPEED);
  #ifdef DEBUG_MODE_1
    delay(2000);
  #endif
  init_led_handling();
  load_config();
  connect_WiFi(false, []()
  {
    init_firmware_update([](ELEGANTOTA_WEBSERVER &server,
                            const char *username, const char *password)
    {
      register_config_routes(server, username, password);
    });
  });
  if (config_ready.load() && !init_esp_now())
    Serial.println("ESP-NOW initialization failed.");
  init_vl53l0x_sensor();
  xTaskCreate(led_handling_loop, "led_handling_loop", 2500, nullptr, 0, &task);
}

void loop()
{
  const uint16_t distance = get_distance();
  if (distance >= MIN_DIST && distance < MAX_DIST)
  {
    req_turn_on_led = true;
    send_esp_now(nullptr, EspNowMessageType::TURN_ON_REQ);  // all paired peers
    delay(ESP_NOW_SEND_INTERVAL_MS);
  }
  Printf()
}
