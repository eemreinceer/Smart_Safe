#ifndef LOCK_H
#define LOCK_H

void initLock();
bool unlockSafe();
void lockSafe();
void serviceLock();
void inhibitUnlocks(); // OTA başladıktan sonra reboot'a kadar açmayı engeller.
bool isSafeLocked();

#endif
