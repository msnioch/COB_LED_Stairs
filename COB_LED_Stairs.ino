#include "Device_Config.hpp"
#include "Esp_Now.hpp"
#include "VL53L0X_Sensor.hpp"
#include "LED_Handling.hpp"

void setup()
{
  Serial.begin(SERIAL_SPEED);
  init_led_handling();
  connect_WiFi(false, [] () { init_firmware_update(); });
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
