#include "config.h"

#if SIMULATION_MODE

#include <Arduino.h>
#include "lock.h"

static bool s_isLocked = true;
static bool s_unlockInhibited = false;
static bool s_arming = false;
static uint32_t s_pulseGen = 0;
static uint32_t s_transitionSeq = 0;
static uint32_t s_energizedAtMs = 0;
static portMUX_TYPE s_lockMux = portMUX_INITIALIZER_UNLOCKED;
static bool s_timerCreated = false;
static bool s_timerArmed = false;
static uint32_t s_timerDeadlineMs = 0;

void initLock()
{
    portENTER_CRITICAL(&s_lockMux);
    s_isLocked = true;
    s_unlockInhibited = false;
    s_arming = false;
    s_pulseGen = 0;
    s_transitionSeq = 0;
    s_energizedAtMs = 0;
    s_timerCreated = false;
    s_timerArmed = false;
    s_timerDeadlineMs = 0;
    portEXIT_CRITICAL(&s_lockMux);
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

    // --- FAZ 2: Timer oluştur/reset (simülasyonda basit bayrak) ---
    portENTER_CRITICAL(&s_lockMux);
    if (!s_timerCreated) {
        s_timerCreated = true;
    }
    s_timerArmed = true;
    s_timerDeadlineMs = armStartMs + SOLENOID_MAX_ON_MS;
    portEXIT_CRITICAL(&s_lockMux);

    // --- FAZ 3: Spinlock altında commit/iptal ---
    portENTER_CRITICAL(&s_lockMux);
    const bool inhibitNow = s_unlockInhibited;
    const bool armingStill = s_arming;
    const bool genMatch = (s_pulseGen == myGen);
    const uint32_t armElapsed = static_cast<uint32_t>(millis() - armStartMs);
    const bool budgetExhausted = (armElapsed >= SOLENOID_MAX_ON_MS);

    if (inhibitNow || !armingStill || !genMatch || budgetExhausted) {
        // İptal kazanır (fail-closed)
        s_arming = false;
        s_timerArmed = false;
        s_isLocked = true;
        portEXIT_CRITICAL(&s_lockMux);
        return false;
    }

    // Commit
    s_energizedAtMs = armStartMs;
    s_arming = false;
    s_isLocked = false;
    ++s_transitionSeq;
    portEXIT_CRITICAL(&s_lockMux);

    Serial.println("══════════════════════════════════");
    Serial.println("  🔓 KASA KİLİDİ AÇILDI (3s süre sınırı aktif)");
    Serial.println("══════════════════════════════════");
    return true;
}

void lockSafe()
{
    bool wasActive = false;
    portENTER_CRITICAL(&s_lockMux);
    wasActive = (!s_isLocked || s_arming);
    s_arming = false;
    s_isLocked = true;
    s_timerArmed = false;
    ++s_pulseGen;
    if (wasActive) {
        ++s_transitionSeq;
    }
    portEXIT_CRITICAL(&s_lockMux);

    Serial.println("[MOCK-LOCK] 🔒 Kilit kilitlendi");
}

bool serviceLock()
{
    bool transitioned = false;
    portENTER_CRITICAL(&s_lockMux);
    if (!s_isLocked && s_timerArmed) {
        const uint32_t elapsed = static_cast<uint32_t>(millis() - s_energizedAtMs);
        if (elapsed >= SOLENOID_MAX_ON_MS) {
            s_isLocked = true;
            s_timerArmed = false;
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
