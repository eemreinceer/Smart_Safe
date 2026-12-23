#ifndef LOCK_H
#define LOCK_H

#include <stdint.h>

enum class LockPhysicalState { Unknown, Locked, Unlocked };

void initLock();
bool unlockSafe();
void lockSafe();
bool serviceLock();                    // true: durum değişti (geçiş yakalandı)
uint32_t getLockTransitionSeq();       // monotonik artan geçiş sayacı
bool isLockSensorAvailable();          // sensör donanımı mevcut mu?
LockPhysicalState getLockPhysicalState(); // fiziksel konum (sensörsüz: Unknown)
bool isSafeLocked();
void inhibitUnlocks();                 // OTA başladıktan sonra reboot'a kadar açmayı engeller

#endif
