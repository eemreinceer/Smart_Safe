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
#include "tasks.h"
#include "ota.h"

#include <Arduino.h>
#include <time.h>

// ─── Event Queue ─────────────────────────────
QueueHandle_t eventQueue = NULL;
static QueueHandle_t auditQueue = NULL;
static volatile bool s_auditInFlight = false;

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

bool securityHasPendingAudit()
{
    return s_auditInFlight || (auditQueue != NULL && uxQueueMessagesWaiting(auditQueue) > 0);
}

void securityProcessAudit()
{
    AuditEvent event{};
    if (xQueueReceive(auditQueue, &event, pdMS_TO_TICKS(1000)) != pdTRUE) return;
    s_auditInFlight = true;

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

    s_auditInFlight = false;
    freeCapturedPhoto(event.photo);
}

// ─── Dahili state — dışarıya accessor ile açık
static volatile int  s_failCount   = 0;
static unsigned long s_lockUntil   = 0;
static unsigned long s_alarmUntil  = 0;
static unsigned long s_unlockedSince       = 0;
static bool          s_openWarnTriggered   = false;
static unsigned long s_openAlarmUntil      = 0;
static unsigned long s_openAlarmNextReplay = 0;
// Owned by taskSecurity. Zero means no learn capture to guard.
static uint32_t s_learnedFieldSession = 0;
static uint32_t s_lastRfidToggleAt    = 0;
constexpr uint32_t kRfidToggleCooldownMs = 1000;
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

static unsigned long makeDeadline(unsigned long durationMs)
{
    const unsigned long d = millis() + durationMs;
    return d == 0 ? 1UL : d;
}

static void clearOpenWarning(bool stopAudio)
{
    bool otherAlarmActive = false;
    portENTER_CRITICAL(&s_securityMux);
    s_unlockedSince = 0;
    s_openWarnTriggered = false;
    s_openAlarmUntil = 0;
    s_openAlarmNextReplay = 0;
    otherAlarmActive = (s_lockUntil > 0) || (s_alarmUntil > 0);
    portEXIT_CRITICAL(&s_securityMux);

    if (stopAudio && !otherAlarmActive)
        stopAlarm();
    if (getState() == STATE_OPEN_WARNING)
        setState(STATE_IDLE);
}

bool securityNeedsExpiryCheck()
{
    const unsigned long now = millis();
    const bool unlocked = !isSafeLocked();
    portENTER_CRITICAL(&s_securityMux);
    const bool lockExpired = s_lockUntil > 0 && !deadlinePending(s_lockUntil);
    const bool alarmExpired = s_alarmUntil > 0 && !deadlinePending(s_alarmUntil);
    const bool openWarnDue = unlocked && s_unlockedSince > 0 && !s_openWarnTriggered &&
                             (now - s_unlockedSince) >= LOCK_OPEN_WARN_AFTER_MS;
    const bool openAlarmExpired = s_openAlarmUntil > 0 && !deadlinePending(s_openAlarmUntil);
    const bool openAlarmReplayDue = s_openAlarmUntil > 0 && !openAlarmExpired &&
                                    s_openAlarmNextReplay > 0 && !deadlinePending(s_openAlarmNextReplay);
    portEXIT_CRITICAL(&s_securityMux);
    return lockExpired || alarmExpired || openWarnDue || openAlarmExpired || openAlarmReplayDue;
}

// ─── Lockdown / alarm / açık unutulma kontrolü (yalnızca taskSecurity'den çalıştırılır) ─
void securityCheckExpiry()
{
    const unsigned long now = millis();
    const bool unlocked = !isSafeLocked();
    bool startOpenWarn = false;
    bool replayOpenWarn = false;

    portENTER_CRITICAL(&s_securityMux);
    const bool lockExpired = s_lockUntil > 0 && !deadlinePending(s_lockUntil);
    if (lockExpired) s_lockUntil = 0;
    const bool alarmExpired = s_alarmUntil > 0 && !deadlinePending(s_alarmUntil);
    if (alarmExpired) s_alarmUntil = 0;
    const bool openAlarmExpired = s_openAlarmUntil > 0 && !deadlinePending(s_openAlarmUntil);
    if (openAlarmExpired)
    {
        s_openAlarmUntil = 0;
        s_openAlarmNextReplay = 0;
    }

    const bool otherAlarmActive = (s_lockUntil > 0) || (s_alarmUntil > 0);
    if (unlocked && s_unlockedSince > 0 && !s_openWarnTriggered &&
        (now - s_unlockedSince) >= LOCK_OPEN_WARN_AFTER_MS &&
        !otherAlarmActive && getState() != STATE_OTA_UPDATE)
    {
        s_openWarnTriggered = true;
        s_openAlarmUntil = makeDeadline(LOCK_OPEN_ALARM_DURATION_MS);
        s_openAlarmNextReplay = makeDeadline(LOCK_OPEN_ALARM_REPLAY_MS);
        startOpenWarn = true;
    }
    else if (unlocked && s_openAlarmUntil > 0 && !otherAlarmActive &&
             s_openAlarmNextReplay > 0 && !deadlinePending(s_openAlarmNextReplay))
    {
        s_openAlarmNextReplay = makeDeadline(LOCK_OPEN_ALARM_REPLAY_MS);
        replayOpenWarn = true;
    }
    const bool anyActive = (s_lockUntil > 0) || (s_alarmUntil > 0) || (s_openAlarmUntil > 0);
    const bool stillLocked = (s_lockUntil > 0);
    const bool stillInAlarm = (s_alarmUntil > 0);
    portEXIT_CRITICAL(&s_securityMux);

    if (!lockExpired && !alarmExpired && !openAlarmExpired && !startOpenWarn && !replayOpenWarn) return;

    if (!anyActive)
        stopAlarm();

    if (lockExpired)
    {
        if (getState() == STATE_LOCKDOWN)
            setState(stillInAlarm ? STATE_ALARM : STATE_IDLE);
        Serial.println("[SEC] Lockdown suresi doldu");
    }

    if (alarmExpired)
    {
        if (getState() == STATE_ALARM)
            setState(stillLocked ? STATE_LOCKDOWN : STATE_IDLE);
        Serial.println("[SEC] Alarm suresi doldu");
    }

    if (startOpenWarn)
    {
        setState(STATE_OPEN_WARNING);
        triggerAlarm();
        Serial.println("[SEC] Kilit 60 sn acik kaldi -> 30 sn uyari alarmi");
    }
    else if (replayOpenWarn)
    {
        triggerAlarm();
    }
    else if (openAlarmExpired)
    {
        Serial.println("[SEC] Acik kilit uyari alarmi (30 sn) bitti");
    }
    notifyCloudUrgent();
}

// ─── Ana olay işleyici ───────────────────────
void securityHandleEvent(const SafeEvent& ev)
{
    if (otaIsModeActive()) return;

    if (ev.type == EVENT_CHECK_EXPIRY)
    {
        securityCheckExpiry();
        return;
    }

    if (ev.type == EVENT_REMOTE_ALARM)
    {
        clearOpenWarning(false);
        lockSafe();
        setState(STATE_ALARM);
        triggerAlarm();
        unsigned long alarmDeadline = millis() + ALARM_DURATION_MS;
        if (alarmDeadline == 0) alarmDeadline = 1;
        portENTER_CRITICAL(&s_securityMux);
        s_alarmUntil = alarmDeadline;
        portEXIT_CRITICAL(&s_securityMux);
        logEvent("REMOTE ALARM");
        notifyCloudUrgent();
        return;
    }

    if (ev.type == EVENT_START_LEARN)
    {
        if (!wifiIsConnected() || !remoteUnlockIsFresh(ev.requestedAtMs)) return;
        if (securityIsLockedDown() || getState() == STATE_ALARM)
        {
            Serial.println("[SEC] Lockdown/alarm aktif; kart ogrenme reddedildi");
            return;
        }
        constexpr uint32_t kLearnWindowMs = 30000;
        clearOpenWarning(true);
        lockSafe();
        cardsStartLearn(kLearnWindowMs, ev.requestedAtMs);
        notifyCloudUrgent();
        return;
    }

    const bool isRfid = ev.type == EVENT_RFID_UID;
    const bool remote = ev.type == EVENT_REMOTE_UNLOCK;
    if ((isRfid || remote) &&
        static_cast<uint32_t>(millis() - ev.queuedAt) > RFID_EVENT_MAX_AGE_MS)
        return;

    if (cardsActiveLearnRequest())
    {
        if (isRfid)
        {
            if (cardsLearnCapture(ev.id))
            {
                s_learnedFieldSession = ev.rfidFieldSession;
                logEvent("CARD LEARNED");
                notifyCloudUrgent();
            }
            // Keep the scan in learn mode even if the deadline expired during capture.
            return;
        }
        if (remote) return;
    }

    if (isRfid && s_learnedFieldSession != 0 && ev.rfidFieldSession == s_learnedFieldSession)
        return;

    char cardName[kCardNameMax]{};
    const bool authorized = isRfid &&
        cardsLookup(ev.id, cardName, sizeof(cardName)) != CARD_NONE;
    const bool lockedDown = securityIsLockedDown();
    const bool inAlarm    = (getState() == STATE_ALARM);

    // ── YETKİSİZ: Lockdown veya alarm aktif olsa bile her okumada anlık fotoğraf + Firebase logu gönderilir
    if (ev.type == EVENT_UNAUTHORIZED || (isRfid && !authorized))
    {
        clearOpenWarning(true);
        lockSafe();
        char uidLabel[sizeof(ev.id)];
        if (isRfid) snprintf(uidLabel, sizeof(uidLabel), "UID:%.20s", ev.id);
        const char* method = isRfid ? uidLabel : (ev.id[0] ? ev.id : "UNKNOWN");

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
                unsigned long lockDeadline = millis() + LOCKDOWN_DURATION_MS;
                if (lockDeadline == 0) lockDeadline = 1;
                portENTER_CRITICAL(&s_securityMux);
                s_lockUntil = lockDeadline;
                portEXIT_CRITICAL(&s_securityMux);
                s_failCount = 0;
                setState(STATE_LOCKDOWN);
                triggerAlarm();
                logEvent("LOCKDOWN ACTIVATED");
                Serial.println("[SEC] LOCKDOWN AKTIF!");
                notifyCloudUrgent();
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
        if (!isSafeLocked())
        {
            lockSafe();
            notifyCloudUrgent();
        }
        if (lockedDown && !inAlarm) setState(STATE_LOCKDOWN);
        Serial.println("[SEC] Lockdown/alarm aktif, yetkili acma reddedildi");
        return;
    }

    if (authorized || remote)
    {
        if (remote && (!wifiIsConnected() || !remoteUnlockIsFresh(ev.requestedAtMs)))
        {
            Serial.println("[SEC] Uzaktan kilit komutu reddedildi");
            return;
        }
        if (authorized && s_lastRfidToggleAt != 0 &&
            static_cast<uint32_t>(millis() - s_lastRfidToggleAt) < kRfidToggleCooldownMs)
        {
            Serial.println("[SEC] Kilit toggle bekleme suresinde; tekrar okuma yoksayildi");
            return;
        }

        const char* method = remote ? "REMOTE" : cardName;
        if (isSafeLocked())
        {
            Serial.printf("[SEC] Yetkili giris: %s\n", method);
            setState(STATE_AUTHORIZED);

            if (!unlockSafe())
            {
                setState(STATE_IDLE);
                return;
            }

            {
                const unsigned long now = millis();
                portENTER_CRITICAL(&s_securityMux);
                s_unlockedSince = (now == 0) ? 1UL : now;
                s_openWarnTriggered = false;
                s_openAlarmUntil = 0;
                s_openAlarmNextReplay = 0;
                portEXIT_CRITICAL(&s_securityMux);
            }
            if (authorized) s_lastRfidToggleAt = millis();
            s_failCount = 0;
            setState(STATE_IDLE);
            notifyCloudUrgent();
            queueAudit(true, method);
            logEvent(String("AUTHORIZED ") + method);
        }
        else
        {
            Serial.printf("[SEC] Kasa kilitleniyor: %s\n", method);
            lockSafe();
            clearOpenWarning(true);
            if (authorized) s_lastRfidToggleAt = millis();
            s_failCount = 0;
            setState(STATE_IDLE);
            notifyCloudUrgent();

            char lockMethod[32]{};
            if (remote)
                snprintf(lockMethod, sizeof(lockMethod), "REMOTE:LOCK");
            else
                snprintf(lockMethod, sizeof(lockMethod), "LOCK:%.24s", cardName);
            queueAudit(true, lockMethod);
            logEvent(String("LOCKED ") + method);
        }
    }
}
