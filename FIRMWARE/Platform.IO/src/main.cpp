#include <Arduino.h>

#include "config.h"
#include "events.h"
#include "wifi_manager.h"
#include "security_manager.h"
#include "rfid.h"
#include "camera.h"
#include "lock.h"
#include "alarm.h"
#include "firebase.h"
#include "ota.h"
#include "net_log.h"
#include "eventlogger.h"
#include "offlinequeue.h"
#include "systemstate.h"
#include "tasks.h"
#include "cards.h"
#include "photo_heap_probe.h"

#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_ota_ops.h"

// Delay rollback cancellation until runtime tasks stay healthy for 10 seconds.
extern "C" bool verifyRollbackLater()
{
    return true;
}

namespace {
const char* resetReasonName(esp_reset_reason_t reason)
{
    switch (reason)
    {
        case ESP_RST_POWERON:   return "POWERON";
        case ESP_RST_EXT:       return "EXT";
        case ESP_RST_SW:        return "SW";
        case ESP_RST_PANIC:     return "PANIC";
        case ESP_RST_INT_WDT:   return "INT_WDT";
        case ESP_RST_TASK_WDT:  return "TASK_WDT";
        case ESP_RST_WDT:       return "WDT";
        case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
        case ESP_RST_BROWNOUT:  return "BROWNOUT";
        case ESP_RST_SDIO:      return "SDIO";
        default:                return "UNKNOWN";
    }
}
} // namespace


// ══════════════════════════════════════════════
//  SETUP
// ══════════════════════════════════════════════
void setup()
{
    // Q1 kapalı: sensör, NVS ve ağ başlatmalarından önce actuator güvenli durumda.
    initLock();
    Serial.begin(115200);
    delay(2000);
    Serial.println("\n========================================");
    Serial.println("[SETUP] Akilli Guvenlik Kasasi basliyor");
    Serial.println("========================================");
    const esp_reset_reason_t reason = esp_reset_reason();
    const char* reasonName = resetReasonName(reason);
    setResetReasonName(reasonName);
    Serial.printf("[SETUP] Reset nedeni: %s (%d)\n", reasonName, static_cast<int>(reason));

    #if SIMULATION_MODE
    Serial.println("[SETUP] SIMULASYON MODU");
    #endif
    #if RFID_MOCK
    Serial.println("[SETUP] RFID MOCK - Komut: RFID:AABBCCDD");
    #endif

    // ── Donanım ──────────────────────────────
    initLogger();
    initOfflineQueue();
    initCards();
    initRFID();
    initCamera();
    initAlarm();

    // ── Ağ (WiFi + NTP) ──────────────────────
    wifiInit();

    // ── Bulut ────────────────────────────────
    startPhotoHeapProbe();
    initFirebase();
    initOTA();
    initNetLog();

    // ── Güvenlik state makinesi ───────────────
    securityInit();
    setState(STATE_IDLE);

    // ── WDT: 30 sn (SSL 8 sn + işlem payı) ──
    esp_task_wdt_init(30, true);
    esp_task_wdt_add(NULL);

    if (eventQueue == NULL)
    {
        Serial.println("[SETUP] eventQueue NULL! Guvenli reset.");
        lockSafe();
        esp_restart();
    }

    // ── Task'lar ─────────────────────────────
    startRuntimeTasks();

    Serial.println("[SETUP] SMART SAFE READY\n");
}


// ══════════════════════════════════════════════
//  LOOP
// ══════════════════════════════════════════════
void loop()
{
    esp_task_wdt_reset();
#if defined(PHOTO_HEAP_PROBE) && PHOTO_HEAP_PROBE
    // Accept the complete command only, without allocating a String in the test loop.
    constexpr char kPhotoCommand[] = "PHOTO_TEST";
    constexpr size_t kCommandLength = sizeof(kPhotoCommand) - 1;
    static size_t matched = 0;
    for (size_t i = 0; i < sizeof(kPhotoCommand) && Serial.available() > 0; ++i)
    {
        const int byte = Serial.read();
        if (byte == '\n' || byte == '\r')
        {
            if (matched == kCommandLength) queuePhotoHeapTest();
            matched = 0;
        }
        else if (matched < kCommandLength && byte == kPhotoCommand[matched])
        {
            ++matched;
        }
        else
        {
            matched = sizeof(kPhotoCommand);
        }
    }
#endif
    vTaskDelay(pdMS_TO_TICKS(1000));
}
