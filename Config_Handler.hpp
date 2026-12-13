#ifndef CONFIG_HANDLER
#define CONFIG_HANDLER

#include <LittleFS.h>
#include <ArduinoJson.h>

#define CONFIG_FILE "/config.json"
#define DEFAULT_MAX_ENABLE_S 120

const uint16_t MAX_CONFIG_ENABLE_S = 600;
uint16_t config_max_enable_s = DEFAULT_MAX_ENABLE_S;

bool save_config(const uint16_t max_enable_s)
{
  if (max_enable_s == 0 || max_enable_s > MAX_CONFIG_ENABLE_S)
  {
    Serial.println("Invalid max_enable_s (expected 1-600).");
    return false;
  }

  JsonDocument doc;
  doc["max_enable_s"] = max_enable_s;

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
      verification["max_enable_s"].as<uint16_t>() != max_enable_s)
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
  Printf("Config saved with MAX_ENABLE_S: %u", max_enable_s)
  return true;
}

bool load_config()
{
  if (!LittleFS.begin(true))
  {
    Serial.println("Failed to initialize LittleFS!");
    return false;
  }

  if (!LittleFS.exists(CONFIG_FILE))
  {
    Printf("Config file not found, creating default...")
    return save_config(DEFAULT_MAX_ENABLE_S);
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

  config_max_enable_s = doc["max_enable_s"].as<uint16_t>();
  Printf("Loaded MAX_ENABLE_S: %u seconds", config_max_enable_s)
  return true;
}

#endif CONFIG_HANDLER
