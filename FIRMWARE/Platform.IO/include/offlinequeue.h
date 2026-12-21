#ifndef OFFLINE_QUEUE_H
#define OFFLINE_QUEUE_H

#include <Arduino.h>
#include <stddef.h>

enum class OfflineSyncResult
{
    Idle,
    Synced,
    Failed
};

void initOfflineQueue();
void storeOfflineLog(const String& status, const String& id, uint32_t eventTimestamp,
                     const char* photoData, size_t photoLen, const char* photoError = nullptr);
void storeOfflineLog(const String& status, const String& id, uint32_t eventTimestamp,
                     const String& photo = "", const char* photoError = nullptr);
OfflineSyncResult trySyncOfflineLogs();

#endif
