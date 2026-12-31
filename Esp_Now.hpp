#ifndef ESP_NOW
#define ESP_NOW

#include <atomic>
#include <esp_wifi.h>
#include <esp_now.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#define PAIRING_WINDOW_TIMEOUT_S 60
#define INVITE_RETRY_INTERVAL_MS 1000
#define CONFIG_SYNC_RETRY_TIMEOUT_S 240
#define CONFIG_SYNC_RETRY_INTERVAL_MS 1000

bool esp_now_ready = false;
std::atomic<bool> pairing_active{false};
std::atomic<bool> pairing_request_queued{false};
std::atomic<bool> config_sync_pending{false};
std::atomic<bool> config_sync_ack_pending[MAX_PEERS] = {};  // true = peer has not confirmed SYNC_CONFIG
QueueHandle_t esp_now_receive_queue = nullptr;              // MAC addresses from INVITE
QueueHandle_t esp_now_config_sync_queue = nullptr;          // latest received SYNC_CONFIG

enum class EspNowMessageType : uint8_t { TURN_ON_REQ, INVITE, SYNC_CONFIG, SYNC_CONFIG_ACK };

struct EspNowMessage
{
  EspNowMessageType type;
};

struct EspNowConfigMessage
{
  EspNowMessageType type;
  uint8_t max_bright;
  uint8_t turn_on_delay_ms;
  uint8_t turn_off_delay_ms;
  uint16_t max_enable_s;
};

static_assert(sizeof(EspNowConfigMessage) == 6, "Unexpected ESP-NOW config message size");

bool config_ack_waiting()
{
  for (size_t i = 0; i < peer_count; ++i)
    if (config_sync_ack_pending[i])
      return true;
  return false;
}

void send_esp_now(const uint8_t *mac, EspNowMessageType type)
{
  // nullptr means all paired peers, so it needs at least one.
  // INVITE uses broadcast_MAC and is sent regardless of peer_count.
  if (!esp_now_ready || (mac == nullptr && peer_count == 0))
    return;

  const EspNowMessage message{type};
  if (esp_now_send(mac, (const uint8_t *) &message, sizeof(message)) != ESP_OK)
    Serial.println("Failed to send ESP-NOW message.");
}

void send_esp_now_config()
{
  if (!esp_now_ready)
    return;

  const EspNowConfigMessage message{
    EspNowMessageType::SYNC_CONFIG, config_max_bright, config_turn_on_delay_ms,
    config_turn_off_delay_ms, config_max_enable_s
  };
  for (size_t i = 0; i < peer_count; ++i)
    if (config_sync_ack_pending[i] &&
        esp_now_send(peer_macs[i], (const uint8_t *) &message, sizeof(message)) != ESP_OK)
      Serial.println("Failed to send ESP-NOW config.");
}

bool add_esp_now_peer(const uint8_t *mac)
{
  if (esp_now_is_peer_exist(mac))
    return true;

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.ifidx = WIFI_IF_STA;
  return esp_now_add_peer(&peer) == ESP_OK;
}

void on_data_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
  if (len < 1)
    return;

  switch (static_cast<EspNowMessageType>(data[0]))
  {
    case EspNowMessageType::TURN_ON_REQ:
      if (len == sizeof(EspNowMessage) && esp_now_is_peer_exist(info->src_addr))
        req_turn_on_led = true;
      break;
    case EspNowMessageType::INVITE:
      if (len == sizeof(EspNowMessage) && pairing_active)
        xQueueSend(esp_now_receive_queue, info->src_addr, 0);
      break;
    case EspNowMessageType::SYNC_CONFIG:
      // Saving to LittleFS is too slow for this callback; received_config_task() does it.
      if (len == sizeof(EspNowConfigMessage) && esp_now_is_peer_exist(info->src_addr))
      {
        xQueueOverwrite(esp_now_config_sync_queue, data);
        send_esp_now(info->src_addr, EspNowMessageType::SYNC_CONFIG_ACK);
      }
      break;
    case EspNowMessageType::SYNC_CONFIG_ACK:
      if (len == sizeof(EspNowMessage))
        for (size_t i = 0; i < peer_count; ++i)
          if (memcmp(peer_macs[i], info->src_addr, 6) == 0)
            config_sync_ack_pending[i] = false;
      break;
  }
}

// Saves received SYNC_CONFIG and resends own SYNC_CONFIG every second until all peers ACK
// or CONFIG_SYNC_RETRY_TIMEOUT_S passes.
void received_config_task(void *)
{
  Timer sync_retry_timer;  // the task starts right after the first SYNC_CONFIG is sent
  EspNowConfigMessage message;
  for (;;)
  {
    const TickType_t wait = config_ack_waiting()
                              ? pdMS_TO_TICKS(CONFIG_SYNC_RETRY_INTERVAL_MS) : portMAX_DELAY;
    if (xQueueReceive(esp_now_config_sync_queue, &message, wait) != pdTRUE)
    {
      if (sync_retry_timer.read_ms() < SEC_TO_MS(CONFIG_SYNC_RETRY_TIMEOUT_S))
        send_esp_now_config();
      else
      {
        for (size_t i = 0; i < peer_count; ++i)
          config_sync_ack_pending[i] = false;
        Serial.println("ESP-NOW config sync timeout.");
      }
      continue;
    }

    if (message.max_bright == 0 || message.turn_on_delay_ms == 0 ||
        message.turn_off_delay_ms == 0 || message.max_enable_s == 0 ||
        message.max_enable_s > MAX_CONFIG_ENABLE_S)
      Serial.println("Received invalid ESP-NOW config.");
    else if (!config_ready.load() ||
             !save_config(message.max_enable_s, message.max_bright,
                          message.turn_on_delay_ms, message.turn_off_delay_ms))
      Serial.println("Failed to save received ESP-NOW config.");
  }
}

void process_invites()
{
  uint8_t mac[6];
  while (peer_count < MAX_PEERS &&
         xQueueReceive(esp_now_receive_queue, mac, 0) == pdTRUE)
  {
    if (!is_valid_peer_mac(mac) || peer_exists(mac) || !add_esp_now_peer(mac))
      continue;

    memcpy(peer_macs[peer_count++], mac, 6);
    Serial.printf("Found %s.\n", format_mac_address(mac).c_str());
  }
}

void save_new_peers(const size_t old_count)
{
  if (peer_count == old_count)
    return;

  if (config_ready.load() &&
      save_config(config_max_enable_s, config_max_bright,
                  config_turn_on_delay_ms, config_turn_off_delay_ms))
    return;

  while (peer_count > old_count)
    esp_now_del_peer(peer_macs[--peer_count]);
  Serial.println("Failed to save new peers; pairing rolled back.");
}

void run_pairing()
{
  // Broadcast peer exists only while pairing, so a nullptr send reaches paired devices only.
  if (!add_esp_now_peer(broadcast_MAC))
  {
    Serial.println("Failed to add broadcast peer; pairing skipped.");
    return;
  }

  const size_t old_count = peer_count;
  Timer pairing_timer;
  pairing_active = true;

  while (peer_count < MAX_PEERS && pairing_timer.read_ms() < SEC_TO_MS(PAIRING_WINDOW_TIMEOUT_S))
  {
    send_esp_now(broadcast_MAC, EspNowMessageType::INVITE);
    delay(INVITE_RETRY_INTERVAL_MS);
    process_invites();
  }

  pairing_active = false;
  esp_now_del_peer(broadcast_MAC);
  save_new_peers(old_count);
}

bool init_esp_now()
{
  if (esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE) != ESP_OK)
    Serial.println("Could not set ESP-NOW channel 6.");

  esp_now_receive_queue = xQueueCreate(MAX_PEERS * 2, 6);
  esp_now_config_sync_queue = xQueueCreate(1, sizeof(EspNowConfigMessage));
  if (esp_now_receive_queue == nullptr || esp_now_config_sync_queue == nullptr ||
      esp_now_init() != ESP_OK ||
      esp_now_register_recv_cb(on_data_recv) != ESP_OK)
    return false;

  for (size_t i = 0; i < peer_count; ++i)
    if (!add_esp_now_peer(peer_macs[i]))
      return false;

  esp_now_ready = true;
  if (peer_count == 0 || pairing_request_queued.exchange(false))
    run_pairing();
  if (config_sync_pending.exchange(false))
  {
    for (size_t i = 0; i < peer_count; ++i)
      config_sync_ack_pending[i] = true;
    send_esp_now_config();
  }
  // Created after config_sync_ack_pending is set, so the task starts with the right wait time.
  return xTaskCreate(received_config_task, "received_config", 4096, nullptr, 0,
                     nullptr) == pdPASS;
}

bool pairing_request_pending()
{
  return pairing_request_queued.load();
}

bool request_pairing_window()
{
  return peer_count < MAX_PEERS && !pairing_request_queued.exchange(true);
}

#endif
