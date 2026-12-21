#pragma once
#include <stdint.h>

// ─── Event Tipleri ───────────────────────────
#define EVENT_RFID_UID     1
#define EVENT_UNAUTHORIZED 2
#define EVENT_REMOTE_ALARM 3
#define EVENT_REMOTE_UNLOCK 4
#define EVENT_START_LEARN   5
#define EVENT_CHECK_EXPIRY  6

// ─── Olay Yapısı ─────────────────────────────
struct SafeEvent
{
    int  type;
    char id[32];
    uint32_t queuedAt;
    uint32_t rfidFieldSession;
    uint64_t requestedAtMs;
};
