#ifndef ESP_NOW
#define ESP_NOW
#include <esp_wifi.h>
#include <esp_now.h>

esp_now_peer_info_t peerInfo;
bool req_turn_on_led = false;
// peer MAC addresses
const uint8_t broadcast_MAC[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
const uint8_t GROUND_FLOOR_MAC[] = {0x48, 0x27, 0xE2, 0x46, 0xD6, 0x0C};
const uint8_t FIRST_FLOOR_MAC[] = {0xCC, 0x8D, 0xA2, 0x8D, 0x01, 0x1C};
const uint8_t *const send_MAC = device_id ? GROUND_FLOOR_MAC : FIRST_FLOOR_MAC;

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
void on_data_recv(const uint8_t *mac_addr, const uint8_t *ext_data, int16_t len)
{
  req_turn_on_led = true;
  Printf("Received from device_id: %u, len: %u", *ext_data, len)
}

void init_esp_now()
{
  // WiFi channel (1 - 14) must be same as at server and client side
  // Channels 1, 6 and 11 have no interference
  esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE);

  // Init ESP-NOW communication protocol
  if (esp_now_init() != ESP_OK)
  {
    Serial.println("Error initializing ESP-NOW!");
    return;
  }

  // Add peer address to ESP-NOW
  memcpy(peerInfo.peer_addr, send_MAC, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK)
  {
    Serial.println("Failed to add peer");
    return;
  }

  // Callback will be calling every time after data send
  // esp_now_register_send_cb(on_data_sent);
  // Callback will be calling every time after data is received
  esp_now_register_recv_cb(esp_now_recv_cb_t(on_data_recv));

  Serial.printf("ESP-NOW initialized, send mac: %02x:%02x:%02x:%02x:%02x:%02x\n",
    send_MAC[0], send_MAC[1], send_MAC[2], send_MAC[3], send_MAC[4], send_MAC[5]);
}

#endif ESP_NOW
