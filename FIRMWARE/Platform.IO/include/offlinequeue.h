#ifndef OFFLINE_QUEUE_H
#define OFFLINE_QUEUE_H

#include <Arduino.h>
#include <stddef.h>

void initOfflineQueue();
void storeOfflineLog(const String& status, const String& id, uint32_t eventTimestamp,
                     const char* photoData, size_t photoLen, const char* photoError = nullptr);
void storeOfflineLog(const String& status, const String& id, uint32_t eventTimestamp,
                     const String& photo = "", const char* photoError = nullptr);
void trySyncOfflineLogs();

#endif
