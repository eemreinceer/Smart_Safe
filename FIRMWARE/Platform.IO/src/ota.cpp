#include <ArduinoOTA.h>
#include "config.h"
#include "lock.h"
#include "net_log.h"
#include "wifi_manager.h"
#include "esp_task_wdt.h"
#include <ctype.h>

static bool otaConfigured = false;
static bool otaReady = false;
static volatile bool otaUpdating = false;

bool otaIsUpdating()
{
    return otaUpdating;
}

void initOTA()
{
    if (strlen(OTA_PASSWORD_HASH) != 32)
    {
        Serial.println("[OTA] Gecerli password hash yok; OTA fail-closed devre disi.");
        return;
    }
    for (size_t i = 0; i < 32; ++i)
    {
        if (!isxdigit(static_cast<unsigned char>(OTA_PASSWORD_HASH[i])))
        {
            Serial.println("[OTA] Hash hex olmali; OTA devre disi.");
            return;
        }
    }

    ArduinoOTA.setHostname("smart-safe");
    ArduinoOTA.setPasswordHash(OTA_PASSWORD_HASH);
    ArduinoOTA.setTimeout(10000);

    ArduinoOTA.onStart([]() {
        otaUpdating = true;
        inhibitUnlocks();
        pauseNetLog(true);
        Serial.println("OTA Start");
    });

    ArduinoOTA.onEnd([]() {
        otaUpdating = false;
        pauseNetLog(false);
        Serial.println("OTA End");
    });
    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("[OTA] Hata: %u\n", static_cast<unsigned>(error));
        pauseNetLog(false);
        if (!otaUpdating) return;
        otaUpdating = false;
        lockSafe();
        // OTA callbacks can run before Update.abort() completes. Restart after handle returns.
        otaReady = false;
    });
    ArduinoOTA.onProgress([](unsigned int, unsigned int) {
        esp_task_wdt_reset();
    });
    otaConfigured = true;
}

void handleOTA()
{
    if (!otaConfigured) return;
    if (!wifiIsConnected())
    {
        if (otaReady) ArduinoOTA.end();
        otaReady = false;
        return;
    }
    if (!otaReady)
    {
        ArduinoOTA.begin();
        otaReady = true;
        Serial.println("[OTA] OTA ready");
    }
    ArduinoOTA.handle();
    if (!otaReady) ESP.restart();
}
