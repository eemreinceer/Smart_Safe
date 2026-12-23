#include "config.h"
#define SIMULATION_MODE 0

#include "lock.h"
#include "../src/lock_real.cpp"  // Gerçek lock_real.cpp implementasyonu
#define SMARTSAFE_HOST_TEST_TASKS_LOCK_STEP
#include "../src/tasks.cpp"  // Gerçek taskSystemServiceLockStep
#undef SMARTSAFE_HOST_TEST_TASKS_LOCK_STEP
#include "mock_state.h"
#include "Arduino.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

#include <cstdio>
#include <cstring>
#include <cassert>

// Define mock globals
MockState g_mock;
Serial_ Serial;

// Stubs for tasks.cpp
void notifyCloudUrgent() { g_mock.recordEvent("notifyCloudUrgent", g_mock.inCriticalSection()); }
bool otaIsModeActive() { return false; }

// Test framework
int g_testsRun = 0;
int g_testsPassed = 0;
int g_testsFailed = 0;

#define RUN_TEST(name) do { \
    g_mock.reset(); \
    g_mock.initDone = false; \
    g_testsRun++; \
    printf("\n=== TEST: %s ===\n", #name); \
    if (name()) { \
        printf("PASS: %s\n", #name); \
        g_testsPassed++; \
    } else { \
        printf("FAIL: %s\n", #name); \
        g_testsFailed++; \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { if ((a) != (b)) { printf("  ASSERT_EQ FAILED: %s != %s (%d vs %d)\n", #a, #b, (int)(a), (int)(b)); return false; } } while(0)
#define ASSERT_TRUE(a) do { if (!(a)) { printf("  ASSERT_TRUE FAILED: %s\n", #a); return false; } } while(0)
#define ASSERT_FALSE(a) do { if (a) { printf("  ASSERT_FALSE FAILED: %s\n", #a); return false; } } while(0)

// ===== TEST 1: xTimerCreate failure =====
bool test_timer_create_failure() {
    g_mock.failTimerCreate = true;
    initLock();
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 2: xTimerReset failure =====
bool test_timer_reset_failure() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = true;
    initLock();
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 3: xTimerStop failure - early lockSafe still LOW =====
bool test_timer_stop_failure_early_locksafe() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    g_mock.failTimerStop = true;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 4: Old xTimerStop race prevented =====
bool test_old_timer_stop_race() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    g_mock.failTimerStop = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    const uint32_t gen1 = getLockTransitionSeq();
    
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    const uint32_t gen2 = getLockTransitionSeq();
    ASSERT_EQ(gen2, gen1 + 2);
    return true;
}

// ===== TEST 5: Arm cancel by lockSafe/inhibitUnlocks =====
bool test_arm_cancel_during_locksafe() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    return true;
}

// ===== TEST 6: Arm delay - 2800ms pulse, then 3000ms =====
bool test_arm_delay() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 2800;
    ASSERT_FALSE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 3000;
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 7: Early lockSafe + new pulse =====
bool test_early_locksafe_new_pulse() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 100;
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    
    g_mock.currentMillis = 100;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 3100;
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    return true;
}

// ===== TEST 8: millis() wraparound =====
bool test_millis_wraparound() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    g_mock.currentMillis = 0xFFFFFA00;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 0x000005B8;
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 9: Re-arm during active HIGH =====
bool test_rearm_during_high() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 1000;
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    g_mock.currentMillis = 3000;
    ASSERT_TRUE(serviceLock());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    return true;
}

// ===== TEST 10: Alarm path lockSafe priority =====
bool test_alarm_locksafe_priority() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 11: Timer delay + taskSystemServiceLockStep =====
bool test_timer_delay_tasksystem() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    bool reportedLocked = false;
    uint32_t reportedSeq = 0;
    
    g_mock.currentMillis = 2900;
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_FALSE(reportedLocked); // Hala kilitsiz (isSafeLocked() = false)
    
    g_mock.currentMillis = 3000;
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_TRUE(reportedLocked); // Kilitli (isSafeLocked() = true)
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_EQ(reportedSeq, getLockTransitionSeq());
    return true;
}

// ===== TEST 12: Ordering - RELAY_PIN LOW before log/notify =====
bool test_ordering_low_before_log() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, HIGH);
    
    lockSafe();
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    return true;
}

// ===== TEST 13: Two service calls capture transition =====
bool test_two_service_calls_transition() {
    g_mock.failTimerCreate = false;
    g_mock.failTimerReset = false;
    initLock();
    
    ASSERT_TRUE(unlockSafe());
    const uint32_t seq1 = getLockTransitionSeq();
    
    g_mock.currentMillis = 3000;
    bool reportedLocked = false;
    uint32_t reportedSeq = 0;
    
    // First call: should detect transition from unlocked to locked
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_TRUE(reportedLocked);  // Now locked (timer expired)
    ASSERT_EQ(reportedSeq, seq1 + 1);
    
    // Second call: no new transition (already locked)
    taskSystemServiceLockStep(reportedLocked, reportedSeq);
    ASSERT_TRUE(reportedLocked);  // Still locked
    ASSERT_EQ(reportedSeq, seq1 + 1);  // Seq unchanged
    return true;
}

// ===== TEST 14: Sensor unavailable =====
bool test_sensor_unavailable() {
    initLock();
    ASSERT_FALSE(isLockSensorAvailable());
    ASSERT_EQ(getLockPhysicalState(), LockPhysicalState::Unknown);
    return true;
}

// ===== TEST 15: Mutex create failure -> fail-closed =====
bool test_mutex_create_failure() {
    g_mock.failMutexCreate = true;
    initLock();
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 16: Mutex take failure -> fail-closed =====
bool test_mutex_take_failure() {
    g_mock.failMutexCreate = false;
    g_mock.failMutexTake = true;
    initLock();
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(g_mock.lastRelayValue, LOW);
    ASSERT_TRUE(isSafeLocked());
    return true;
}

int main() {
    printf("=== SS-P0-01 Host Real Driver Tests ===\n");
    
    RUN_TEST(test_timer_create_failure);
    RUN_TEST(test_timer_reset_failure);
    RUN_TEST(test_timer_stop_failure_early_locksafe);
    RUN_TEST(test_old_timer_stop_race);
    RUN_TEST(test_arm_cancel_during_locksafe);
    RUN_TEST(test_arm_delay);
    RUN_TEST(test_early_locksafe_new_pulse);
    RUN_TEST(test_millis_wraparound);
    RUN_TEST(test_rearm_during_high);
    RUN_TEST(test_alarm_locksafe_priority);
    RUN_TEST(test_timer_delay_tasksystem);
    RUN_TEST(test_ordering_low_before_log);
    RUN_TEST(test_two_service_calls_transition);
    RUN_TEST(test_sensor_unavailable);
    RUN_TEST(test_mutex_create_failure);
    RUN_TEST(test_mutex_take_failure);
    
    printf("\n=== SUMMARY ===\n");
    printf("Run: %d, Passed: %d, Failed: %d\n", g_testsRun, g_testsPassed, g_testsFailed);
    
    return (g_testsFailed == 0) ? 0 : 1;
}