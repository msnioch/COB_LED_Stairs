#ifndef DEVICE_CONFIG
#define DEVICE_CONFIG

// Logging mode
// #define DEBUG_MODE_1

#include <IoT_Lib.hpp>
TaskHandle_t task;
Timer main_timer;

#define MIN_DIST 100
#define MAX_DIST 1000
#define LOOP_DELAY_MS 50

// Led config
#define DEFAULT_MAX_ENABLE_S 120
#define DEFAULT_MAX_BRIGHT 100
#define DEFAULT_TURN_ON_DELAY_MS 30
#define DEFAULT_TURN_OFF_DELAY_MS 100

// Device MAC addresses
const uint8_t broadcast_MAC[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
const uint8_t GROUND_FLOOR_MAC[] = {0x48, 0x27, 0xE2, 0x46, 0xD6, 0x0C};
const uint8_t FIRST_FLOOR_MAC[] = {0xCC, 0x8D, 0xA2, 0x8D, 0x01, 0x1C};

// Pins configuration
#define I2C_SCL_PIN 35  // D1
#define I2C_SDA_PIN 33  // D2
#define LED_PWM_PIN 18  // D3

#endif DEVICE_CONFIG
