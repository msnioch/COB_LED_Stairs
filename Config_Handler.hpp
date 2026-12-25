#ifndef CONFIG_HANDLER
#define CONFIG_HANDLER

#include <LittleFS.h>
#include <ArduinoJson.h>
#include <atomic>
#include <esp_mac.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdlib.h>

#define CONFIG_FILE "/config.json"

const uint16_t MAX_CONFIG_ENABLE_S = 600;
#define MAX_PEERS 10

std::atomic<bool> config_ready{false};
uint8_t peer_macs[MAX_PEERS][6] = {};
size_t peer_count = 0;
String device_mac_address;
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

bool parse_mac_address(const String &mac, uint8_t *bytes)
{
  if (!is_valid_device_mac(mac) || bytes == nullptr)
    return false;

  for (size_t i = 0; i < 6; ++i)
  {
    char hex_byte[3] = {mac[i * 3], mac[i * 3 + 1], '\0'};
    bytes[i] = static_cast<uint8_t>(strtoul(hex_byte, nullptr, 16));
  }
  return true;
}

String format_mac_address(const uint8_t *mac)
{
  char formatted_mac[18];
  snprintf(formatted_mac, sizeof(formatted_mac),
           "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(formatted_mac);
}

bool is_valid_peer_mac(const uint8_t *mac)
{
  if (mac == nullptr || (mac[0] & 1) != 0)
    return false;

  bool all_zero = true;
  for (size_t i = 0; i < 6; ++i)
    all_zero = all_zero && mac[i] == 0;
  if (all_zero)
    return false;

  uint8_t own_mac[6];
  return parse_mac_address(device_mac_address, own_mac) &&
         memcmp(mac, own_mac, sizeof(own_mac)) != 0;
}

bool peer_exists(const uint8_t *mac)
{
  for (size_t i = 0; i < peer_count; ++i)
    if (memcmp(peer_macs[i], mac, 6) == 0)
      return true;
  return false;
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
  return true;
}

bool save_config_unlocked(const uint16_t max_enable_s, const uint16_t max_bright,
                          const uint16_t turn_on_delay_ms,
                          const uint16_t turn_off_delay_ms)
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
  if (peer_count > MAX_PEERS)
  {
    Serial.println("Too many peer MAC addresses; configuration not saved.");
    return false;
  }
  for (size_t i = 0; i < peer_count; ++i)
  {
    if (!is_valid_peer_mac(peer_macs[i]))
    {
      Serial.println("Invalid peer MAC address; configuration not saved.");
      return false;
    }
    for (size_t j = 0; j < i; ++j)
    {
      if (memcmp(peer_macs[i], peer_macs[j], 6) == 0)
      {
        Serial.println("Duplicate peer MAC address; configuration not saved.");
        return false;
      }
    }
  }

  JsonDocument doc;
  doc["device_mac"] = device_mac_address;
  JsonArray peers = doc["peers"].to<JsonArray>();
  for (size_t i = 0; i < peer_count; ++i)
    peers.add(format_mac_address(peer_macs[i]));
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
  JsonArray verified_peers = verification["peers"].as<JsonArray>();
  if (verified_peers.size() != peer_count)
  {
    Serial.println("Failed to verify peer MAC addresses in config file!");
    LittleFS.remove(tempFile);
    return false;
  }
  for (size_t i = 0; i < peer_count; ++i)
  {
    if (!verified_peers[i].is<const char *>() ||
        verified_peers[i].as<String>() != format_mac_address(peer_macs[i]))
    {
      Serial.println("Failed to verify peer MAC addresses in config file!");
      LittleFS.remove(tempFile);
      return false;
    }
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

bool save_config(const uint16_t max_enable_s, const uint16_t max_bright,
                 const uint16_t turn_on_delay_ms, const uint16_t turn_off_delay_ms)
{
  static const SemaphoreHandle_t config_save_mutex = xSemaphoreCreateMutex();
  if (config_save_mutex == nullptr ||
      xSemaphoreTake(config_save_mutex, portMAX_DELAY) != pdTRUE)
  {
    Serial.println("Failed to acquire configuration save lock.");
    return false;
  }

  const bool saved = save_config_unlocked(max_enable_s, max_bright,
                                          turn_on_delay_ms, turn_off_delay_ms);
  xSemaphoreGive(config_save_mutex);
  return saved;
}

bool load_config_peers(const JsonDocument &doc)
{
  const JsonVariantConst peers = doc["peers"];
  if (peers.isUnbound())
  {
    const JsonVariantConst legacy_peer = doc["send_mac"];
    if (legacy_peer.isUnbound())
      return true;

    uint8_t mac[6];
    if (!legacy_peer.is<const char *>() ||
        !parse_mac_address(legacy_peer.as<String>(), mac) ||
        !is_valid_peer_mac(mac))
    {
      Serial.println("Invalid legacy send_mac in config file.");
      return false;
    }
    memcpy(peer_macs[peer_count++], mac, sizeof(mac));
    return true;
  }

  if (!peers.is<JsonArrayConst>())
  {
    Serial.println("Invalid peers in config file; expected an array.");
    return false;
  }

  for (JsonVariantConst peer : peers.as<JsonArrayConst>())
  {
    uint8_t mac[6];
    if (!peer.is<const char *>() ||
        !parse_mac_address(peer.as<String>(), mac) ||
        !is_valid_peer_mac(mac) || peer_exists(mac) ||
        peer_count >= MAX_PEERS)
    {
      Serial.println("Invalid or duplicate peer MAC address in config file.");
      return false;
    }
    memcpy(peer_macs[peer_count++], mac, sizeof(mac));
  }
  return true;
}

void load_config()
{
  config_ready.store(false);
  peer_count = 0;
  if (!LittleFS.begin(true))
  {
    Serial.println("Failed to initialize LittleFS!");
    return;
  }

  if (!LittleFS.exists(CONFIG_FILE))
  {
    Printf("Config file not found, creating default...")
    if (read_device_mac() &&
        save_config(DEFAULT_MAX_ENABLE_S, DEFAULT_MAX_BRIGHT,
                    DEFAULT_TURN_ON_DELAY_MS, DEFAULT_TURN_OFF_DELAY_MS))
    {
      config_ready.store(true);
    }
    return;
  }

  File configFile = LittleFS.open(CONFIG_FILE, "r");
  if (!configFile)
  {
    Serial.println("Failed to open config file!");
    return;
  }

  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, configFile);
  configFile.close();

  if (error)
  {
    Serial.print("Failed to parse config file: ");
    Serial.println(error.c_str());
    return;
  }

  const JsonVariantConst max_enable = doc["max_enable_s"];
  const uint16_t max_enable_s = max_enable.as<uint16_t>();
  if (!max_enable.is<uint16_t>() ||
      max_enable_s == 0 || max_enable_s > MAX_CONFIG_ENABLE_S)
  {
    Serial.println("Invalid max_enable_s in config file (expected 1-600).");
    return;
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
      return;
    }
    led_values[i] = doc[led_fields[i]].as<uint8_t>();
  }

  const bool needs_mac_migration = doc["device_mac"].isUnbound();
  if (needs_mac_migration)
  {
    if (!read_device_mac())
      return;
  }
  else
  {
    if (!doc["device_mac"].is<const char *>())
    {
      Serial.println("Invalid device_mac in config file.");
      return;
    }
    device_mac_address = doc["device_mac"].as<String>();
    if (!is_valid_device_mac(device_mac_address))
    {
      Serial.println("Invalid device_mac in config file.");
      return;
    }
  }

  if (!load_config_peers(doc))
    return;

  config_max_enable_s = max_enable_s;
  config_max_bright = led_values[0];
  config_turn_on_delay_ms = led_values[1];
  config_turn_off_delay_ms = led_values[2];
  const bool needs_peer_migration = doc["peers"].isUnbound() ||
                                   !doc["send_mac"].isUnbound();
  if ((needs_mac_migration || needs_peer_migration) &&
      !save_config(config_max_enable_s, config_max_bright,
                   config_turn_on_delay_ms, config_turn_off_delay_ms))
  {
    return;
  }
  Printf("Loaded MAX_ENABLE_S: %u seconds", config_max_enable_s)
  config_ready.store(true);
}

#endif CONFIG_HANDLER
