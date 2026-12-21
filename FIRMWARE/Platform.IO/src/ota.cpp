#include <ArduinoOTA.h>
#include "config.h"
#include "ota.h"
#include "lock.h"
#include "net_log.h"
#include "wifi_manager.h"
#include "esp_task_wdt.h"
#include <ctype.h>
#include <string.h>

namespace {
constexpr uint8_t kMaxAuthFailures = 3;

bool          s_otaConfigured = false;
bool          s_otaReady      = false;
volatile bool s_otaUpdating   = false;
volatile bool s_otaArmed      = false;
uint8_t       s_authFailCount = 0;
char          s_otaHash[33]{};
} // namespace

bool otaIsUpdating()
{
    return s_otaUpdating;
}

bool otaIsModeActive()
{
    return s_otaArmed || s_otaUpdating;
}

void otaEnableMode()
{
    if (!s_otaConfigured)
    {
        Serial.println("[OTA] OTA yapilandirilmamis; mod acilmadi");
        return;
    }

    inhibitUnlocks();
    pauseNetLog(true);
    s_authFailCount = 0;
    s_otaArmed = true;
    Serial.println("[OTA] Admin OTA modu ACILDI (suresiz — kapatilana veya guncelleme bitene kadar)");
}

void otaDisableModeAndRestart()
{
    if (s_otaUpdating) return;
    Serial.println("[OTA] Admin OTA modu KAPATILDI; kilitli yeniden baslatiliyor.");
    lockSafe();
    if (s_otaReady) ArduinoOTA.end();
    s_otaReady = false;
    s_otaArmed = false;
    ESP.restart();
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
        const unsigned char ch = static_cast<unsigned char>(OTA_PASSWORD_HASH[i]);
        if (!isxdigit(ch))
        {
            Serial.println("[OTA] Hash hex olmali; OTA devre disi.");
            return;
        }
        s_otaHash[i] = static_cast<char>(tolower(ch));
    }
    s_otaHash[32] = '\0';

    ArduinoOTA.setHostname("smart-safe");
    ArduinoOTA.setPasswordHash(s_otaHash);
    ArduinoOTA.setMdnsEnabled(false);
    ArduinoOTA.setTimeout(4000);

    ArduinoOTA.onStart([]() {
        if (ArduinoOTA.getCommand() != U_FLASH)
        {
            Serial.println("[OTA] U_FLASH disi komut reddedildi; reset.");
            inhibitUnlocks();
            ESP.restart();
        }
        s_otaUpdating = true;
        inhibitUnlocks();
        pauseNetLog(true);
        Serial.println("OTA Start");
    });

    ArduinoOTA.onEnd([]() {
        // Keep otaUpdating true so no background task touches flash/TLS before reboot.
        s_otaUpdating = true;
        pauseNetLog(true);
        Serial.println("OTA End");
    });

    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("[OTA] Hata: %u\n", static_cast<unsigned>(error));
        if (error == OTA_AUTH_ERROR)
        {
            ++s_authFailCount;
            if (s_authFailCount >= kMaxAuthFailures)
            {
                Serial.println("[OTA] Cok fazla hatali parola; OTA kapatiliyor.");
                lockSafe();
                ArduinoOTA.end();
                ESP.restart();
            }
        }
        if (!s_otaUpdating) return;
        lockSafe();
        // OTA callbacks can run before Update.abort() completes. Restart after handle returns.
        s_otaReady = false;
    });

    ArduinoOTA.onProgress([](unsigned int, unsigned int) {
        esp_task_wdt_reset();
    });

    s_otaConfigured = true;
    Serial.println("[OTA] Hazir (varsayilan kapali, admin panelinden acilip kapatilir)");
}

void handleOTA()
{
    if (!s_otaConfigured || !s_otaArmed) return;

    if (!wifiIsConnected())
    {
        if (s_otaReady && !s_otaUpdating)
        {
            ArduinoOTA.end();
            s_otaReady = false;
        }
        return;
    }

    if (!s_otaReady)
    {
        ArduinoOTA.begin();
        s_otaReady = true;
        Serial.println("[OTA] OTA dinlemede (3232, U_FLASH)");
    }

    ArduinoOTA.handle();
    if (!s_otaReady)
    {
        lockSafe();
        ESP.restart();
    }
}
