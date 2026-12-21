#include "config.h"

#if SIMULATION_MODE

#include <Arduino.h>
#include "lock.h"

static bool s_isLocked = true;
static unsigned long s_unlockUntil = 0;
static bool s_unlockInhibited = false;
static portMUX_TYPE s_lockMux = portMUX_INITIALIZER_UNLOCKED;

void initLock()
{
    s_isLocked = true;
    s_unlockUntil = 0;
    s_unlockInhibited = false;
}

bool unlockSafe()
{
    portENTER_CRITICAL(&s_lockMux);
    if (s_unlockInhibited)
    {
        portEXIT_CRITICAL(&s_lockMux);
        return false;
    }
    s_unlockUntil = millis() + LOCK_OPEN_DURATION_MS;
    s_isLocked = false;
    portEXIT_CRITICAL(&s_lockMux);
    Serial.println("══════════════════════════════════");
    Serial.println("  🔓 KASA KİLİDİ AÇILDI");
    Serial.printf( "  Süre: %d ms sonra kapanacak\n", LOCK_OPEN_DURATION_MS);
    Serial.println("══════════════════════════════════");
    return true;
}

void lockSafe()
{
    portENTER_CRITICAL(&s_lockMux);
    s_isLocked = true;
    s_unlockUntil = 0;
    portEXIT_CRITICAL(&s_lockMux);
    Serial.println("[MOCK-LOCK] 🔒 Kilit kilitlendi");
}

void serviceLock()
{
    bool closed = false;
    portENTER_CRITICAL(&s_lockMux);
    if (!s_isLocked && static_cast<long>(millis() - s_unlockUntil) >= 0)
    {
        s_isLocked = true;
        s_unlockUntil = 0;
        closed = true;
    }
    portEXIT_CRITICAL(&s_lockMux);
    if (closed) Serial.println("[MOCK-LOCK] 🔒 Kilit tekrar kapandı");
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
