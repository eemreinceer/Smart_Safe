#include <Arduino.h>
#include <Preferences.h>
#include "eventlogger.h"

#define MAX_LOG_ENTRIES 20  // 20 KB NVS alanini cards/offlineLogs ile paylasmak icin sinirli

static Preferences prefs;
static SemaphoreHandle_t logMutex = NULL;
static bool logReady = false;
static uint32_t logIndex = 0;

void initLogger()
{
    if (logMutex == NULL)
        logMutex = xSemaphoreCreateMutex();
    if (logMutex == NULL || !prefs.begin("logs", false))
    {
        Serial.println("[LOG] Logger NVS/mutex baslatilamadi");
        logReady = false;
        return;
    }
    logIndex = prefs.getUInt("index", 0);
    logReady = true;
    Serial.printf("[LOG] Logger hazir (index: %lu)\n", static_cast<unsigned long>(logIndex));
}

void logEvent(String event)
{
    if (!logReady || logMutex == NULL) return;
    if (xSemaphoreTake(logMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;

    // Dairesel tampon: ayni slotlar surekli kullanilir
    String key = "e" + String(logIndex % MAX_LOG_ENTRIES);
    prefs.putString(key.c_str(), event);
    logIndex++;
    prefs.putUInt("index", logIndex);
    xSemaphoreGive(logMutex);
}
