#include "config.h"

#if !SIMULATION_MODE

#include <Arduino.h>
#include "lock.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static constexpr uint32_t kMaxArmProgramDriftMs = 10U;
static constexpr uint32_t kTimerTickPhaseMarginMs = (portTICK_PERIOD_MS > 1U) ? (portTICK_PERIOD_MS + 1U) : 2U;

static bool s_isLocked = true;
static bool s_unlockInhibited = false;
static bool s_arming = false;
static uint32_t s_pulseGen = 0;
static uint32_t s_transitionSeq = 0;
static uint32_t s_energizedAtMs = 0;
static portMUX_TYPE s_lockMux = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t s_timerOpMutex = NULL;
static TimerHandle_t s_solenoidTimer = NULL;

static void solenoidTimerCallback(TimerHandle_t xTimer)
{
    (void)xTimer;
    portENTER_CRITICAL(&s_lockMux);
    if (!s_isLocked) {
        const uint32_t elapsed = static_cast<uint32_t>(millis() - s_energizedAtMs);
        if (elapsed >= (static_cast<uint32_t>(SOLENOID_MAX_ON_MS) - kTimerTickPhaseMarginMs)) {
            digitalWrite(RELAY_PIN, LOW);
            s_isLocked = true;
            ++s_transitionSeq;
        }
    }
    portEXIT_CRITICAL(&s_lockMux);
}

void initLock()
{
    digitalWrite(RELAY_PIN, LOW);
    pinMode(RELAY_PIN, OUTPUT);
    portENTER_CRITICAL(&s_lockMux);
    s_isLocked = true;
    s_unlockInhibited = false;
    s_arming = false;
    s_pulseGen = 0;
    s_transitionSeq = 0;
    s_energizedAtMs = 0;
    portEXIT_CRITICAL(&s_lockMux);

    s_timerOpMutex = NULL;
    s_solenoidTimer = NULL;

    s_timerOpMutex = xSemaphoreCreateMutex();
    if (s_timerOpMutex == NULL) {
        // Fail-closed: mutex oluşturulamazsa kilitli kal
        return;
    }

    s_solenoidTimer = xTimerCreate("solenoidTimer", pdMS_TO_TICKS(SOLENOID_MAX_ON_MS), pdFALSE, NULL, solenoidTimerCallback);
    // Timer oluşturulamazsa mutex tutulur; unlockSafe() Faz 2 tekrar deneyip başarısızsa fail-closed döner,
    // lockSafe() s_solenoidTimer != NULL korumasıyla güvenli çalışır.
}

bool unlockSafe()
{
    // --- FAZ 1: Spinlock altında arm başlat ---
    portENTER_CRITICAL(&s_lockMux);
    if (s_unlockInhibited || !s_isLocked || s_arming) {
        portEXIT_CRITICAL(&s_lockMux);
        return false;
    }
    s_arming = true;
    const uint32_t myGen = ++s_pulseGen;
    const uint32_t armStartMs = millis();
    portEXIT_CRITICAL(&s_lockMux);

    // --- FAZ 2: Timer mutex ile timer oluştur/reset (spinlock dışı) ---
    if (s_timerOpMutex == NULL) {
        // Mutex yoksa fail-closed
        portENTER_CRITICAL(&s_lockMux);
        s_arming = false;
        digitalWrite(RELAY_PIN, LOW);
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);
        return false;
    }

    if (xSemaphoreTake(s_timerOpMutex, pdMS_TO_TICKS(5)) != pdTRUE) {
        portENTER_CRITICAL(&s_lockMux);
        s_arming = false;
        digitalWrite(RELAY_PIN, LOW);
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);
        return false;
    }

    if (s_solenoidTimer == NULL) {
        s_solenoidTimer = xTimerCreate("solenoidTimer", pdMS_TO_TICKS(SOLENOID_MAX_ON_MS), pdFALSE, NULL, solenoidTimerCallback);
    }

    if (s_solenoidTimer == NULL) {
        portENTER_CRITICAL(&s_lockMux);
        s_arming = false;
        digitalWrite(RELAY_PIN, LOW);
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);
        xSemaphoreGive(s_timerOpMutex);
        return false;
    }

    const uint32_t beforeProgramMs = millis();
    const uint32_t elapsedBeforeProgram = static_cast<uint32_t>(beforeProgramMs - armStartMs);
    if (elapsedBeforeProgram >= SOLENOID_MAX_ON_MS) {
        portENTER_CRITICAL(&s_lockMux);
        s_arming = false;
        digitalWrite(RELAY_PIN, LOW);
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);
        xSemaphoreGive(s_timerOpMutex);
        return false;
    }

    const uint32_t remainingMs = static_cast<uint32_t>(SOLENOID_MAX_ON_MS) - elapsedBeforeProgram;
    const TickType_t remainingTicks = pdMS_TO_TICKS(remainingMs);
    if (remainingTicks == 0 || xTimerChangePeriod(s_solenoidTimer, remainingTicks, pdMS_TO_TICKS(5)) != pdPASS) {
        portENTER_CRITICAL(&s_lockMux);
        s_arming = false;
        digitalWrite(RELAY_PIN, LOW);
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);
        xSemaphoreGive(s_timerOpMutex);
        return false;
    }

    // --- FAZ 3: Spinlock altında commit/iptal ---
    portENTER_CRITICAL(&s_lockMux);
    const bool inhibitNow = s_unlockInhibited;
    const bool armingStill = s_arming;
    const bool genMatch = (s_pulseGen == myGen);
    const uint32_t nowMs = millis();
    const uint32_t armElapsed = static_cast<uint32_t>(nowMs - armStartMs);
    const uint32_t programDriftMs = static_cast<uint32_t>(nowMs - beforeProgramMs);
    const bool budgetExhausted = (armElapsed >= SOLENOID_MAX_ON_MS);
    const bool programDrifted = (programDriftMs > kMaxArmProgramDriftMs);

    if (inhibitNow || !armingStill || !genMatch || budgetExhausted || programDrifted) {
        // İptal kazanır (fail-closed)
        s_arming = false;
        digitalWrite(RELAY_PIN, LOW);
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);

        if (genMatch && s_solenoidTimer != NULL) {
            xTimerStop(s_solenoidTimer, 0);
        }
        xSemaphoreGive(s_timerOpMutex);
        return false;
    }

    // Commit: enerjilenme başlangıcı, kilit açık, geçiş sayacı++
    s_energizedAtMs = armStartMs;
    s_arming = false;
    s_isLocked = false;
    ++s_transitionSeq;
    digitalWrite(RELAY_PIN, HIGH);
    portEXIT_CRITICAL(&s_lockMux);

    xSemaphoreGive(s_timerOpMutex);
    Serial.println("[LOCK] 🔓 Kilit açıldı (3s süre sınırı aktif)");
    return true;
}

void lockSafe()
{
    // --- 1. Spinlock altında: GPIO LOW hiçbir mutex beklemez ---
    bool wasActive = false;
    uint32_t closedGen = 0;
    portENTER_CRITICAL(&s_lockMux);
    digitalWrite(RELAY_PIN, LOW);
    wasActive = (!s_isLocked || s_arming);
    s_arming = false;
    s_isLocked = true;
    closedGen = ++s_pulseGen;
    if (wasActive) {
        ++s_transitionSeq;
    }
    portEXIT_CRITICAL(&s_lockMux);

    // --- 2. Spinlock dışı: non-blocking mutex try-take ile timer stop ---
    if (s_timerOpMutex != NULL) {
        if (xSemaphoreTake(s_timerOpMutex, 0) == pdTRUE) {
            portENTER_CRITICAL(&s_lockMux);
            const bool shouldStop = (s_pulseGen == closedGen && s_isLocked && !s_arming);
            portEXIT_CRITICAL(&s_lockMux);
            if (shouldStop && s_solenoidTimer != NULL) {
                xTimerStop(s_solenoidTimer, 0);
            }
            xSemaphoreGive(s_timerOpMutex);
        }
        // try-take başarısızsa veya gen eşleşmezse stop atlanır (yarış engellenir)
    }
}

bool serviceLock()
{
    bool transitioned = false;
    portENTER_CRITICAL(&s_lockMux);
    if (!s_isLocked) {
        const uint32_t elapsed = static_cast<uint32_t>(millis() - s_energizedAtMs);
        if (elapsed >= SOLENOID_MAX_ON_MS) {
            digitalWrite(RELAY_PIN, LOW);
            s_isLocked = true;
            ++s_transitionSeq;
            transitioned = true;
        }
    }
    portEXIT_CRITICAL(&s_lockMux);
    return transitioned;
}

uint32_t getLockTransitionSeq()
{
    portENTER_CRITICAL(&s_lockMux);
    const uint32_t seq = s_transitionSeq;
    portEXIT_CRITICAL(&s_lockMux);
    return seq;
}

bool isLockSensorAvailable()
{
    return (LOCK_SENSE_ENABLED != 0 && LOCK_SENSE_PIN >= 0);
}

LockPhysicalState getLockPhysicalState()
{
    if (!isLockSensorAvailable()) {
        return LockPhysicalState::Unknown;
    }
    // Sensör okuma mantığı buraya eklenebilir (şimdilik Unknown)
    return LockPhysicalState::Unknown;
}

bool isSafeLocked()
{
    portENTER_CRITICAL(&s_lockMux);
    const bool locked = s_isLocked;
    portEXIT_CRITICAL(&s_lockMux);
    return locked;
}

void inhibitUnlocks()
{
    portENTER_CRITICAL(&s_lockMux);
    s_unlockInhibited = true;
    portEXIT_CRITICAL(&s_lockMux);
    lockSafe();
}

#endif
