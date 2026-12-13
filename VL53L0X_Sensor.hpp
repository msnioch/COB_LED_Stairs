#ifndef VL53L0X_SENSOR
#define VL53L0X_SENSOR
#include "Adafruit_VL53L0X.h"
#define MEASURE_SAMPLES 4

bool vl53l0x_initialized = false;
Adafruit_VL53L0X vl53l0x;

void init_vl53l0x_sensor()
{
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  if (!vl53l0x.begin())
  {
    Serial.println("Failed to init VL53L0X!");
    return;
  }
  vl53l0x.startRangeContinuous();
  vl53l0x_initialized = true;
  Serial.println("VL53L0X initialised");
}

uint16_t get_distance()
{
  if (!vl53l0x_initialized)
    return 0;

  uint16_t sum = 0;
  for (uint8_t i = 0; i < MEASURE_SAMPLES; ++i)
  {
    if (vl53l0x.waitRangeComplete())
      sum += vl53l0x.readRange();
  }
  Printf("distance: %u", sum / MEASURE_SAMPLES)
  return sum / MEASURE_SAMPLES;
}

#endif VL53L0X_SENSOR
