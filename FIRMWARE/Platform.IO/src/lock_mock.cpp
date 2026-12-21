#include "config.h"

#if SIMULATION_MODE

#include <Arduino.h>
#include "lock.h"

static bool s_isLocked = true;
static bool s_unlockInhibited = false;
static portMUX_TYPE s_lockMux = portMUX_INITIALIZER_UNLOCKED;

void initLock()
{
    s_isLocked = true;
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
    s_isLocked = false;
    portEXIT_CRITICAL(&s_lockMux);
    Serial.println("══════════════════════════════════");
    Serial.println("  🔓 KASA KİLİDİ AÇILDI");
    Serial.println("  Yetkili kart veya uzaktan komutla kapanacak");
    Serial.println("══════════════════════════════════");
    return true;
}

void lockSafe()
{
    portENTER_CRITICAL(&s_lockMux);
    s_isLocked = true;
    portEXIT_CRITICAL(&s_lockMux);
    Serial.println("[MOCK-LOCK] 🔒 Kilit kilitlendi");
}

void serviceLock()
{
    // Manuel toggle modu: kilit yalnızca yetkili kart veya uzaktan komutla kapanır.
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
