#ifndef TIMERS_H
#define TIMERS_H

#include "FreeRTOS.h"

inline void fireSolenoidTimerCallback() {
    if (g_mock.savedTimerCallback != nullptr) {
        g_mock.savedTimerCallback(g_mock.savedTimerHandle);
    }
}

#endif // TIMERS_H
