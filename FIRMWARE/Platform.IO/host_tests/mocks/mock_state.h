#ifndef MOCK_STATE_H
#define MOCK_STATE_H

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Global mock state for host tests
struct MockState {
    // Time simulation
    uint32_t currentMillis = 0;

    // GPIO tracking
    struct GpioWrite {
        uint8_t pin;
        uint8_t value;
        uint32_t atMs;
        bool inSpinlock;
    };
    std::vector<GpioWrite> gpioWrites;
    int lastRelayValue = -1;

    // Spinlock tracking
    int spinlockDepth = 0;
    bool inCriticalSection() const { return spinlockDepth > 0; }
    bool initDone = false;

    // Mutex tracking
    bool mutexCreated = false;
    bool mutexHeld = false;
    int mutexTakeCount = 0;
    int mutexGiveCount = 0;
    int mutexTryTakeFailedCount = 0;
    uint32_t lastMutexTakeTimeout = 0;
    bool failMutexCreate = false;
    bool failMutexTake = false;

    // Timer tracking
    bool timerCreated = false;
    bool timerActive = false;
    bool deferTimerCommandApply = false;
    bool timerCommandQueued = false;
    uint32_t timerPeriodMs = 0;
    uint32_t pendingTimerPeriodMs = 0;
    uint32_t timerCommandEnqueuedAtMs = 0;
    uint32_t timerCommandAppliedAtMs = 0;
    uint32_t timerProgrammedAtMs = 0;
    uint32_t timerDueAtMs = 0;
    uint32_t tickPhaseEarlyMs = 0;
    void* savedTimerHandle = nullptr;
    void (*savedTimerCallback)(void*) = nullptr;
    int timerCreateCount = 0;
    int timerProgramCount = 0;
    int timerResetCount = 0;
    int timerStopCount = 0;
    bool failTimerCreate = false;
    bool failTimerChangePeriod = false;
    bool failTimerReset = false;
    bool failTimerStop = false;

    // System/task tracking
    bool otaModeActive = false;
    int cloudNotifyCount = 0;

    // Event order recording
    struct Event {
        std::string name;
        uint32_t atMs;
        bool inSpinlock;
    };
    std::vector<Event> events;

    // Serial output capture
    std::vector<std::string> serialOutput;

    // One-shot concurrency/fault injection hooks
    std::function<void()> onTimerResetHook;
    std::function<void()> onTimerStopAttemptHook;
    std::function<void()> onPortExitCriticalHook;

    void reset() {
        currentMillis = 0;
        gpioWrites.clear();
        lastRelayValue = -1;
        spinlockDepth = 0;
        initDone = false;
        mutexCreated = false;
        mutexHeld = false;
        mutexTakeCount = 0;
        mutexGiveCount = 0;
        mutexTryTakeFailedCount = 0;
        lastMutexTakeTimeout = 0;
        failMutexCreate = false;
        failMutexTake = false;
        timerCreated = false;
        timerActive = false;
        deferTimerCommandApply = false;
        timerCommandQueued = false;
        timerPeriodMs = 0;
        pendingTimerPeriodMs = 0;
        timerCommandEnqueuedAtMs = 0;
        timerCommandAppliedAtMs = 0;
        timerProgrammedAtMs = 0;
        timerDueAtMs = 0;
        tickPhaseEarlyMs = 0;
        savedTimerHandle = nullptr;
        savedTimerCallback = nullptr;
        timerCreateCount = 0;
        timerProgramCount = 0;
        timerResetCount = 0;
        timerStopCount = 0;
        failTimerCreate = false;
        failTimerChangePeriod = false;
        failTimerReset = false;
        failTimerStop = false;
        otaModeActive = false;
        cloudNotifyCount = 0;
        events.clear();
        serialOutput.clear();
        onTimerResetHook = nullptr;
        onTimerStopAttemptHook = nullptr;
        onPortExitCriticalHook = nullptr;
    }

    void recordEvent(const char* name, bool inSpinlock) {
        events.push_back({name, currentMillis, inSpinlock});
    }

    void recordGpioWrite(uint8_t pin, uint8_t value, bool inSpinlock) {
        gpioWrites.push_back({pin, value, currentMillis, inSpinlock});
        if (pin == 2) {
            lastRelayValue = value;
            recordEvent(value == 1 ? "GPIO_HIGH" : "GPIO_LOW", inSpinlock);
        }
    }

    int countGpioWrites(uint8_t pin, uint8_t value) const {
        int count = 0;
        for (const auto& w : gpioWrites) {
            if (w.pin == pin && w.value == value) {
                ++count;
            }
        }
        return count;
    }

    void recordSerial(const char* msg) {
        serialOutput.push_back(msg);
        recordEvent("SERIAL", inCriticalSection());
    }
};

extern MockState g_mock;

#endif // MOCK_STATE_H
