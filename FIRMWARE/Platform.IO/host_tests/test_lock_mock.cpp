#ifndef SIMULATION_MODE
#define SIMULATION_MODE 1
#endif

#include "config.h"
#include "lock.h"
#include "mock_state.h"
#include "Arduino.h"
#include "../src/lock_mock.cpp"

#include <cstdio>

// Define mock globals
MockState g_mock;
Serial_ Serial;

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

// ===== TEST 1: Basic unlock/lock cycle =====
static bool test_basic_cycle() {
    initLock();
    ASSERT_TRUE(isSafeLocked());

    ASSERT_TRUE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());

    lockSafe();
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 2: Inhibit unlocks =====
static bool test_inhibit_unlocks() {
    initLock();
    inhibitUnlocks();
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 3: Double unlock fails =====
static bool test_double_unlock_fails() {
    initLock();
    ASSERT_TRUE(unlockSafe());
    ASSERT_FALSE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());
    return true;
}

// ===== TEST 4: Real Faz 1->3 arm cancel by lockSafe() =====
static bool test_arm_cancel_by_locksafe() {
    initLock();
    const uint32_t seqBefore = getLockTransitionSeq();
    g_mock.onPortExitCriticalHook = []() {
        lockSafe();
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(getLockTransitionSeq(), seqBefore + 1);
    return true;
}

// ===== TEST 5: Real Faz 1->3 arm cancel by inhibitUnlocks() =====
static bool test_arm_cancel_by_inhibit() {
    initLock();
    g_mock.onPortExitCriticalHook = []() {
        inhibitUnlocks();
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 6: Arm delay (+200ms shortens to 2800ms; +3000ms budgetExhausted fail-closed) =====
static bool test_arm_delay_shorten_and_budget_exhausted() {
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onPortExitCriticalHook = []() {
        g_mock.currentMillis += 200;
    };
    ASSERT_TRUE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 3999;
    ASSERT_FALSE(serviceLock());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 4000;
    ASSERT_TRUE(serviceLock());
    ASSERT_TRUE(isSafeLocked());

    // +3000ms arm delay -> budgetExhausted fail-closed
    g_mock.reset();
    initLock();
    g_mock.currentMillis = 1000;
    g_mock.onPortExitCriticalHook = []() {
        g_mock.currentMillis += 3000;
    };
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(isSafeLocked());
    ASSERT_FALSE(serviceLock());
    return true;
}

// ===== TEST 7: Deadline enforcement (3000ms) =====
static bool test_deadline_enforcement() {
    initLock();
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 2999;
    ASSERT_FALSE(serviceLock());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 3000;
    ASSERT_TRUE(serviceLock());
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 8: No deadline extension on re-arm =====
static bool test_no_deadline_extension() {
    initLock();
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());

    g_mock.currentMillis = 1000;
    ASSERT_FALSE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 2999;
    ASSERT_FALSE(serviceLock());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 3000;
    ASSERT_TRUE(serviceLock());
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 9: millis() wraparound =====
static bool test_millis_wraparound() {
    initLock();
    g_mock.currentMillis = 0xFFFFFA00U;
    ASSERT_TRUE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 0x000005B7U;
    ASSERT_FALSE(serviceLock());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 0x000005B8U;
    ASSERT_TRUE(serviceLock());
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 10: Early lockSafe then new pulse gets full 3000ms =====
static bool test_early_locksafe_new_pulse() {
    initLock();
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());

    g_mock.currentMillis = 100;
    lockSafe();
    ASSERT_TRUE(isSafeLocked());

    g_mock.currentMillis = 100;
    ASSERT_TRUE(unlockSafe());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 3099;
    ASSERT_FALSE(serviceLock());
    ASSERT_FALSE(isSafeLocked());

    g_mock.currentMillis = 3100;
    ASSERT_TRUE(serviceLock());
    ASSERT_TRUE(isSafeLocked());
    return true;
}

// ===== TEST 11: Alarm path lockSafe closes immediately and advances seq =====
static bool test_alarm_path() {
    initLock();
    const uint32_t seq0 = getLockTransitionSeq();
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(getLockTransitionSeq(), seq0 + 1);

    lockSafe();
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(getLockTransitionSeq(), seq0 + 2);
    ASSERT_FALSE(serviceLock());
    return true;
}

// ===== TEST 12: Transition sequence increments only on real transitions =====
static bool test_transition_sequence() {
    initLock();
    const uint32_t seq0 = getLockTransitionSeq();

    lockSafe(); // Already locked, not arming: seq must not increment.
    ASSERT_EQ(getLockTransitionSeq(), seq0);

    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(getLockTransitionSeq(), seq0 + 1);

    lockSafe();
    ASSERT_EQ(getLockTransitionSeq(), seq0 + 2);

    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(getLockTransitionSeq(), seq0 + 3);
    return true;
}

// ===== TEST 13: Sensor unavailable =====
static bool test_sensor_unavailable() {
    initLock();
    ASSERT_FALSE(isLockSensorAvailable());
    ASSERT_EQ(getLockPhysicalState(), LockPhysicalState::Unknown);
    return true;
}

// ===== TEST 14: serviceLock returns true only once per expiry =====
static bool test_service_lock_returns_transition() {
    initLock();
    g_mock.currentMillis = 0;
    ASSERT_TRUE(unlockSafe());

    g_mock.currentMillis = 2999;
    ASSERT_FALSE(serviceLock());

    g_mock.currentMillis = 3000;
    ASSERT_TRUE(serviceLock());

    g_mock.currentMillis = 3500;
    ASSERT_FALSE(serviceLock());
    return true;
}

// ===== TEST 15: Real-driver parity check (deadline + seq + inhibit + no-extend) =====
static bool test_parity_contract() {
    initLock();
    const uint32_t s0 = getLockTransitionSeq();
    g_mock.currentMillis = 500;
    ASSERT_TRUE(unlockSafe());
    ASSERT_EQ(getLockTransitionSeq(), s0 + 1);

    g_mock.currentMillis = 1500;
    ASSERT_FALSE(unlockSafe());
    ASSERT_EQ(getLockTransitionSeq(), s0 + 1);

    g_mock.currentMillis = 3500;
    ASSERT_TRUE(serviceLock());
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(getLockTransitionSeq(), s0 + 2);

    inhibitUnlocks();
    ASSERT_FALSE(unlockSafe());
    ASSERT_TRUE(isSafeLocked());
    ASSERT_EQ(getLockTransitionSeq(), s0 + 2);
    return true;
}

int main() {
    printf("=== SS-P0-01 Host Mock Driver Tests ===\n");

    RUN_TEST(test_basic_cycle);
    RUN_TEST(test_inhibit_unlocks);
    RUN_TEST(test_double_unlock_fails);
    RUN_TEST(test_arm_cancel_by_locksafe);
    RUN_TEST(test_arm_cancel_by_inhibit);
    RUN_TEST(test_arm_delay_shorten_and_budget_exhausted);
    RUN_TEST(test_deadline_enforcement);
    RUN_TEST(test_no_deadline_extension);
    RUN_TEST(test_millis_wraparound);
    RUN_TEST(test_early_locksafe_new_pulse);
    RUN_TEST(test_alarm_path);
    RUN_TEST(test_transition_sequence);
    RUN_TEST(test_sensor_unavailable);
    RUN_TEST(test_service_lock_returns_transition);
    RUN_TEST(test_parity_contract);

    printf("\n=== SUMMARY ===\n");
    printf("Run: %d, Passed: %d, Failed: %d\n", g_testsRun, g_testsPassed, g_testsFailed);

    return (g_testsFailed == 0) ? 0 : 1;
}
