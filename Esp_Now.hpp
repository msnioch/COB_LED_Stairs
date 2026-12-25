#ifndef ESP_NOW
#define ESP_NOW
#include <esp_wifi.h>
#include <esp_now.h>

esp_now_peer_info_t peerInfo;
bool req_turn_on_led = false;

enum class EspNowMessageType : uint8_t
{
  TURN_ON_REQ,
  INVITE,
  ACK
};

struct EspNowMessage
{
  EspNowMessageType type;
};

EspNowMessage outgoing_message{};

// ESP-NOW callback when data is sent
void on_data_sent(const uint8_t *mac_addr, esp_now_send_status_t status)
{
  if (status == ESP_NOW_SEND_SUCCESS)
  {
    Printf("Send success")
    return;
  }
  Serial.println("Delivery fail!");
}

// ESP-NOW callback when data is received
void on_data_recv(const esp_now_recv_info_t *info, const uint8_t *ext_data, int len)
{
  if (ext_data == nullptr || len != sizeof(EspNowMessage))
  {
    Serial.printf("Invalid ESP-NOW message length: %d.\n", len);
    return;
  }

  EspNowMessage message;
  memcpy(&message, ext_data, sizeof(message));
  switch (message.type)
  {
    case EspNowMessageType::TURN_ON_REQ:
      req_turn_on_led = true;
      break;
    case EspNowMessageType::INVITE:
      break;
    default:
      Serial.println("Invalid ESP-NOW message type");
      return;
  }
}

void init_esp_now()
{
  if (send_MAC == nullptr)
  {
    Serial.println("Cannot initialize ESP-NOW: recipient MAC unavailable in configuration.");
    return;
  }
  // WiFi channel (1 - 14) must be same as at server and client side
  // Channels 1, 6 and 11 have no interference
  esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE);

  // Init ESP-NOW communication protocol
  if (esp_now_init() != ESP_OK)
  {
    Serial.println("Error initializing ESP-NOW!");
    send_MAC = nullptr;
    return;
  }

  // Add peer address to ESP-NOW
  memcpy(peerInfo.peer_addr, send_MAC, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK)
  {
    Serial.println("Failed to add peer");
    send_MAC = nullptr;
    return;
  }

  // Callback will be calling every time after data send
  // esp_now_register_send_cb(on_data_sent);
  // Callback will be calling every time after data is received
  const esp_err_t callback_error = esp_now_register_recv_cb(on_data_recv);
  if (callback_error != ESP_OK)
  {
    Serial.printf("Failed to register ESP-NOW receive callback: %d.\n", callback_error);
    send_MAC = nullptr;
    return;
  }

  Serial.printf("ESP-NOW initialized, send mac: %02x:%02x:%02x:%02x:%02x:%02x\n",
    send_MAC[0], send_MAC[1], send_MAC[2], send_MAC[3], send_MAC[4], send_MAC[5]);
}

#endif ESP_NOW
