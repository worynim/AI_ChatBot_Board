#include "radio.h"

#include <string.h>

#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <nvs_flash.h>

#include "walkie_config.h"

static const char *TAG = "radio";
static const uint8_t BROADCAST_ADDR[ESP_NOW_ETH_ALEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static radio_rx_cb_t rx_cb;

static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (rx_cb) {
        rx_cb(data, len);
    }
}

static esp_err_t init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    return err;
}

esp_err_t radio_init(radio_rx_cb_t cb)
{
    rx_cb = cb;
    wifi_init_config_t wifi_cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_now_peer_info_t peer = {
        .channel = WALKIE_WIFI_CHANNEL,
        .ifidx = WIFI_IF_STA,
        .encrypt = false,
    };
    memcpy(peer.peer_addr, BROADCAST_ADDR, ESP_NOW_ETH_ALEN);

    esp_err_t err;
    if ((err = init_nvs()) != ESP_OK ||
        (err = esp_netif_init()) != ESP_OK ||
        (err = esp_event_loop_create_default()) != ESP_OK ||
        (err = esp_wifi_init(&wifi_cfg)) != ESP_OK ||
        (err = esp_wifi_set_storage(WIFI_STORAGE_RAM)) != ESP_OK ||
        (err = esp_wifi_set_mode(WIFI_MODE_STA)) != ESP_OK ||
        (err = esp_wifi_start()) != ESP_OK ||
        (err = esp_wifi_set_ps(WIFI_PS_NONE)) != ESP_OK ||  // 수신 지연 최소화
        (err = esp_wifi_set_channel(WALKIE_WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE)) != ESP_OK ||
        (err = esp_now_init()) != ESP_OK ||
        (err = esp_now_register_recv_cb(on_recv)) != ESP_OK ||
        (err = esp_now_add_peer(&peer)) != ESP_OK) {
        ESP_LOGE(TAG, "init failed: %s", esp_err_to_name(err));
        return err;
    }
    return ESP_OK;
}

esp_err_t radio_send(const uint8_t *data, size_t len)
{
    return esp_now_send(BROADCAST_ADDR, data, len);
}
