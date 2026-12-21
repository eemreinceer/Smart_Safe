#include "config.h"
#include "events.h"
#include "security_manager.h"
#include "rfid.h"
#include "lock.h"
#include "alarm.h"
#include "firebase.h"
#include "ota.h"
#include "offlinequeue.h"
#include "systemstate.h"
#include "wifi_manager.h"
#include "tasks.h"
#include "cards.h"

#include <Arduino.h>
#include <cstring>
#include "esp_task_wdt.h"

namespace
{
void taskRFID(void*)
{
    esp_task_wdt_add(NULL);
    while (true)
    {
        SafeEvent event{};
        char cardInfo[sizeof(event.id)]{};
        const int cardID = readRFID(cardInfo, sizeof(cardInfo), event.rfidFieldSession);
        event.queuedAt = millis();

        if (cardID > 0)
        {
            event.type = EVENT_RFID_UID;
            snprintf(event.id, sizeof(event.id), "%s", cardInfo);
            if (xQueueSend(eventQueue, &event, pdMS_TO_TICKS(100)) != pdTRUE)
                Serial.println("[RFID] Security queue dolu; kart reddedildi");
        }
        else if (cardID == -2)
        {
            event.type = EVENT_UNAUTHORIZED;
            snprintf(event.id, sizeof(event.id), "%s",
                     cardInfo[0] != '\0' ? cardInfo : "UNKNOWN");
            if (xQueueSend(eventQueue, &event, pdMS_TO_TICKS(100)) != pdTRUE)
                Serial.println("[RFID] Security queue dolu; yetkisiz olay kuyruga eklenemedi");
        }

        vTaskDelay(pdMS_TO_TICKS(150));
        esp_task_wdt_reset();
    }
}

void taskSecurity(void*)
{
    esp_task_wdt_add(NULL);
    SafeEvent event{};

    while (true)
    {
        if (xQueueReceive(eventQueue, &event, pdMS_TO_TICKS(8000)) == pdTRUE)
            securityHandleEvent(event);

        esp_task_wdt_reset();
    }
}

void taskCloud(void*)
{
    esp_task_wdt_add(NULL);
    constexpr uint32_t kHeartbeatMs = 30000;
    constexpr uint32_t kCommandPollMs = 5000;
    constexpr uint32_t kLearnPollMs = 1000;
    constexpr uint32_t kLearnRetryMs = 5000;
    uint32_t learnPollDelay = kLearnPollMs;
    uint32_t lastLearnPollAt = millis() - kLearnPollMs;
    uint64_t lastPublishedLearnId = 0;
    uint32_t lastPublishedAt = millis() - kHeartbeatMs;
    uint32_t lastPollAt = millis() - kCommandPollMs;
    bool lastPublishedLockState = true;
    SystemState lastPublishedSecurityState = STATE_IDLE;
    bool wasConnected = false;
    constexpr uint32_t kCardSyncMs = 20000;
    constexpr uint32_t kLearnPublishRetryMs = 2000;
    uint32_t lastCardSyncAt = millis() - kCardSyncMs;
    uint32_t lastLearnPublishAt = millis() - kLearnPublishRetryMs;

    while (true)
    {
        const bool connected = wifiIsConnected();
        if (connected && !wasConnected)
        {
            lastPublishedAt = millis() - kHeartbeatMs;
            lastPollAt = millis() - kCommandPollMs;
            lastLearnPollAt = millis() - learnPollDelay;
        }
        wasConnected = connected;

        if (connected && firebaseIsReady() && millis() - lastLearnPollAt >= learnPollDelay)
        {
            lastLearnPollAt = millis();
            uint64_t learnId = 0;
            const bool checked = checkLearnRequest(learnId);
            learnPollDelay = checked ? kLearnPollMs : kLearnRetryMs;
            if (checked && learnId)
            {
                SafeEvent learn{};
                learn.type = EVENT_START_LEARN;
                learn.requestedAtMs = learnId;
                if (xQueueSend(eventQueue, &learn, 0) != pdTRUE)
                    Serial.println("[CLOUD] Security queue dolu; kart ogrenme reddedildi");
                // Give the security task a chance to enter learn mode before the next REST call.
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
            esp_task_wdt_reset();
        }

        const bool lockState = isSafeLocked();
        const auto state = getState();
        const auto securityState = state == STATE_ALARM || state == STATE_LOCKDOWN ? state : STATE_IDLE;
        const uint64_t activeLearnId = cardsActiveLearnRequest();
        const bool changed = lockState != lastPublishedLockState ||
            securityState != lastPublishedSecurityState || activeLearnId != lastPublishedLearnId;
        const uint32_t sincePublish = millis() - lastPublishedAt;
        if (connected && firebaseIsReady() &&
            (sincePublish >= kHeartbeatMs || (changed && sincePublish >= 1000)))
        {
            lastPublishedAt = millis();
            if (updateDeviceStatus(activeLearnId))
            {
                lastPublishedLearnId = activeLearnId;
                lastPublishedLockState = lockState;
                lastPublishedSecurityState = securityState;
            }
        }
        esp_task_wdt_reset();

        if (connected && millis() - lastPollAt >= kCommandPollMs)
        {
            lastPollAt = millis();
            if (!firebaseIsReady() && firebaseIsConfigured())
                initFirebase();
            esp_task_wdt_reset();

            bool alarmTrigger = false;
            const bool alarmChecked = checkRemoteCommands(alarmTrigger);
            if (alarmChecked && alarmTrigger)
            {
                Serial.println("[CLOUD] Uzaktan alarm!");
                SafeEvent event{};
                event.type = EVENT_REMOTE_ALARM;
                if (xQueueSend(eventQueue, &event, 0) != pdTRUE)
                    Serial.println("[CLOUD] Security queue dolu; alarm reddedildi");
            }
            else if (alarmChecked)
            {
                esp_task_wdt_reset();
                SafeEvent event{};
                if (claimRemoteUnlock(event.requestedAtMs))
                {
                    event.type = EVENT_REMOTE_UNLOCK;
                    event.queuedAt = millis();
                    if (xQueueSend(eventQueue, &event, 0) != pdTRUE)
                        Serial.println("[CLOUD] Security queue dolu; uzaktan acma reddedildi");
                }
            }
        }

        // Admin panelindeki kart listesini periyodik senkronize et.
        if (connected && firebaseIsReady() && millis() - lastCardSyncAt >= kCardSyncMs)
        {
            lastCardSyncAt = millis();
            if (!syncManagedCards()) Serial.println("[CLOUD] Kart listesi senkronize edilemedi");
            esp_task_wdt_reset();
        }

        // Yakalanan kartı panele ilet (başarısızsa tekrar dene).
        char learnedUid[kCardUidMax];
        uint64_t learnedRequestId = 0;
        if (connected && firebaseIsReady() && cardsPeekLearned(learnedUid, sizeof(learnedUid), learnedRequestId) &&
            millis() - lastLearnPublishAt >= kLearnPublishRetryMs)
        {
            lastLearnPublishAt = millis();
            if (publishLearnedCard(learnedUid, learnedRequestId)) cardsClearLearned(learnedRequestId);
            esp_task_wdt_reset();
        }

        vTaskDelay(pdMS_TO_TICKS(100));
        esp_task_wdt_reset();
    }
}

void taskAudit(void*)
{
    esp_task_wdt_add(NULL);
    constexpr uint32_t kSyncIntervalMs = 5000;
    uint32_t lastSyncAt = millis() - kSyncIntervalMs;
    while (true)
    {
        securityProcessAudit();
        esp_task_wdt_reset();
        if (wifiIsConnected() && firebaseIsReady() && millis() - lastSyncAt >= kSyncIntervalMs)
        {
            lastSyncAt = millis();
            trySyncOfflineLogs();
            esp_task_wdt_reset();
        }
    }
}

void taskOTA(void*)
{
    esp_task_wdt_add(NULL);
    while (true)
    {
        handleOTA();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void taskWifi(void*)
{
    esp_task_wdt_add(NULL);
    while (true)
    {
        wifiReconnect();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void taskSystem(void*)
{
    esp_task_wdt_add(NULL);
    unsigned long lastReportAt = 0;
    while (true)
    {
        securityCheckExpiry();
        serviceLock();

        if (millis() - lastReportAt >= 5000)
        {
            lastReportAt = millis();
            Serial.printf("[SYS] Heap: %u | State: %s | WiFi: %s\n",
                          ESP.getFreeHeap(), getStateName(getState()),
                          wifiIsConnected() ? "OK" : "DOWN");

            const unsigned long remaining = securityGetLockRemainingMs();
            if (remaining > 0)
                Serial.printf("[SYS] Lockdown: %lu ms kaldi\n", remaining);
        }

        vTaskDelay(pdMS_TO_TICKS(50));
        esp_task_wdt_reset();
    }
}
} // namespace

void startRuntimeTasks()
{
    bool tasksOk = true;
    tasksOk = xTaskCreatePinnedToCore(taskRFID, "rfid", 4096, NULL, 2, NULL, 1) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskSecurity, "security", 8192, NULL, 2, NULL, 1) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskAudit, "audit", 12288, NULL, 1, NULL, 1) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskCloud, "cloud", 12288, NULL, 1, NULL, 0) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskOTA, "ota", 8192, NULL, 1, NULL, 0) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskWifi, "wifi", 4096, NULL, 1, NULL, 0) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskSystem, "system", 4096, NULL, 1, NULL, 0) == pdPASS && tasksOk;

    if (!tasksOk)
    {
        lockSafe();
        Serial.println("[TASKS] Gorev olusturma basarisiz; safe state ve reset.");
        esp_restart();
    }
}
