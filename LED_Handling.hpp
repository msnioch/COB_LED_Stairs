#ifndef LED_HANDLING
#define LED_HANDLING
#include <atomic>

std::atomic<bool> req_turn_on_led{false};
bool loc_led_turned_on = false;
int16_t step = 0;

void turn_on_led()
{
  if (!loc_led_turned_on)
  {
    loc_led_turned_on = true;
    if (step < 0)
      step = 0;
    for(step; step <= config_max_bright; ++step)
    {
      analogWrite(LED_PWM_PIN, step);
      Printf("step: %u", step)
      delay(config_turn_on_delay_ms);
    }
  }
  main_timer.reset();
  req_turn_on_led = false;
  Printf("LED on, timeout: %u seconds", config_max_enable_s)
}

void turn_off_led()
{
  if (loc_led_turned_on)
  {
    loc_led_turned_on = false;
    if (step > config_max_bright)
      step = config_max_bright;
    for(step; step >= 0; --step)
    {
      if (req_turn_on_led)
      {
        turn_on_led();
        return;
      }
      analogWrite(LED_PWM_PIN, step);
      Printf("step: %u", step)
      delay(config_turn_off_delay_ms);
    }
  }
}

void led_handling_loop(void* parameter)
{
  while(true)
  {
    if (req_turn_on_led)
      turn_on_led();
    else if (loc_led_turned_on && main_timer.read_ms() >= SEC_TO_MS(config_max_enable_s))
      turn_off_led();
    Printf()
    delay(LOOP_DELAY_MS);
  }
}

void init_led_handling()
{
  pinMode(LED_PWM_PIN, OUTPUT);
  analogWrite(LED_PWM_PIN, step);
}

#endif LED_HANDLING
