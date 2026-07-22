#include <string.h>

#include "esp_event.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

#include "sdkconfig.h"

static const char *TAG = "he_softap";

#if CONFIG_HE_AP_BAND_5G
#if CONFIG_HE_AP_CHANNEL_5G_36
#define HE_AP_CHANNEL 36
#elif CONFIG_HE_AP_CHANNEL_5G_40
#define HE_AP_CHANNEL 40
#elif CONFIG_HE_AP_CHANNEL_5G_44
#define HE_AP_CHANNEL 44
#else
#define HE_AP_CHANNEL 48
#endif
#define HE_AP_BAND_NAME "5 GHz"
#define HE_AP_BAND_MODE WIFI_BAND_MODE_5G_ONLY
#define HE_AP_PROTOCOLS                                                       \
    (WIFI_PROTOCOL_11A | WIFI_PROTOCOL_11N | WIFI_PROTOCOL_11AC |            \
     WIFI_PROTOCOL_11AX)
#else
#define HE_AP_CHANNEL CONFIG_HE_AP_CHANNEL_2G
#define HE_AP_BAND_NAME "2.4 GHz"
#define HE_AP_BAND_MODE WIFI_BAND_MODE_2G_ONLY
#define HE_AP_PROTOCOLS                                                       \
    (WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N |             \
     WIFI_PROTOCOL_11AX)
#endif

_Static_assert(sizeof(CONFIG_HE_AP_SSID) - 1 <= 32,
               "HE SoftAP SSID must be at most 32 bytes");
_Static_assert(sizeof(CONFIG_HE_AP_PASSWORD) - 1 <= 63,
               "HE SoftAP password must be at most 63 bytes");

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    (void)arg;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STACONNECTED) {
        const wifi_event_ap_staconnected_t *event = event_data;
        ESP_LOGI(TAG, "station " MACSTR " joined, AID=%d",
                 MAC2STR(event->mac), event->aid);
    } else if (event_base == WIFI_EVENT &&
               event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        const wifi_event_ap_stadisconnected_t *event = event_data;
        ESP_LOGI(TAG, "station " MACSTR " left, AID=%d, reason=%d",
                 MAC2STR(event->mac), event->aid, event->reason);
    } else if (event_base == IP_EVENT &&
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
               event_id == IP_EVENT_ASSIGNED_IP_TO_CLIENT) {
        const ip_event_assigned_ip_to_client_t *event = event_data;
#else
               event_id == IP_EVENT_AP_STAIPASSIGNED) {
        const ip_event_ap_staipassigned_t *event = event_data;
#endif
        ESP_LOGI(TAG, "DHCP assigned " IPSTR " to " MACSTR,
                 IP2STR(&event->ip), MAC2STR(event->mac));
    }
}

static void nvs_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static void wifi_init_he_softap(void)
{
    const size_t password_length = strlen(CONFIG_HE_AP_PASSWORD);
    if (password_length != 0 && password_length < 8) {
        ESP_LOGE(TAG, "Wi-Fi password must be empty or at least 8 characters");
        abort();
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_t *ap_netif = esp_netif_create_default_wifi_ap();
    assert(ap_netif != NULL);

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    /* Ignore stale persisted channels; the complete AP config is applied below. */
    init_config.nvs_enable = false;
    ESP_ERROR_CHECK(esp_wifi_init(&init_config));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
        IP_EVENT, IP_EVENT_ASSIGNED_IP_TO_CLIENT,
#else
        IP_EVENT, IP_EVENT_AP_STAIPASSIGNED,
#endif
        &wifi_event_handler, NULL, NULL));

    wifi_config_t ap_config = {
        .ap = {
            .ssid = CONFIG_HE_AP_SSID,
            .ssid_len = sizeof(CONFIG_HE_AP_SSID) - 1,
            .channel = HE_AP_CHANNEL,
            .password = CONFIG_HE_AP_PASSWORD,
            .max_connection = CONFIG_HE_AP_MAX_CONNECTIONS,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .required = false,
            },
        },
    };

    if (password_length == 0) {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_start());

    /*
     * HE20 on the selected band. Keeping the legacy protocols in the bitmap
     * lets non-HE stations connect while HE-capable stations negotiate 11ax.
     * 40 MHz operation makes the radio fall back from HE to HT on ESP32-C5.
     * esp_wifi_set_band_mode() requires a started Wi-Fi driver on ESP-IDF 6.
     * Set the band before applying the AP channel (for example, channel 36).
     */
    ESP_ERROR_CHECK(esp_wifi_set_band_mode(HE_AP_BAND_MODE));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_ERROR_CHECK(esp_wifi_set_protocol(WIFI_IF_AP, HE_AP_PROTOCOLS));
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
    ESP_ERROR_CHECK(esp_wifi_set_bandwidth(WIFI_IF_AP, WIFI_BW20));
#else
    ESP_ERROR_CHECK(esp_wifi_set_bandwidth(WIFI_IF_AP, WIFI_BW_HT20));
#endif

    uint8_t protocols = 0;
    ESP_ERROR_CHECK(esp_wifi_get_protocol(WIFI_IF_AP, &protocols));
    ESP_LOGI(TAG,
             "HE SoftAP started: SSID=%s band=%s channel=%d IP=192.168.4.1 "
             "protocols=0x%02x (11ax=%s)",
             CONFIG_HE_AP_SSID, HE_AP_BAND_NAME, HE_AP_CHANNEL, protocols,
             (protocols & WIFI_PROTOCOL_11AX) ? "enabled" : "disabled");
}

void app_main(void)
{
    nvs_init();
    wifi_init_he_softap();
}
