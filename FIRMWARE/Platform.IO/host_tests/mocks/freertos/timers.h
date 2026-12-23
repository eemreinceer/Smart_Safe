#ifndef TIMERS_H
#define TIMERS_H

#include "FreeRTOS.h"

// Timer callback typedef already in FreeRTOS.h
// This header provides additional timer test utilities

// For delayed callback simulation in tests
extern "C" void vTimerCallbackSimulate(TimerHandle_t xTimer, uint32_t delayMs);

#endif // TIMERS_H