#include "security_manager.h"
#include "config.h"
#include "systemstate.h"
#include "camera.h"
#include "lock.h"
#include "alarm.h"
#include "firebase.h"
#include "offlinequeue.h"
#include "eventlogger.h"
#include "wifi_manager.h"
#include "cards.h"

#include <Arduino.h>
#include <time.h>

// ─── Event Queue ─────────────────────────────
QueueHandle_t eventQueue = NULL;
static QueueHandle_t auditQueue = NULL;

struct AuditEvent
{
    char          method[32];
    uint32_t      timestamp;
    CapturedPhoto photo;
    const char*   photoError;
    bool          authorized;
    bool          deferredCapture;
};

static void queueAudit(bool authorized, const char* method)
{
    AuditEvent event{};
    snprintf(event.method, sizeof(event.method), "%s",
             (method && method[0] != '\0') ? method : "UNKNOWN");
    const time_t now = time(nullptr);
    event.timestamp  = now >= 1000000000 ? static_cast<uint32_t>(now) : 0;
    event.authorized = authorized;

    if (!authorized)
    {
        // PSRAM varsa her yetkisiz okuma anında fotoğraf doğrudan PSRAM'e çekilir.
        // PSRAM yoksa internal DRAM'i korumak için yalnızca kuyruk boşken anında çekilir.
        const bool canCaptureNow = psramFound() ||
            (auditQueue != NULL && uxQueueMessagesWaiting(auditQueue) == 0);
        if (canCaptureNow)
            event.photo = capturePhotoBuffer(event.photoError);
        else
            event.deferredCapture = true;
    }

    if (xQueueSend(auditQueue, &event, 0) != pdTRUE)
    {
        const char* fallbackError = authorized
            ? nullptr
            : (event.photoError ? event.photoError : "audit_queue_full");
        storeOfflineLog(authorized ? "AUTHORIZED" : "UNAUTHORIZED",
                        event.method, event.timestamp,
                        event.photo.data, event.photo.length,
                        (event.photo.length > 0) ? nullptr : fallbackError);
        freeCapturedPhoto(event.photo);
    }
}

#if defined(PHOTO_HEAP_PROBE) && PHOTO_HEAP_PROBE
void queuePhotoHeapTest()
{
#if defined(CAMERA_XGA) && CAMERA_XGA
    queueAudit(false, "PHOTO_XGA_TEST");
#elif defined(CAMERA_TEST_SVGA) && CAMERA_TEST_SVGA
    queueAudit(false, "PHOTO_SVGA_TEST");
#elif defined(CAMERA_TEST_VGA) && CAMERA_TEST_VGA
    queueAudit(false, "PHOTO_VGA_TEST");
#else
    queueAudit(false, "PHOTO_QVGA_TEST");
#endif
}
#endif

void securityProcessAudit()
{
    AuditEvent event{};
    if (xQueueReceive(auditQueue, &event, pdMS_TO_TICKS(1000)) != pdTRUE) return;

    if (!event.authorized && event.deferredCapture && event.photo.data == nullptr)
        event.photo = capturePhotoBuffer(event.photoError);

    const char* status = event.authorized ? "AUTHORIZED" : "UNAUTHORIZED";
    const char* effectiveError = (!event.authorized && event.photo.length == 0)
        ? (event.photoError ? event.photoError : "photo_unavailable")
        : nullptr;

    if (!wifiIsConnected() ||
        !sendLog(status, event.method, event.photo.data, event.photo.length,
                 event.timestamp, effectiveError))
    {
        storeOfflineLog(status, event.method, event.timestamp,
                        event.photo.data, event.photo.length, effectiveError);
    }

    freeCapturedPhoto(event.photo);
}

// ─── Dahili state — dışarıya accessor ile açık
static volatile int  s_failCount   = 0;
static unsigned long s_lockUntil   = 0;
static unsigned long s_alarmUntil  = 0;
static portMUX_TYPE  s_securityMux = portMUX_INITIALIZER_UNLOCKED;

static bool deadlinePending(unsigned long deadline)
{
    return deadline != 0 && static_cast<long>(millis() - deadline) < 0;
}

// ─────────────────────────────────────────────
void securityInit()
{
    eventQueue = xQueueCreate(10, sizeof(SafeEvent));
    auditQueue = xQueueCreate(10, sizeof(AuditEvent));
    configASSERT(eventQueue != NULL && auditQueue != NULL);
}

// ─────────────────────────────────────────────
bool securityIsLockedDown()
{
    portENTER_CRITICAL(&s_securityMux);
    const unsigned long deadline = s_lockUntil;
    portEXIT_CRITICAL(&s_securityMux);
    return deadlinePending(deadline);
}

unsigned long securityGetLockUntil()
{
    portENTER_CRITICAL(&s_securityMux);
    const unsigned long deadline = s_lockUntil;
    portEXIT_CRITICAL(&s_securityMux);
    return deadline;
}

unsigned long securityGetLockRemainingMs()
{
    const unsigned long deadline = securityGetLockUntil();
    const unsigned long now = millis();
    return deadline != 0 && static_cast<long>(now - deadline) < 0
        ? deadline - now : 0;
}

// ─── Lockdown süre kontrolü (taskSystem'den) ─
void securityCheckExpiry()
{
    portENTER_CRITICAL(&s_securityMux);
    const bool lockExpired = s_lockUntil > 0 && !deadlinePending(s_lockUntil);
    if (lockExpired) s_lockUntil = 0;
    const bool alarmExpired = s_alarmUntil > 0 && !deadlinePending(s_alarmUntil);
    if (alarmExpired) s_alarmUntil = 0;
    portEXIT_CRITICAL(&s_securityMux);

    if (lockExpired)
    {
        if (getState() == STATE_LOCKDOWN)
            setState(STATE_IDLE);
        stopAlarm();
        Serial.println("[SEC] Lockdown suresi doldu -> IDLE");
    }

    if (alarmExpired)
    {
        stopAlarm();
        if (getState() == STATE_ALARM)
            setState(securityIsLockedDown() ? STATE_LOCKDOWN : STATE_IDLE);
        Serial.println("[SEC] Alarm suresi doldu");
    }
}

// ─── Ana olay işleyici ───────────────────────
void securityHandleEvent(const SafeEvent& ev)
{
    if (ev.type == EVENT_REMOTE_ALARM)
    {
        lockSafe();
        setState(STATE_ALARM);
        triggerAlarm();
        portENTER_CRITICAL(&s_securityMux);
        s_alarmUntil = millis() + ALARM_DURATION_MS;
        portEXIT_CRITICAL(&s_securityMux);
        logEvent("REMOTE ALARM");
        return;
    }

    const bool lockedDown = securityIsLockedDown();
    const bool inAlarm    = (getState() == STATE_ALARM);

    // ── YETKİSİZ: Lockdown veya alarm aktif olsa bile her okumada anlık fotoğraf + Firebase logu gönderilir
    if (ev.type == EVENT_UNAUTHORIZED)
    {
        lockSafe();

        // Admin öğrenme modu: okutulan ilk kartın UID'si yakalanır; deneme/lockdown sayılmaz.
        if (strncmp(ev.id, "UID:", 4) == 0 && cardsLearnCapture(ev.id + 4))
        {
            Serial.printf("[SEC] Ogrenme modu: kart yakalandi (%s)\n", ev.id + 4);
            logEvent("CARD LEARNED");
            return;
        }

        const char* method = (ev.id[0] != '\0') ? ev.id : "UNKNOWN";

        if (lockedDown || inAlarm)
        {
            if (lockedDown && !inAlarm)
                setState(STATE_LOCKDOWN);
            Serial.printf("[SEC] YETKISIZ ERISIM (lockdown/alarm aktif): %s\n", method);
        }
        else
        {
            Serial.printf("[SEC] YETKISIZ ERISIM: %s\n", method);
            setState(STATE_UNAUTHORIZED);

            s_failCount++;
            Serial.printf("[SEC] Basarisiz: %d/%d\n", s_failCount, MAX_FAIL_ATTEMPTS);

            if (s_failCount >= MAX_FAIL_ATTEMPTS)
            {
                portENTER_CRITICAL(&s_securityMux);
                s_lockUntil = millis() + LOCKDOWN_DURATION_MS;
                portEXIT_CRITICAL(&s_securityMux);
                s_failCount = 0;
                setState(STATE_LOCKDOWN);
                triggerAlarm();
                logEvent("LOCKDOWN ACTIVATED");
                Serial.println("[SEC] LOCKDOWN AKTIF!");
            }
            else
            {
                setState(STATE_IDLE);
            }
        }

        queueAudit(false, method);
        logEvent(String("UNAUTHORIZED ACCESS ") + method);
        return;
    }

    if (lockedDown || inAlarm)
    {
        if (lockedDown && !inAlarm) setState(STATE_LOCKDOWN);
        Serial.println("[SEC] Lockdown/alarm aktif, yetkili acma reddedildi");
        return;
    }

    // Ağ/kamera beklerken biriken eski yetkili kart, gecikmeli olarak kapıyı açmamalı.
    if (static_cast<uint32_t>(millis() - ev.queuedAt) > RFID_EVENT_MAX_AGE_MS)
    {
        Serial.println("[SEC] Eski RFID event reddedildi");
        return;
    }

    // ── YETKİLİ ──────────────────────────────
    if (ev.type == EVENT_AUTHORIZED || ev.type == EVENT_REMOTE_UNLOCK)
    {
        const bool remote = ev.type == EVENT_REMOTE_UNLOCK;
        if (remote && (!wifiIsConnected() || !remoteUnlockIsFresh(ev.requestedAtMs) || !isSafeLocked()))
        {
            Serial.println("[SEC] Uzaktan acma reddedildi");
            return;
        }
        const char* method = remote ? "REMOTE" : ev.id;
        Serial.printf("[SEC] Yetkili giris: %s\n", method);
        setState(STATE_AUTHORIZED);

        unlockSafe();
        if (remote && isSafeLocked())
        {
            setState(STATE_IDLE);
            return;
        }

        s_failCount = 0;
        setState(STATE_IDLE);
        queueAudit(true, method);
        logEvent(String("AUTHORIZED ") + method);
    }
}
