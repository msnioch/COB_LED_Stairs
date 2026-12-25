#ifndef ESP_NOW
#define ESP_NOW

#include <atomic>
#include <esp_wifi.h>
#include <esp_now.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

constexpr uint32_t PAIRING_WINDOW_MS = 30000;
constexpr uint32_t INVITE_INTERVAL_MS = 1000;

std::atomic<bool> req_turn_on_led{false};
bool esp_now_ready = false;
std::atomic<bool> pairing_active{false};
std::atomic<bool> pairing_request_queued{false};
QueueHandle_t esp_now_receive_queue = nullptr;  // MAC addresses from INVITE

enum class EspNowMessageType : uint8_t { TURN_ON_REQ, INVITE };

struct EspNowMessage
{
  EspNowMessageType type;
};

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
  if (len != sizeof(EspNowMessage))
    return;

  const auto type = static_cast<EspNowMessageType>(data[0]);
  if (type == EspNowMessageType::TURN_ON_REQ && esp_now_is_peer_exist(info->src_addr))
    req_turn_on_led = true;
  else if (type == EspNowMessageType::INVITE && pairing_active)
    xQueueSend(esp_now_receive_queue, info->src_addr, 0);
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
  const uint32_t started_at = millis();
  pairing_active = true;

  while (peer_count < MAX_PEERS && millis() - started_at < PAIRING_WINDOW_MS)
  {
    send_esp_now(broadcast_MAC, EspNowMessageType::INVITE);
    delay(INVITE_INTERVAL_MS);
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
  if (esp_now_receive_queue == nullptr || esp_now_init() != ESP_OK ||
      esp_now_register_recv_cb(on_data_recv) != ESP_OK)
    return false;

  for (size_t i = 0; i < peer_count; ++i)
    if (!add_esp_now_peer(peer_macs[i]))
      return false;

  esp_now_ready = true;
  if (peer_count == 0 || pairing_request_queued.exchange(false))
    run_pairing();
  return true;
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
