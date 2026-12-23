#ifndef TIMERS_H
#define TIMERS_H

#include "FreeRTOS.h"

inline void fireSolenoidTimerCallback() {
    if (g_mock.savedTimerCallback != nullptr) {
        g_mock.savedTimerCallback(g_mock.savedTimerHandle);
    }
}

inline bool applyPendingTimerCommands() {
    if (!g_mock.timerCommandQueued) {
        return false;
    }
    g_mock.timerCommandQueued = false;
    g_mock.timerPeriodMs = g_mock.pendingTimerPeriodMs;
    g_mock.timerProgrammedAtMs = g_mock.currentMillis;
    g_mock.timerCommandAppliedAtMs = g_mock.currentMillis;
    g_mock.timerDueAtMs = g_mock.currentMillis + g_mock.pendingTimerPeriodMs - g_mock.tickPhaseEarlyMs;
    g_mock.timerActive = true;
    g_mock.recordEvent("TIMER_CMD_APPLIED", false);
    return true;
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
