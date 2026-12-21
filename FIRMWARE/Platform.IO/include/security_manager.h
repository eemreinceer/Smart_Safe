#pragma once

#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// ─────────────────────────────────────────────
//  Security Manager
//  Sorumluluk: yetki doğrulama, başarısız deneme
//  sayacı, lockdown state makinesi.
//  FreeRTOS event queue'su bu modüle aittir.
// ─────────────────────────────────────────────

extern QueueHandle_t eventQueue;

void          securityInit        ();               // queue oluşturur
void          securityHandleEvent (const SafeEvent& ev); // auth/unauth işler
void          securityProcessAudit();
bool          securityHasPendingAudit();
#if defined(PHOTO_HEAP_PROBE) && PHOTO_HEAP_PROBE
void          queuePhotoHeapTest();
#endif
bool          securityIsLockedDown();
bool          securityNeedsExpiryCheck();
unsigned long securityGetLockUntil();
unsigned long securityGetLockRemainingMs();
void          securityCheckExpiry ();               // taskSystem çağırır
