#ifndef FREERTOS_H
#define FREERTOS_H

#include <cstdint>
#include <cstddef>
#include "mock_state.h"

#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdFAIL 0
#define portMAX_DELAY 0xFFFFFFFF

typedef void* SemaphoreHandle_t;
typedef void* TimerHandle_t;
typedef void (*TimerCallbackFunction_t)(TimerHandle_t);

#define configUSE_MUTEXES 1
#define configUSE_TIMERS 1

// Mock implementations
inline SemaphoreHandle_t xSemaphoreCreateMutex() {
    if (g_mock.failMutexCreate) {
        return NULL;
    }
    g_mock.mutexCreated = true;
    return (SemaphoreHandle_t)0x1; // dummy handle
}

inline void vSemaphoreDelete(SemaphoreHandle_t) {
    g_mock.mutexCreated = false;
}

inline int xSemaphoreTake(SemaphoreHandle_t, uint32_t /*timeout*/) {
    if (g_mock.failMutexTake) {
        return pdFALSE;
    }
    g_mock.mutexTakeCount++;
    return pdTRUE;
}

inline int xSemaphoreTake(SemaphoreHandle_t, int timeout) {
    return xSemaphoreTake(nullptr, static_cast<uint32_t>(timeout));
}

inline int xSemaphoreGive(SemaphoreHandle_t) {
    g_mock.mutexGiveCount++;
    return pdTRUE;
}

inline TimerHandle_t xTimerCreate(const char*, uint32_t, uint32_t, void*, TimerCallbackFunction_t) {
    if (g_mock.failTimerCreate) {
        return NULL;
    }
    g_mock.timerCreated = true;
    return (TimerHandle_t)0x1;
}

inline int xTimerReset(TimerHandle_t, uint32_t) {
    if (g_mock.failTimerReset) {
        return pdFAIL;
    }
    g_mock.timerResetCount++;
    return pdPASS;
}

inline int xTimerStop(TimerHandle_t, uint32_t) {
    if (g_mock.failTimerStop) {
        return pdFAIL;
    }
    g_mock.timerStopCount++;
    return pdPASS;
}

inline void vTaskDelay(uint32_t) {}

inline uint32_t pdMS_TO_TICKS(uint32_t ms) {
    return ms;
}

inline void* pvPortMalloc(size_t) { return nullptr; }
inline void vPortFree(void*) {}

#endif // FREERTOS_H