#pragma once
#include <stdint.h>

// ─── Event Tipleri ───────────────────────────
#define EVENT_AUTHORIZED   1
#define EVENT_UNAUTHORIZED 2
#define EVENT_REMOTE_ALARM 3
#define EVENT_REMOTE_UNLOCK 4

// ─── Olay Yapısı ─────────────────────────────
struct SafeEvent
{
    int  type;
    char id[32];
    uint32_t queuedAt;
    uint64_t requestedAtMs;
};
