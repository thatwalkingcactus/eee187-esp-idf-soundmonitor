#include "esp_http_server.h"

#include <string.h>

#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"

#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include <stddef.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_err.h"

#define SAMPLE_RATE       16000
#define SAMPLES_PER_READ  512

#define I2S_BCLK          GPIO_NUM_26
#define I2S_WS            GPIO_NUM_25
#define I2S_DIN           GPIO_NUM_33

static const char *TAG = "SOUND_MONITOR";

static i2s_chan_handle_t rx_handle = NULL;
static float latest_rms = 0.0f;
static float latest_dbfs = -120.0f;

static portMUX_TYPE sensor_mux = portMUX_INITIALIZER_UNLOCKED;

static void microphone_init(void)
{
    // Create an I2S receive channel
    i2s_chan_config_t chan_cfg =
        I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);

    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, NULL, &rx_handle));

    // Configure I2S clock, slots, and GPIO pins
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),

        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_32BIT,
            I2S_SLOT_MODE_STEREO
        ),

        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK,
            .ws = I2S_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = I2S_DIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };

    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle, &std_cfg));

    ESP_ERROR_CHECK(i2s_channel_enable(rx_handle));

    ESP_LOGI(TAG, "INMP441 microphone initialized.");
}

static void microphone_task(void *arg)
{
    static int32_t audio_buffer[SAMPLES_PER_READ * 2];

    while (1) {
        size_t bytes_read = 0;

        esp_err_t result = i2s_channel_read(
            rx_handle,
            audio_buffer,
            sizeof(audio_buffer),
            &bytes_read,
            1000
        );

        if (result != ESP_OK || bytes_read < 8) {
            ESP_LOGW(TAG, "Unable to read microphone data.");
            continue;
        }

        // Each frame contains two 32-bit slots:
        // left channel followed by right channel.
        size_t frames = bytes_read / (sizeof(int32_t) * 2);

        double sum = 0.0;
        double sum_squares = 0.0;

        for (size_t i = 0; i < frames; i++) {
            // L/R is connected to GND, selecting the left channel.
            // INMP441 audio is 24-bit data in a 32-bit slot.
            int32_t sample = audio_buffer[i * 2] / 256;

            double value = (double)sample;

            sum += value;
            sum_squares += value * value;
        }

        if (frames == 0) {
            continue;
        }

        // Remove DC offset before calculating RMS.
        double mean = sum / frames;
        double variance = (sum_squares / frames) - (mean * mean);

        if (variance < 0.0) {
            variance = 0.0;
        }

        double rms = sqrt(variance);

        // Normalize against the maximum positive 24-bit value.
        double normalized_rms = rms / 8388608.0;

        double dbfs;

        if (normalized_rms > 0.000001) {
            dbfs = 20.0 * log10(normalized_rms);
        } else {
            dbfs = -120.0;
        }

        ESP_LOGI(
            TAG,
            "RMS: %.0f | Sound Level: %.2f dBFS",
            rms,
            dbfs
        );

        portENTER_CRITICAL(&sensor_mux);
        latest_rms = (float)rms;
        latest_dbfs = (float)dbfs;
        portEXIT_CRITICAL(&sensor_mux);

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

static void wifi_init_softap(void)
{
    // Initialize network interface
    ESP_ERROR_CHECK(esp_netif_init());

    // Create the default event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Create the Wi-Fi access point interface
    esp_netif_create_default_wifi_ap();

    // Initialize Wi-Fi driver
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // Configure access point
    wifi_config_t wifi_config = {
        .ap = {
            .ssid = "SOUND-MONITOR",
            .ssid_len = strlen("SOUND-MONITOR"),
            .password = "sound12345",
            .channel = 1,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .required = false
            }
        }
    };

    // Set Wi-Fi to Access Point mode
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));

    // Apply Wi-Fi configuration
    ESP_ERROR_CHECK(
        esp_wifi_set_config(WIFI_IF_AP, &wifi_config)
    );

    // Start Wi-Fi
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi Access Point started!");
    ESP_LOGI(TAG, "SSID: SOUND-MONITOR");
    ESP_LOGI(TAG, "Password: sound12345");
    ESP_LOGI(TAG, "IP Address: 192.168.4.1");
}

static esp_err_t sensor_handler(httpd_req_t *req)
{
    float rms;
    float dbfs;

    portENTER_CRITICAL(&sensor_mux);
    rms = latest_rms;
    dbfs = latest_dbfs;
    portEXIT_CRITICAL(&sensor_mux);

    char response[128];

    snprintf(
        response,
        sizeof(response),
        "{\"rms\":%.0f,\"dbfs\":%.2f}",
        rms,
        dbfs
    );

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    return httpd_resp_sendstr(req, response);
}

static esp_err_t dashboard_handler(httpd_req_t *req)
{
    const char *html =
        "<!DOCTYPE html>"
        "<html>"
        "<head>"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>"
        "<title>Sound Monitor</title>"
        "<style>"
        "body{font-family:Arial;text-align:center;background:#101827;color:white;padding:30px;}"
        ".card{background:#1e293b;padding:25px;margin:20px auto;border-radius:15px;max-width:400px;}"
        ".value{font-size:42px;font-weight:bold;color:#38bdf8;}"
        ".label{color:#cbd5e1;font-size:18px;}"
        "</style>"
        "</head>"
        "<body>"
        "<h1>ESP32 Sound Monitor</h1>"
        "<div class='card'>"
        "<div class='label'>Sound Level</div>"
        "<div class='value' id='dbfs'>-- dBFS</div>"
        "</div>"
        "<div class='card'>"
        "<div class='label'>RMS Value</div>"
        "<div class='value' id='rms'>--</div>"
        "</div>"
        "<p id='status'>Connecting to ESP32...</p>"
        "<script>"
        "async function updateData(){"
        "try{"
        "const response=await fetch('/sensor');"
        "const data=await response.json();"
        "document.getElementById('dbfs').textContent=data.dbfs+' dBFS';"
        "document.getElementById('rms').textContent=data.rms;"
        "document.getElementById('status').textContent='Connected - Live Monitoring';"
        "}catch(error){"
        "document.getElementById('status').textContent='Waiting for ESP32...';"
        "}"
        "}"
        "updateData();"
        "setInterval(updateData,500);"
        "</script>"
        "</body>"
        "</html>";

    httpd_resp_set_type(req, "text/html");

    return httpd_resp_sendstr(req, html);
}

static void start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    httpd_handle_t server = NULL;

    ESP_ERROR_CHECK(httpd_start(&server, &config));

    static const httpd_uri_t dashboard_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = dashboard_handler,
        .user_ctx = NULL
    };

    static const httpd_uri_t sensor_uri = {
        .uri = "/sensor",
        .method = HTTP_GET,
        .handler = sensor_handler,
        .user_ctx = NULL
    };

    ESP_ERROR_CHECK(
        httpd_register_uri_handler(server, &dashboard_uri)
    );

    ESP_ERROR_CHECK(
        httpd_register_uri_handler(server, &sensor_uri)
    );

    ESP_LOGI(TAG, "Web server started!");
    ESP_LOGI(TAG, "Dashboard: http://192.168.4.1");
}

void app_main(void)
{

    ESP_LOGI(TAG, "Starting Wi-Fi Sound Monitoring System...");

    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {

        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    ESP_ERROR_CHECK(ret);
    
    wifi_init_softap();
    start_webserver();
    microphone_init();

    xTaskCreate(
        microphone_task,
        "microphone_task",
        8192,
        NULL,
        5,
        NULL
    );
}
