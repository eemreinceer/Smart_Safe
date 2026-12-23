#ifndef SIMULATION_MODE
#define SIMULATION_MODE 0
#endif

#include "config.h"
#include "lock.h"
#include "mock_state.h"
#include "Arduino.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "../src/lock_real.cpp"

#include <cstdio>
#include <cstdlib>
#include <string>

// Real taskSystemServiceLockStep compiled separately from src/tasks.cpp
extern void taskSystemServiceLockStep(bool& reportedLocked, uint32_t& reportedSeq);

// Define mock globals
MockState g_mock;
Serial_ Serial;

bool otaIsModeActive() {
    return g_mock.otaModeActive;
}

void notifyCloudUrgent() {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: notifyCloudUrgent() called inside spinlock!\n");
        abort();
    }
    g_mock.cloudNotifyCount++;
    g_mock.recordEvent("NOTIFY_CLOUD_URGENT", false);
}

static int findEventIndex(const char* name, size_t fromIndex = 0) {
    for (size_t i = fromIndex; i < g_mock.events.size(); ++i) {
        if (g_mock.events[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

static bool hasForbiddenSpinlockEvent() {
    for (const auto& ev : g_mock.events) {
        if (ev.inSpinlock &&
            (ev.name == "SERIAL" ||
             ev.name == "TIMER_STOP" ||
             ev.name == "TIMER_RESET" ||
             ev.name == "SEMAPHORE_TAKE" ||
             ev.name == "NOTIFY_CLOUD_URGENT")) {
            return true;
        }
    }
    return false;
}

// Test framework
static int g_testsRun = 0;
static int g_testsPassed = 0;
static int g_testsFailed = 0;

#define RUN_TEST(name) do { \
    g_mock.reset(); \
    g_testsRun++; \
    printf("=== TEST: %s ===\n", #name); \
    if (name()) { \
        printf("PASS: %s\n", #name); \
        g_testsPassed++; \
    } else { \
        printf("FAIL: %s\n", #name); \
        g_testsFailed++; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("  ASSERT_EQ FAILED at line %d: %s != %s (%lld vs %lld)\n", \
               __LINE__, #a, #b, (long long)(a), (long long)(b)); \
        return false; \
    } \
} while (0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf("  ASSERT_NE FAILED at line %d: %s == %s (%lld)\n", \
               __LINE__, #a, #b, (long long)(a)); \
        return false; \
    } \
} while (0)

#define ASSERT_TRUE(a) do { \
    if (!(a)) { \
        printf("  ASSERT_TRUE FAILED at line %d: %s\n", __LINE__, #a); \
        return false; \
    } \
} while (0)

#define ASSERT_FALSE(a) do { \
    if (a) { \
        printf("  ASSERT_FALSE FAILED at line %d: %s\n", __LINE__, #a); \
        return false; \
    } \
} while (0)

// ===== TEST 1: xTimerCreate failure =====
static bool test_timer_create_failure() {
    g_mock.failTimerCreate = true;
    initLock();
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(g_mock.mutexHeld);
    return true;
}

// ===== TEST 2: xTimerChangePeriod failure =====
static bool test_timer_reset_failure() {
    initLock();
    g_mock.failTimerChangePeriod = true;
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(g_mock.mutexHeld);
    return true;
}

// ===== TEST 3: xTimerStop failure + stale callback does not cut new pulse =====
static bool test_timer_stop_failure_and_stale_callback() {
    initLock();
    ASSERT_TRUE(g_mock.savedTimerCallback != nullptr);

    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.failTimerStop = true;
    g_mock.currentMillis = 500;
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_TRUE(g_mock.timerActive); // Stop failed, stale timer still armed.

    g_mock.failTimerStop = false;
    g_mock.currentMillis = 1000;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    ASSERT_EQ(g_mock.timerProgrammedAtMs, 1000);
    ASSERT_EQ(g_mock.timerPeriodMs, 3001);
    ASSERT_EQ(g_mock.timerDueAtMs, 4001);

    // Fire stale timer deadline from pulse 1 (t=3000): must NOT close pulse 2.
    g_mock.currentMillis = 3000;
    fireSolenoidTimerCallback();
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    ASSERT_FALSE(isSafeLocked());

    // Just before pulse 2 deadline (t=4000): primary timer (+1 tick phase margin) not due yet, still HIGH.
    g_mock.currentMillis = 4000;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    ASSERT_FALSE(isSafeLocked());

    // Pulse 2 deadline (t=4001): primary timer closes to LOW without serviceLock().
    g_mock.currentMillis = 4001;
    ASSERT_TRUE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 4: Old xTimerStop race prevented by mutex contention + s_pulseGen =====
static bool test_old_timer_stop_race() {
    initLock();

    // Part A: lockSafe() during unlockSafe() Faz 2 sees mutex contention and skips xTimerStop.
    bool sawMutexHeld = false;
    g_mock.onTimerResetHook = [&sawMutexHeld]() {
        sawMutexHeld = g_mock.mutexHeld;
        lockSafe();
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(sawMutexHeld);
    ASSERT_EQ(g_mock.mutexTryTakeFailedCount, 1);
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(g_mock.mutexHeld);

    // Part B: After lockSafe() exits Faz 1 spinlock, a new pulse starts before old lockSafe()
    // acquires s_timerOpMutex. The s_pulseGen mismatch must prevent old lockSafe() from stopping it.
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    bool newPulseStarted = false;
    bool newTimerActive = false;
    int stopCountAfterNewPulse = 0;
    g_mock.onPortExitCriticalHook = [&newPulseStarted, &newTimerActive, &stopCountAfterNewPulse]() {
        newPulseStarted = unlockSafe();
        newTimerActive = g_mock.timerActive;
        stopCountAfterNewPulse = g_mock.timerStopCount;
    };
    lockSafe();
    ASSERT_TRUE(newPulseStarted);
    ASSERT_TRUE(newTimerActive);
    ASSERT_EQ(g_mock.timerStopCount, stopCountAfterNewPulse);
    ASSERT_TRUE(g_mock.timerActive);
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    ASSERT_FALSE(isSafeLocked());
    return true;
}

// ===== TEST 5: Arm cancel by ordinary lockSafe() and inhibitUnlocks() =====
static bool test_arm_cancel_by_locksafe_and_inhibit() {
    initLock();

    // Subcase A: ordinary lockSafe() during Faz 2 cancels arm; RELAY_PIN is never HIGH.
    g_mock.onTimerResetHook = []() {
        lockSafe();
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(g_mock.mutexHeld);

    // Subcase B: inhibitUnlocks() during Faz 2 cancels arm and blocks future unlocks.
    g_mock.onTimerResetHook = []() {
        inhibitUnlocks();
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(g_mock.mutexHeld);
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    return true;
}

// ===== TEST 6: Arm delay (primary timer programmed with remaining budget; no serviceLock) =====
static bool test_arm_delay_shorten_and_budget_exhausted() {
    initLock();

    // Subcase A: pre-program +200ms delay (Faz 1 exit -> before xTimerChangePeriod).
    // Primary timer must be programmed at t=1200 with period=2800 so due=4000 (no serviceLock).
    g_mock.currentMillis = 1000;
    g_mock.onPortExitCriticalHook = []() {
        g_mock.currentMillis += 200;
    };
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.timerProgrammedAtMs, 1200);
    ASSERT_EQ(g_mock.timerPeriodMs, 2801);
    ASSERT_EQ(g_mock.timerDueAtMs, 4001);
    ASSERT_EQ(g_mock.gpioWrites.back().pin, RELAY_PIN);
    ASSERT_EQ(g_mock.gpioWrites.back().value, HIGH);
    ASSERT_EQ(g_mock.gpioWrites.back().atMs, 1200);

    g_mock.currentMillis = 4000;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 4001;
    ASSERT_TRUE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());

    // Subcase D: subsequent normal pulse restores full 3000ms (+1 tick phase margin) period.
    g_mock.currentMillis = 5000;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.timerProgrammedAtMs, 5000);
    ASSERT_EQ(g_mock.timerPeriodMs, 3001);
    ASSERT_EQ(g_mock.timerDueAtMs, 8001);
    g_mock.currentMillis = 8000;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    g_mock.currentMillis = 8001;
    ASSERT_TRUE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());

    // Subcase B: pre-program +3000ms delay exhausts budget before timer programming.
    g_mock.reset();
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onPortExitCriticalHook = []() {
        g_mock.currentMillis += 3000;
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.timerProgramCount, 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(g_mock.mutexHeld);

    // Subcase C: in-program +3000ms delay exhausts budget -> Faz 3 fail-closed and stops timer.
    g_mock.reset();
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onTimerResetHook = []() {
        g_mock.currentMillis += 3000;
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(g_mock.timerStopCount, 1);
    ASSERT_FALSE(g_mock.mutexHeld);

    // Subcase E (REVIEW-03 exact scenario): post-calc +200ms drift in onTimerResetHook
    // must fail closed with zero HIGH writes and no serviceLock().
    g_mock.reset();
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onTimerResetHook = []() {
        g_mock.currentMillis += 200;
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(g_mock.timerStopCount, 1);
    ASSERT_FALSE(g_mock.mutexHeld);

    // Subcase F: just over drift bound (+11ms) -> fail closed with zero HIGH writes.
    g_mock.reset();
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onTimerResetHook = []() {
        g_mock.currentMillis += 11;
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(g_mock.timerStopCount, 1);
    ASSERT_FALSE(g_mock.mutexHeld);

    // Subcase G: within drift bound (+5ms) -> primary timer closes at t=4006 (<= 4050) without serviceLock().
    g_mock.reset();
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onTimerResetHook = []() {
        g_mock.currentMillis += 5;
    };
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.gpioWrites.back().pin, RELAY_PIN);
    ASSERT_EQ(g_mock.gpioWrites.back().value, HIGH);
    ASSERT_EQ(g_mock.gpioWrites.back().atMs, 1005);
    ASSERT_EQ(g_mock.timerDueAtMs, 4006);
    ASSERT_TRUE(g_mock.timerDueAtMs <= 4050);
    g_mock.currentMillis = 4005;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    g_mock.currentMillis = 4006;
    ASSERT_TRUE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 7: Early lockSafe() + new pulse gets full 3000ms =====
static bool test_early_locksafe_new_pulse() {
    initLock();
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 100;
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());

    g_mock.currentMillis = 100;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 3099;
    ASSERT_FALSE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 3100;
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 8: millis() wraparound =====
static bool test_millis_wraparound() {
    initLock();
    g_mock.currentMillis = 0xFFFFFA00U;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 0x000005B7U; // +2999ms
    ASSERT_FALSE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 0x000005B8U; // +3000ms
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 9: Re-arm during active HIGH does not extend deadline =====
static bool test_rearm_during_high_no_extend() {
    initLock();
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 1000;
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 2999;
    ASSERT_FALSE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 3000;
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 10: Alarm path lockSafe priority and spinlock discipline =====
static bool test_alarm_locksafe_priority_and_spinlock_discipline() {
    initLock();
    ASSERT_TRUE(unlockSafe());
    g_mock.events.clear();

    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());

    const int lowIdx = findEventIndex("GPIO_LOW");
    const int stopIdx = findEventIndex("TIMER_STOP");
    ASSERT_NE(lowIdx, -1);
    ASSERT_NE(stopIdx, -1);
    ASSERT_TRUE(g_mock.events[lowIdx].inSpinlock);
    ASSERT_FALSE(g_mock.events[stopIdx].inSpinlock);
    ASSERT_TRUE(lowIdx < stopIdx);
    ASSERT_FALSE(hasForbiddenSpinlockEvent());
    return true;
}

// ===== TEST 11: Timer delay + linked taskSystemServiceLockStep OTA branches =====
static bool test_timer_delay_tasksystem_ota_branches() {
    initLock();

    // Branch A: otaIsModeActive() == false -> LOW + notifyCloudUrgent() called once.
    g_mock.otaModeActive = false;
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    bool reportedLocked = isSafeLocked();
    uint32_t reportedSeq = getLockTransitionSeq();

    g_mock.currentMillis = 2900;
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_FALSE(reportedLocked);
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    ASSERT_EQ(g_mock.cloudNotifyCount, 0);

    g_mock.currentMillis = 3000;
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_TRUE(reportedLocked);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_EQ(reportedSeq, getLockTransitionSeq());
    ASSERT_EQ(g_mock.cloudNotifyCount, 1);

    // Branch B: otaIsModeActive() == true -> LOW, NO notifyCloudUrgent().
    g_mock.reset();
    initLock();
    g_mock.otaModeActive = true;
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    reportedLocked = isSafeLocked();
    reportedSeq = getLockTransitionSeq();

    g_mock.currentMillis = 3000;
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_TRUE(reportedLocked);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_EQ(reportedSeq, getLockTransitionSeq());
    ASSERT_EQ(g_mock.cloudNotifyCount, 0);
    return true;
}

// ===== TEST 12: Ordering - RELAY_PIN LOW strictly before notify/log =====
static bool test_ordering_low_before_log_and_notify() {
    initLock();
    g_mock.otaModeActive = false;
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());

    bool reportedLocked = isSafeLocked();
    uint32_t reportedSeq = getLockTransitionSeq();
    g_mock.events.clear();

    g_mock.currentMillis = 3000;
    taskSystemServiceLockStep(reportedLocked, reportedSeq);

    const int lowIdx = findEventIndex("GPIO_LOW");
    const int notifyIdx = findEventIndex("NOTIFY_CLOUD_URGENT");
    ASSERT_NE(lowIdx, -1);
    ASSERT_NE(notifyIdx, -1);
    ASSERT_TRUE(g_mock.events[lowIdx].inSpinlock);
    ASSERT_FALSE(g_mock.events[notifyIdx].inSpinlock);
    ASSERT_TRUE(lowIdx < notifyIdx);

    const int serialIdx = findEventIndex("SERIAL");
    if (serialIdx != -1) {
        ASSERT_TRUE(lowIdx < serialIdx);
        ASSERT_FALSE(g_mock.events[serialIdx].inSpinlock);
    }
    ASSERT_FALSE(hasForbiddenSpinlockEvent());
    return true;
}

// ===== TEST 13: Transition between two service calls with same locked state =====
static bool test_two_service_calls_transition_same_locked_state() {
    initLock();
    g_mock.otaModeActive = false;
    bool reportedLocked = isSafeLocked();
    uint32_t reportedSeq = getLockTransitionSeq();
    ASSERT_TRUE(reportedLocked);

    // Full pulse cycle happens between two taskSystemServiceLockStep calls: true -> false -> true.
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    g_mock.currentMillis = 3000;
    fireSolenoidTimerCallback();
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(isSafeLocked(), reportedLocked);
    ASSERT_NE(getLockTransitionSeq(), reportedSeq);

    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_TRUE(reportedLocked);
    ASSERT_EQ(reportedSeq, getLockTransitionSeq());
    ASSERT_EQ(g_mock.cloudNotifyCount, 1);

    // Subsequent call with no new transition must not notify again.
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_EQ(g_mock.cloudNotifyCount, 1);
    return true;
}

// ===== TEST 14: Sensor unavailable =====
static bool test_sensor_unavailable() {
    initLock();
    ASSERT_FALSE(isLockSensorAvailable());
    ASSERT_EQ(getLockPhysicalState(), LockPhysicalState::Unknown);
    return true;
}

// ===== TEST 15: Mutex create failure -> fail-closed =====
static bool test_mutex_create_failure() {
    g_mock.failMutexCreate = true;
    initLock();
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 16: Mutex take failure and bounded timeout =====
static bool test_mutex_take_failure_and_bounded_timeout() {
    initLock();
    g_mock.failMutexTake = true;
    ASSERT_FALSE(unlockSafe());
    ASSERT_NE(g_mock.lastMutexTakeTimeout, portMAX_DELAY);
    ASSERT_EQ(g_mock.lastMutexTakeTimeout, pdMS_TO_TICKS(5));
    ASSERT_EQ(g_mock.countGpioWrites(RELAY_PIN, HIGH), 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 17: lockSafe() with NULL timer and valid mutex does not call xTimerStop(NULL) =====
static bool test_null_timer_locksafe_safe() {
    g_mock.failTimerCreate = true;
    initLock();
    ASSERT_TRUE(g_mock.mutexCreated);
    ASSERT_FALSE(g_mock.timerCreated);
    lockSafe();
    ASSERT_EQ(g_mock.timerStopCount, 0);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(g_mock.mutexTakeCount, g_mock.mutexGiveCount);
    return true;
}

// ===== TEST 18: Early-tick phase compensation, stale boundary table & deferred Tmr Svc apply =====
static bool test_early_oneshot_callback_tick_phase_and_stale_separation() {
    // Subcase A: with 1ms early tick phase, programming 3001 ticks lands exactly at t=4000 (elapsed=3000);
    // valid one-shot closes to LOW without serviceLock().
    initLock();
    g_mock.tickPhaseEarlyMs = 1;
    g_mock.currentMillis = 1000;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    ASSERT_EQ(g_mock.timerPeriodMs, 3001);
    ASSERT_EQ(g_mock.timerDueAtMs, 4000);

    g_mock.currentMillis = 3999;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 4000;
    ASSERT_TRUE(dispatchDueSolenoidTimer());
    ASSERT_FALSE(g_mock.timerActive);
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());

    g_mock.currentMillis = 4051;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());

    // Subcase B (REVIEW-05 boundary table): stale callback from pulse 1 MUST NOT cut pulse 2
    // at 3000, 3997, 3998, or 3999 ms (ages 2000, 2997, 2998, 2999 ms); due at 4000 closes to LOW.
    const uint32_t staleTimes[] = {3000U, 3997U, 3998U, 3999U};
    for (const uint32_t staleAtMs : staleTimes) {
        g_mock.reset();
        initLock();
        g_mock.currentMillis = 0;
        ASSERT_TRUE(unlockSafe());
        g_mock.failTimerStop = true;
        g_mock.currentMillis = 500;
        lockSafe();
        ASSERT_TRUE(g_mock.timerActive);

        g_mock.failTimerStop = false;
        g_mock.tickPhaseEarlyMs = 1;
        g_mock.currentMillis = 1000;
        ASSERT_TRUE(unlockSafe());
        ASSERT_EQ(g_mock.timerDueAtMs, 4000);

        g_mock.currentMillis = staleAtMs;
        fireSolenoidTimerCallback();
        ASSERT_EQ(g_mock.lastRelayValue, HIGH);
        ASSERT_FALSE(isSafeLocked());

        g_mock.currentMillis = 4000;
        ASSERT_TRUE(dispatchDueSolenoidTimer());
        ASSERT_EQ(g_mock.lastRelayValue, LOW);
        ASSERT_TRUE(isSafeLocked());
    }

    // Subcase C: separate xTimerChangePeriod queue acceptance vs Tmr Svc apply within +50ms tolerance.
    g_mock.reset();
    initLock();
    g_mock.deferTimerCommandApply = true;
    g_mock.currentMillis = 1000;
    ASSERT_TRUE(unlockSafe());
    ASSERT_TRUE(g_mock.timerCommandQueued);
    ASSERT_EQ(g_mock.timerCommandEnqueuedAtMs, 1000);
    ASSERT_FALSE(g_mock.timerActive);

    g_mock.currentMillis = 1015; // simulated 15ms Tmr Svc daemon latency
    ASSERT_TRUE(applyPendingTimerCommands());
    ASSERT_EQ(g_mock.timerCommandAppliedAtMs, 1015);
    ASSERT_EQ(g_mock.timerDueAtMs, 4016);
    ASSERT_TRUE(g_mock.timerDueAtMs <= 4050);

    g_mock.currentMillis = 4015;
    ASSERT_FALSE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);

    g_mock.currentMillis = 4016;
    ASSERT_TRUE(dispatchDueSolenoidTimer());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

int main() {
    printf("=== SS-P0-01 Host Real Driver Tests ===\n");

    RUN_TEST(test_timer_create_failure);
    RUN_TEST(test_timer_reset_failure);
    RUN_TEST(test_timer_stop_failure_and_stale_callback);
    RUN_TEST(test_old_timer_stop_race);
    RUN_TEST(test_arm_cancel_by_locksafe_and_inhibit);
    RUN_TEST(test_arm_delay_shorten_and_budget_exhausted);
    RUN_TEST(test_early_locksafe_new_pulse);
    RUN_TEST(test_millis_wraparound);
    RUN_TEST(test_rearm_during_high_no_extend);
    RUN_TEST(test_alarm_locksafe_priority_and_spinlock_discipline);
    RUN_TEST(test_timer_delay_tasksystem_ota_branches);
    RUN_TEST(test_ordering_low_before_log_and_notify);
    RUN_TEST(test_two_service_calls_transition_same_locked_state);
    RUN_TEST(test_sensor_unavailable);
    RUN_TEST(test_mutex_create_failure);
    RUN_TEST(test_mutex_take_failure_and_bounded_timeout);
    RUN_TEST(test_null_timer_locksafe_safe);
    RUN_TEST(test_early_oneshot_callback_tick_phase_and_stale_separation);

    printf("\n=== SUMMARY ===\n");
    printf("Run: %d, Passed: %d, Failed: %d\n", g_testsRun, g_testsPassed, g_testsFailed);

    return (g_testsFailed == 0) ? 0 : 1;
}
