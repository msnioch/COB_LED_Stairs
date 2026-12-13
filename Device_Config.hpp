#ifndef DEVICE_CONFIG
#define DEVICE_CONFIG
#include <IoT_Lib.hpp>
TaskHandle_t task;
Timer main_timer;

// Device config
// #define DEBUG_MODE_1
const uint8_t device_id = 1;  // Parter = 0, Pietro = 1
#define MIN_DIST 100
#define MAX_DIST 1000
#define LOOP_DELAY_MS 50

// Led config
#define MAX_ENABLE_S 120
#define MAX_BRIGHT 175        // maximum brightness is 255
#define TURN_ON_DELAY_MS 30   // delay between steps while turn on
#define TURN_OFF_DELAY_MS 90  // delay between steps while turn off

// Pins configuration
#define I2C_SCL_PIN 35  // D1
#define I2C_SDA_PIN 33  // D2
#define LED_PWM_PIN 18  // D3

#endif DEVICE_CONFIG
