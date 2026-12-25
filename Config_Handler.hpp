#ifndef CONFIG_HANDLER
#define CONFIG_HANDLER

#include <LittleFS.h>
#include <ArduinoJson.h>
#include <esp_mac.h>

#define CONFIG_FILE "/config.json"

const uint16_t MAX_CONFIG_ENABLE_S = 600;
const uint8_t *send_MAC = nullptr;
String device_mac_address;
String send_mac_address;
uint16_t config_max_enable_s = DEFAULT_MAX_ENABLE_S;
uint8_t config_max_bright = DEFAULT_MAX_BRIGHT;
uint8_t config_turn_on_delay_ms = DEFAULT_TURN_ON_DELAY_MS;
uint8_t config_turn_off_delay_ms = DEFAULT_TURN_OFF_DELAY_MS;

bool is_valid_device_mac(const String &mac)
{
  if (mac.length() != 17)
    return false;

  for (size_t i = 0; i < mac.length(); ++i)
  {
    const char value = mac[i];
    if (i % 3 == 2)
    {
      if (value != ':')
        return false;
    }
    else if (!((value >= '0' && value <= '9') ||
               (value >= 'A' && value <= 'F') ||
               (value >= 'a' && value <= 'f')))
    {
      return false;
    }
  }
  return true;
}

bool deduce_send_mac()
{
  send_MAC = nullptr;
  if (!is_valid_device_mac(device_mac_address))
  {
    Serial.println("Cannot select recipient: invalid device MAC address.");
    return false;
  }

  char formatted_mac[18];
  snprintf(formatted_mac, sizeof(formatted_mac),
           "%02X:%02X:%02X:%02X:%02X:%02X",
           GROUND_FLOOR_MAC[0], GROUND_FLOOR_MAC[1], GROUND_FLOOR_MAC[2],
           GROUND_FLOOR_MAC[3], GROUND_FLOOR_MAC[4], GROUND_FLOOR_MAC[5]);
  send_MAC = device_mac_address.equalsIgnoreCase(formatted_mac)
               ? FIRST_FLOOR_MAC : GROUND_FLOOR_MAC;
  snprintf(formatted_mac, sizeof(formatted_mac),
           "%02X:%02X:%02X:%02X:%02X:%02X",
           send_MAC[0], send_MAC[1], send_MAC[2],
           send_MAC[3], send_MAC[4], send_MAC[5]);
  send_mac_address = formatted_mac;
  return true;
}

bool read_device_mac()
{
  uint8_t mac[6];
  const esp_err_t error = esp_read_mac(mac, ESP_MAC_WIFI_STA);
  if (error != ESP_OK)
  {
    Serial.printf("Failed to read device MAC address (error %d).\n", error);
    return false;
  }

  char formatted_mac[18];
  snprintf(formatted_mac, sizeof(formatted_mac),
           "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  device_mac_address = formatted_mac;
  return deduce_send_mac();
}

bool save_config(const uint16_t max_enable_s, const uint16_t max_bright,
                 const uint16_t turn_on_delay_ms, const uint16_t turn_off_delay_ms)
{
  if (max_enable_s == 0 || max_enable_s > MAX_CONFIG_ENABLE_S)
  {
    Serial.println("Invalid max_enable_s (expected 1-600).");
    return false;
  }
  if (max_bright == 0 || max_bright > 255 ||
      turn_on_delay_ms == 0 || turn_on_delay_ms > 255 ||
      turn_off_delay_ms == 0 || turn_off_delay_ms > 255)
  {
    Serial.println("Invalid LED configuration (expected 1-255).");
    return false;
  }
  if (!is_valid_device_mac(device_mac_address))
  {
    Serial.println("Invalid device MAC address; configuration not saved.");
    return false;
  }
  if (send_MAC == nullptr || !is_valid_device_mac(send_mac_address))
  {
    Serial.println("Invalid recipient MAC address; configuration not saved.");
    return false;
  }

  JsonDocument doc;
  doc["device_mac"] = device_mac_address;
  doc["send_mac"] = send_mac_address;
  doc["max_enable_s"] = max_enable_s;
  doc["max_bright"] = max_bright;
  doc["turn_on_delay_ms"] = turn_on_delay_ms;
  doc["turn_off_delay_ms"] = turn_off_delay_ms;

  const char *tempFile = "/config.tmp";
  File configFile = LittleFS.open(tempFile, "w");
  if (!configFile)
  {
    Serial.println("Failed to open temporary config file!");
    return false;
  }

  const size_t written = serializeJson(doc, configFile);
  configFile.flush();
  const bool writeFailed = written != measureJson(doc) || configFile.getWriteError();
  configFile.close();
  if (writeFailed)
  {
    Serial.println("Failed to write config file!");
    LittleFS.remove(tempFile);
    return false;
  }

  File verificationFile = LittleFS.open(tempFile, "r");
  if (!verificationFile)
  {
    Serial.println("Failed to reopen temporary config file!");
    LittleFS.remove(tempFile);
    return false;
  }
  JsonDocument verification;
  const DeserializationError error = deserializeJson(verification, verificationFile);
  verificationFile.close();
  if (error || !verification["max_enable_s"].is<uint16_t>() ||
      verification["max_enable_s"].as<uint16_t>() != max_enable_s ||
      !verification["device_mac"].is<const char *>() ||
      verification["device_mac"].as<String>() != device_mac_address ||
      !verification["send_mac"].is<const char *>() ||
      verification["send_mac"].as<String>() != send_mac_address ||
      !verification["max_bright"].is<uint16_t>() ||
      verification["max_bright"].as<uint16_t>() != max_bright ||
      !verification["turn_on_delay_ms"].is<uint16_t>() ||
      verification["turn_on_delay_ms"].as<uint16_t>() != turn_on_delay_ms ||
      !verification["turn_off_delay_ms"].is<uint16_t>() ||
      verification["turn_off_delay_ms"].as<uint16_t>() != turn_off_delay_ms)
  {
    Serial.println("Failed to verify temporary config file!");
    LittleFS.remove(tempFile);
    return false;
  }

  if (!LittleFS.rename(tempFile, CONFIG_FILE))
  {
    Serial.println("Failed to replace config file!");
    LittleFS.remove(tempFile);
    return false;
  }

  config_max_enable_s = max_enable_s;
  config_max_bright = static_cast<uint8_t>(max_bright);
  config_turn_on_delay_ms = static_cast<uint8_t>(turn_on_delay_ms);
  config_turn_off_delay_ms = static_cast<uint8_t>(turn_off_delay_ms);
  Printf("Config saved with MAX_ENABLE_S: %u", max_enable_s)
  return true;
}

bool load_config()
{
  send_MAC = nullptr;
  if (!LittleFS.begin(true))
  {
    Serial.println("Failed to initialize LittleFS!");
    return false;
  }

  if (!LittleFS.exists(CONFIG_FILE))
  {
    Printf("Config file not found, creating default...")
    if (!read_device_mac())
      return false;
    if (!save_config(DEFAULT_MAX_ENABLE_S, DEFAULT_MAX_BRIGHT,
                     DEFAULT_TURN_ON_DELAY_MS, DEFAULT_TURN_OFF_DELAY_MS))
    {
      send_MAC = nullptr;
      return false;
    }
    return true;
  }

  File configFile = LittleFS.open(CONFIG_FILE, "r");
  if (!configFile)
  {
    Serial.println("Failed to open config file!");
    return false;
  }

  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, configFile);
  configFile.close();

  if (error)
  {
    Serial.print("Failed to parse config file: ");
    Serial.println(error.c_str());
    return false;
  }

  if (!doc["max_enable_s"].is<uint16_t>() ||
      doc["max_enable_s"].as<uint16_t>() == 0 ||
      doc["max_enable_s"].as<uint16_t>() > MAX_CONFIG_ENABLE_S)
  {
    Serial.println("Invalid max_enable_s in config file (expected 1-600).");
    return false;
  }

  const char *led_fields[] = {"max_bright", "turn_on_delay_ms", "turn_off_delay_ms"};
  uint8_t led_values[] = {DEFAULT_MAX_BRIGHT, DEFAULT_TURN_ON_DELAY_MS,
                          DEFAULT_TURN_OFF_DELAY_MS};
  for (size_t i = 0; i < 3; ++i)
  {
    if (doc[led_fields[i]].isUnbound())
      continue;
    if (!doc[led_fields[i]].is<uint8_t>() ||
        doc[led_fields[i]].as<uint8_t>() == 0)
    {
      Serial.printf("Invalid %s in config file (expected 1-255).\n", led_fields[i]);
      return false;
    }
    led_values[i] = doc[led_fields[i]].as<uint8_t>();
  }

  const bool needs_mac_migration = doc["device_mac"].isUnbound();
  if (needs_mac_migration)
  {
    if (!read_device_mac())
      return false;
  }
  else
  {
    if (!doc["device_mac"].is<const char *>())
    {
      Serial.println("Invalid device_mac in config file.");
      return false;
    }
    device_mac_address = doc["device_mac"].as<String>();
    if (!is_valid_device_mac(device_mac_address))
    {
      Serial.println("Invalid device_mac in config file.");
      return false;
    }
    if (!deduce_send_mac())
      return false;
  }

  const bool needs_send_mac_migration = doc["send_mac"].isUnbound() ||
      !doc["send_mac"].is<const char *>() ||
      doc["send_mac"].as<String>() != send_mac_address;

  config_max_enable_s = doc["max_enable_s"].as<uint16_t>();
  config_max_bright = led_values[0];
  config_turn_on_delay_ms = led_values[1];
  config_turn_off_delay_ms = led_values[2];
  if ((needs_mac_migration || needs_send_mac_migration) &&
      !save_config(config_max_enable_s, config_max_bright,
                   config_turn_on_delay_ms, config_turn_off_delay_ms))
  {
    send_MAC = nullptr;
    return false;
  }
  Printf("Loaded MAX_ENABLE_S: %u seconds", config_max_enable_s)
  return true;
}

#endif CONFIG_HANDLER
