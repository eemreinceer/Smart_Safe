#include "wifi_manager.h"
#include "config.h"

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include "esp_task_wdt.h"

// ─── NTP (dahili) ────────────────────────────
static void syncNTP(bool feedWdt = false)
{
    configTime(NTP_GMT_OFFSET, NTP_DAYLIGHT, NTP_SERVER);
    Serial.print("[NTP] Senkronize ediliyor");

    struct tm ti{};
    int retry = 0;
    while (retry < 20 && !getLocalTime(&ti, 100))
    {
        Serial.print(".");
        delay(500);
        if (feedWdt) esp_task_wdt_reset();
        retry++;
    }
    Serial.println(retry < 20 ? "\n[NTP] Tamam" : "\n[NTP] Basarisiz");
}

// ─── Ortak ayarlar ───────────────────────────
static void applySettings()
{
    WiFi.setTxPower(WIFI_POWER_17dBm); // kamera + WiFi akım zirvesini azalt
    WiFi.setSleep(false);
}

// ─── İlk bağlantı (setup'ta, bloklar) ───────
void wifiInit(int maxRetries)
{
    if (WIFI_SSID[0] == '\0')
    {
        Serial.println("[WiFi] Kimlik bilgisi yok; cihaz cevrimdisi baslatiliyor.");
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    WiFi.setSleep(false);

    Serial.print("[WiFi] Baglaniyor");
    int retry = 0;
    while (WiFi.status() != WL_CONNECTED && retry < maxRetries)
    {
        delay(500);
        Serial.print(".");
        retry++;
        if (retry % 20 == 0)
            Serial.printf("\n[WiFi] status=%d\n", WiFi.status());
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        applySettings();
        Serial.println("\n[WiFi] Baglandi: " + WiFi.localIP().toString());
        syncNTP();
    }
    else
    {
        Serial.println("\n[WiFi] Baglanamadi, offline modda devam.");
    }
}

// ─── Yeniden bağlan (taskWifi'den çağrılır) ─
void wifiReconnect()
{
    if (WIFI_SSID[0] == '\0') return;
    if (WiFi.status() == WL_CONNECTED) return;

    Serial.println("[WiFi] Baglanti koptu, yeniden baglaniyor...");
    WiFi.disconnect();
    vTaskDelay(pdMS_TO_TICKS(1000));
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    int retry = 0;
    while (WiFi.status() != WL_CONNECTED && retry < 20)
    {
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_task_wdt_reset();
        retry++;
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        applySettings();
        Serial.println("[WiFi] Yeniden baglandi: " + WiFi.localIP().toString());
        syncNTP(true);
    }
    else
    {
        Serial.println("[WiFi] Yeniden baglanti basarisiz");
    }
}

bool wifiIsConnected()
{
    return WiFi.status() == WL_CONNECTED;
}
