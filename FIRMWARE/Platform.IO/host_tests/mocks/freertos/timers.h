#ifndef TIMERS_H
#define TIMERS_H

#include "FreeRTOS.h"

inline void fireSolenoidTimerCallback() {
    if (g_mock.savedTimerCallback != nullptr) {
        g_mock.savedTimerCallback(g_mock.savedTimerHandle);
    }
}

inline bool dispatchDueSolenoidTimer() {
    if (!g_mock.timerActive || g_mock.savedTimerCallback == nullptr) {
        return false;
    }
    if (static_cast<int32_t>(g_mock.currentMillis - g_mock.timerDueAtMs) >= 0) {
        g_mock.timerActive = false;
        g_mock.savedTimerCallback(g_mock.savedTimerHandle);
        return true;
    }
    return false;
}

#endif // TIMERS_H
