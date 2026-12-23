#ifndef FREERTOS_H
#define FREERTOS_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "mock_state.h"

#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdFAIL 0
#define portMAX_DELAY 0xFFFFFFFFU
#ifndef portTICK_PERIOD_MS
#define portTICK_PERIOD_MS 1U
#endif

typedef uint32_t TickType_t;
typedef void* SemaphoreHandle_t;
typedef void* TimerHandle_t;
typedef void (*TimerCallbackFunction_t)(TimerHandle_t);

#define configUSE_MUTEXES 1
#define configUSE_TIMERS 1

inline SemaphoreHandle_t xSemaphoreCreateMutex() {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xSemaphoreCreateMutex() called inside spinlock!\n");
        abort();
    }
    if (g_mock.failMutexCreate) {
        return NULL;
    }
    g_mock.mutexCreated = true;
    g_mock.mutexHeld = false;
    return reinterpret_cast<SemaphoreHandle_t>(0x1);
}

inline void vSemaphoreDelete(SemaphoreHandle_t) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: vSemaphoreDelete() called inside spinlock!\n");
        abort();
    }
    g_mock.mutexCreated = false;
    g_mock.mutexHeld = false;
}

inline int xSemaphoreTake(SemaphoreHandle_t handle, uint32_t timeout) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xSemaphoreTake() called inside spinlock!\n");
        abort();
    }
    g_mock.lastMutexTakeTimeout = timeout;
    g_mock.recordEvent("SEMAPHORE_TAKE", false);
    if (handle == NULL || g_mock.failMutexTake) {
        return pdFALSE;
    }
    if (g_mock.mutexHeld) {
        if (timeout == 0) {
            g_mock.mutexTryTakeFailedCount++;
        }
        return pdFALSE;
    }
    g_mock.mutexHeld = true;
    g_mock.mutexTakeCount++;
    return pdTRUE;
}

inline int xSemaphoreGive(SemaphoreHandle_t handle) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xSemaphoreGive() called inside spinlock!\n");
        abort();
    }
    if (handle == NULL) {
        fprintf(stderr, "ASSERTION FAILED: xSemaphoreGive(NULL)!\n");
        abort();
    }
    g_mock.mutexHeld = false;
    g_mock.mutexGiveCount++;
    return pdTRUE;
}

inline TimerHandle_t xTimerCreate(const char*, uint32_t period, uint32_t, void*, TimerCallbackFunction_t cb) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xTimerCreate() called inside spinlock!\n");
        abort();
    }
    if (g_mock.failTimerCreate) {
        return NULL;
    }
    g_mock.timerCreated = true;
    g_mock.timerPeriodMs = period;
    g_mock.savedTimerCallback = cb;
    g_mock.savedTimerHandle = reinterpret_cast<TimerHandle_t>(0x1);
    g_mock.timerCreateCount++;
    return g_mock.savedTimerHandle;
}

inline int xTimerChangePeriod(TimerHandle_t timer, TickType_t newPeriod, TickType_t) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xTimerChangePeriod() called inside spinlock!\n");
        abort();
    }
    if (timer == NULL) {
        fprintf(stderr, "ASSERTION FAILED: xTimerChangePeriod(NULL)!\n");
        abort();
    }
    if (newPeriod == 0) {
        fprintf(stderr, "ASSERTION FAILED: xTimerChangePeriod(0)!\n");
        abort();
    }
    g_mock.recordEvent("TIMER_CHANGE_PERIOD", false);
    if (g_mock.onTimerResetHook) {
        auto hook = std::move(g_mock.onTimerResetHook);
        g_mock.onTimerResetHook = nullptr;
        hook();
    }
    if (g_mock.failTimerChangePeriod || g_mock.failTimerReset) {
        return pdFAIL;
    }
    g_mock.timerCommandEnqueuedAtMs = g_mock.currentMillis;
    g_mock.pendingTimerPeriodMs = newPeriod;
    g_mock.timerCommandQueued = true;
    g_mock.timerProgramCount++;
    g_mock.timerResetCount++;
    if (!g_mock.deferTimerCommandApply) {
        g_mock.timerCommandQueued = false;
        g_mock.timerPeriodMs = newPeriod;
        g_mock.timerProgrammedAtMs = g_mock.currentMillis;
        g_mock.timerCommandAppliedAtMs = g_mock.currentMillis;
        g_mock.timerDueAtMs = g_mock.currentMillis + newPeriod - g_mock.tickPhaseEarlyMs;
        g_mock.timerActive = true;
    }
    return pdPASS;
}

inline int xTimerReset(TimerHandle_t timer, uint32_t) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xTimerReset() called inside spinlock!\n");
        abort();
    }
    if (timer == NULL) {
        fprintf(stderr, "ASSERTION FAILED: xTimerReset(NULL)!\n");
        abort();
    }
    g_mock.recordEvent("TIMER_RESET", false);
    if (g_mock.onTimerResetHook) {
        auto hook = std::move(g_mock.onTimerResetHook);
        g_mock.onTimerResetHook = nullptr;
        hook();
    }
    if (g_mock.failTimerReset) {
        return pdFAIL;
    }
    g_mock.timerActive = true;
    g_mock.timerResetCount++;
    return pdPASS;
}

inline int xTimerStop(TimerHandle_t timer, uint32_t) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: xTimerStop() called inside spinlock!\n");
        abort();
    }
    if (timer == NULL) {
        fprintf(stderr, "ASSERTION FAILED: xTimerStop(NULL)!\n");
        abort();
    }
    g_mock.recordEvent("TIMER_STOP", false);
    if (g_mock.onTimerStopAttemptHook) {
        auto hook = std::move(g_mock.onTimerStopAttemptHook);
        g_mock.onTimerStopAttemptHook = nullptr;
        hook();
    }
    if (g_mock.failTimerStop) {
        return pdFAIL;
    }
    g_mock.timerActive = false;
    g_mock.timerStopCount++;
    return pdPASS;
}

inline void vTaskDelay(uint32_t) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: vTaskDelay() called inside spinlock!\n");
        abort();
    }
}

inline uint32_t pdMS_TO_TICKS(uint32_t ms) {
    return ms;
}

inline void* pvPortMalloc(size_t) { return nullptr; }
inline void vPortFree(void*) {}

#endif // FREERTOS_H
