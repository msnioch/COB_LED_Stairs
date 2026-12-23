#ifndef DEVICE_CONFIG
#define DEVICE_CONFIG

// Logging mode
// #define DEBUG_MODE_1

#include <IoT_Lib.hpp>
TaskHandle_t task;
Timer main_timer;

const uint8_t device_id = 0;  // Parter = 0, Pietro = 1
#define MIN_DIST 100
#define MAX_DIST 1000
#define LOOP_DELAY_MS 50

// Led config
#define DEFAULT_MAX_ENABLE_S 120
#define DEFAULT_MAX_BRIGHT 175
#define DEFAULT_TURN_ON_DELAY_MS 30
#define DEFAULT_TURN_OFF_DELAY_MS 90

// Pins configuration
#define I2C_SCL_PIN 35  // D1
#define I2C_SDA_PIN 33  // D2
#define LED_PWM_PIN 18  // D3

#endif DEVICE_CONFIG
