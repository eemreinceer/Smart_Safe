// Firmware implementation (excluded in host test)
#ifndef SMARTSAFE_HOST_TEST_TASKS_LOCK_STEP

#include "config.h"
#include "events.h"
#include "security_manager.h"
#include "rfid.h"
#include "lock.h"
#include "alarm.h"
#include "firebase.h"
#include "ota.h"
#include "net_log.h"
#include "offlinequeue.h"
#include "systemstate.h"
#include "wifi_manager.h"
#include "tasks.h"
#include "cards.h"

#include <Arduino.h>
#include <cstring>
#include "esp_task_wdt.h"
#include "esp_ota_ops.h"

namespace
{
static TaskHandle_t s_cloudTaskHandle = NULL;

void taskRFID(void*)
{
    esp_task_wdt_add(NULL);
    while (true)
    {
        if (otaIsModeActive())
        {
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_task_wdt_reset();
            continue;
        }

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
        if (otaIsModeActive())
        {
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_task_wdt_reset();
            continue;
        }

        if (xQueueReceive(eventQueue, &event, pdMS_TO_TICKS(8000)) == pdTRUE)
            securityHandleEvent(event);

        esp_task_wdt_reset();
    }
}

void taskCloud(void*)
{
    esp_task_wdt_add(NULL);
    constexpr uint32_t kHeartbeatMs = 30000;
    constexpr uint32_t kCommandPollMs = 2000;
    constexpr uint32_t kLearnPollMs = 2500;
    constexpr uint32_t kLearnRetryMs = 5000;
    constexpr uint32_t kCardSyncMs = 20000;
    constexpr uint32_t kLearnPublishRetryMs = 2000;
    uint32_t learnPollDelay = kLearnPollMs;
    uint32_t lastLearnPollAt = millis() - kLearnPollMs;
    uint64_t lastPublishedLearnId = 0;
    uint32_t lastPublishedAt = millis() - kHeartbeatMs;
    uint32_t lastPollAt = millis() - kCommandPollMs;
    bool lastPublishedLockState = true;
    SystemState lastPublishedSecurityState = STATE_IDLE;
    bool wasConnected = false;
    uint32_t lastCardSyncAt = millis() - kCardSyncMs;
    uint32_t lastLearnPublishAt = millis() - kLearnPublishRetryMs;
    uint32_t lastOtaPollAt = millis() - kCommandPollMs;

    while (true)
    {
        if (otaIsUpdating())
        {
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_task_wdt_reset();
            continue;
        }

        if (otaIsModeActive())
        {
            if (wifiIsConnected() && firebaseIsReady() && millis() - lastOtaPollAt >= kCommandPollMs)
            {
                bool otaEnabled = true;
                const bool checked = checkRemoteOtaEnabled(otaEnabled);
                lastOtaPollAt = millis();
                if (checked && !otaEnabled)
                {
                    Serial.println("[CLOUD] Admin OTA modunu kapatti; normal moda donuluyor");
                    otaDisableModeAndRestart();
                }
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_task_wdt_reset();
            continue;
        }

        const bool connected = wifiIsConnected();
        if (connected && !wasConnected)
        {
            lastPublishedAt = millis() - kHeartbeatMs;
            lastPollAt = millis() - kCommandPollMs;
            lastLearnPollAt = millis() - learnPollDelay;
        }
        wasConnected = connected;

        if (connected && !firebaseIsReady() && firebaseIsConfigured())
        {
            initFirebase();
            esp_task_wdt_reset();
        }

        const bool lockState = isSafeLocked();
        const auto state = getState();
        const auto securityState = (state == STATE_ALARM || state == STATE_LOCKDOWN || state == STATE_OPEN_WARNING)
            ? state : STATE_IDLE;
        const uint64_t activeLearnId = cardsActiveLearnRequest();
        const bool changed = lockState != lastPublishedLockState ||
            securityState != lastPublishedSecurityState || activeLearnId != lastPublishedLearnId;
        const uint32_t sincePublish = millis() - lastPublishedAt;
        if (connected && firebaseIsReady() && (changed || sincePublish >= kHeartbeatMs))
        {
            if (updateDeviceStatus(activeLearnId))
            {
                lastPublishedLearnId = activeLearnId;
                lastPublishedLockState = lockState;
                lastPublishedSecurityState = securityState;
            }
            lastPublishedAt = millis();
            esp_task_wdt_reset();
        }

        char learnedUid[kCardUidMax];
        uint64_t learnedRequestId = 0;
        if (connected && firebaseIsReady() && cardsPeekLearned(learnedUid, sizeof(learnedUid), learnedRequestId) &&
            millis() - lastLearnPublishAt >= kLearnPublishRetryMs)
        {
            if (publishLearnedCard(learnedUid, learnedRequestId)) cardsClearLearned(learnedRequestId);
            lastLearnPublishAt = millis();
            esp_task_wdt_reset();
        }

        if (securityHasPendingAudit())
        {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(25));
            esp_task_wdt_reset();
            continue;
        }

        if (connected && firebaseIsReady() && millis() - lastLearnPollAt >= learnPollDelay)
        {
            uint64_t learnId = 0;
            const bool checked = checkLearnRequest(learnId);
            lastLearnPollAt = millis();
            learnPollDelay = checked ? kLearnPollMs : kLearnRetryMs;
            if (checked && learnId)
            {
                SafeEvent learn{};
                learn.type = EVENT_START_LEARN;
                learn.requestedAtMs = learnId;
                if (xQueueSend(eventQueue, &learn, 0) != pdTRUE)
                    Serial.println("[CLOUD] Security queue dolu; kart ogrenme reddedildi");
                ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
                esp_task_wdt_reset();
                continue;
            }
            esp_task_wdt_reset();
        }

        if (securityHasPendingAudit())
        {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(25));
            esp_task_wdt_reset();
            continue;
        }

        if (connected && firebaseIsReady() && millis() - lastPollAt >= kCommandPollMs)
        {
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
            else if (alarmChecked && !securityHasPendingAudit())
            {
                esp_task_wdt_reset();
                bool otaEnabled = false;
                if (checkRemoteOtaEnabled(otaEnabled) && otaEnabled)
                {
                    Serial.println("[CLOUD] Admin Armed OTA modu acildi!");
                    inhibitUnlocks();
                    stopAlarm();
                    setState(STATE_OTA_UPDATE);
                    xQueueReset(eventQueue);
                    publishOtaOfflineStatus();
                    lastOtaPollAt = millis();
                    otaEnableMode();
                    esp_task_wdt_reset();
                    continue;
                }
                esp_task_wdt_reset();
                SafeEvent event{};
                if (claimRemoteUnlock(event.requestedAtMs))
                {
                    event.type = EVENT_REMOTE_UNLOCK;
                    event.queuedAt = millis();
                    if (xQueueSend(eventQueue, &event, 0) != pdTRUE)
                        Serial.println("[CLOUD] Security queue dolu; uzaktan acma reddedildi");
                }
                else if (!securityHasPendingAudit())
                {
                    esp_task_wdt_reset();
                    uint64_t diagRequestId = 0;
                    if (claimRemoteDiag(diagRequestId))
                    {
                        static char diagBuf[2601];
                        const size_t diagLen = netLogCopyRecent(diagBuf, sizeof(diagBuf));
                        if (!publishDiagLog(diagRequestId, diagBuf, diagLen))
                            Serial.println("[CLOUD] Sistem logu gonderilemedi");
                    }
                }
            }
            lastPollAt = millis();
            esp_task_wdt_reset();
        }

        if (securityHasPendingAudit())
        {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(25));
            esp_task_wdt_reset();
            continue;
        }

        if (connected && firebaseIsReady() && millis() - lastCardSyncAt >= kCardSyncMs)
        {
            if (!syncManagedCards()) Serial.println("[CLOUD] Kart listesi senkronize edilemedi");
            lastCardSyncAt = millis();
            esp_task_wdt_reset();
        }

        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        esp_task_wdt_reset();
    }
}

void taskAudit(void*)
{
    esp_task_wdt_add(NULL);
    constexpr uint32_t kSyncBaseIntervalMs = 2000;
    constexpr uint32_t kSyncMinBackoffMs   = 5000;
    constexpr uint32_t kSyncMaxBackoffMs   = 30000;
    uint32_t syncIntervalMs = kSyncBaseIntervalMs;
    uint32_t lastSyncAt = millis() - kSyncBaseIntervalMs;
    while (true)
    {
        if (otaIsModeActive())
        {
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_task_wdt_reset();
            continue;
        }

        securityProcessAudit();
        esp_task_wdt_reset();
        if (!wifiIsConnected())
        {
            syncIntervalMs = kSyncBaseIntervalMs;
        }
        else if (firebaseIsReady() && millis() - lastSyncAt >= syncIntervalMs)
        {
            const OfflineSyncResult syncResult = trySyncOfflineLogs();
            if (syncResult == OfflineSyncResult::Failed)
            {
                syncIntervalMs = (syncIntervalMs < kSyncMinBackoffMs)
                    ? kSyncMinBackoffMs
                    : min<uint32_t>(syncIntervalMs * 2, kSyncMaxBackoffMs);
            }
            else
            {
                syncIntervalMs = kSyncBaseIntervalMs;
            }
            lastSyncAt = millis();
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
        handleNetLog();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void taskWifi(void*)
{
    esp_task_wdt_add(NULL);
    while (true)
    {
        if (!otaIsModeActive())
            wifiReconnect();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

// Forward declaration for taskSystem
void taskSystemServiceLockStep(bool& reportedLocked, uint32_t& reportedSeq);

void taskSystem(void*)
{
    esp_task_wdt_add(NULL);
    unsigned long lastReportAt = 0;
    bool otaValidated = false;
    bool reportedLocked = isSafeLocked();
    uint32_t reportedSeq = getLockTransitionSeq();
    while (true)
    {
        if (!otaValidated && millis() >= 10000)
        {
            esp_ota_mark_app_valid_cancel_rollback();
            otaValidated = true;
            Serial.println("[OTA] Yeni firmware saglik onayi verildi (rollback iptal)");
        }

        if (!otaIsModeActive() && securityNeedsExpiryCheck())
        {
            SafeEvent expEv{};
            expEv.type = EVENT_CHECK_EXPIRY;
            xQueueSend(eventQueue, &expEv, 0);
        }

        taskSystemServiceLockStep(reportedLocked, reportedSeq);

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

void taskSystemServiceLockStep(bool& reportedLocked, uint32_t& reportedSeq)
{
    serviceLock();
    const bool locked = isSafeLocked();
    const uint32_t seq = getLockTransitionSeq();
    if (seq != reportedSeq || locked != reportedLocked)
    {
        reportedLocked = locked;
        reportedSeq = seq;
        if (!otaIsModeActive())
            notifyCloudUrgent();
    }
}

} // namespace

void notifyCloudUrgent()
{
    if (s_cloudTaskHandle != NULL)
        xTaskNotifyGive(s_cloudTaskHandle);
}

void startRuntimeTasks()
{
    bool tasksOk = true;
    tasksOk = xTaskCreatePinnedToCore(taskRFID, "rfid", 4096, NULL, 2, NULL, 1) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskSecurity, "security", 8192, NULL, 2, NULL, 1) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskAudit, "audit", 12288, NULL, 1, NULL, 1) == pdPASS && tasksOk;
    tasksOk = xTaskCreatePinnedToCore(taskCloud, "cloud", 12288, NULL, 1, &s_cloudTaskHandle, 0) == pdPASS && tasksOk;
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

#else // SMARTSAFE_HOST_TEST_TASKS_LOCK_STEP

#include "config.h"
#include "lock.h"

bool otaIsModeActive();
void notifyCloudUrgent();

void taskSystemServiceLockStep(bool& reportedLocked, uint32_t& reportedSeq)
{
    serviceLock();
    const bool locked = isSafeLocked();
    const uint32_t seq = getLockTransitionSeq();
    if (seq != reportedSeq || locked != reportedLocked)
    {
        reportedLocked = locked;
        reportedSeq = seq;
        if (!otaIsModeActive())
            notifyCloudUrgent();
    }
}

#endif // SMARTSAFE_HOST_TEST_TASKS_LOCK_STEP