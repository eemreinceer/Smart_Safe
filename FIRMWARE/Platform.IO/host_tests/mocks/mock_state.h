#ifndef MOCK_STATE_H
#define MOCK_STATE_H

#include <cstdint>
#include <vector>
#include <string>

// Global mock state for host tests
struct MockState {
    // Time simulation
    uint32_t currentMillis = 0;
    uint32_t millisIncrement = 1;

    // GPIO tracking
    struct GpioWrite { uint8_t pin; uint8_t value; uint32_t atMs; bool inSpinlock; };
    std::vector<GpioWrite> gpioWrites;
    int lastRelayValue = -1;

    // Spinlock tracking
    int spinlockDepth = 0;
    bool inCriticalSection() const { return spinlockDepth > 0; }
    bool initDone = false;

    // Mutex tracking
    bool mutexCreated = false;
    int mutexTakeCount = 0;
    int mutexGiveCount = 0;
    bool failMutexCreate = false;
    bool failMutexTake = false;

    // Timer tracking
    bool timerCreated = false;
    int timerResetCount = 0;
    int timerStopCount = 0;
    bool failTimerCreate = false;
    bool failTimerReset = false;
    bool failTimerStop = false;
    bool delayedCallback = false;
    uint32_t callbackDelayMs = 0;

    // Event order recording
    struct Event { const char* name; uint32_t atMs; bool inSpinlock; };
    std::vector<Event> events;

    // Serial output capture
    std::vector<std::string> serialOutput;

    void reset() {
        currentMillis = 0;
        gpioWrites.clear();
        lastRelayValue = -1;
        spinlockDepth = 0;
        mutexCreated = false;
        mutexTakeCount = 0;
        mutexGiveCount = 0;
        failMutexCreate = false;
        failMutexTake = false;
        timerCreated = false;
        timerResetCount = 0;
        timerStopCount = 0;
        failTimerCreate = false;
        failTimerReset = false;
        failTimerStop = false;
        delayedCallback = false;
        callbackDelayMs = 0;
        events.clear();
        serialOutput.clear();
    }

    void recordEvent(const char* name, bool inSpinlock) {
        events.push_back({name, currentMillis, inSpinlock});
    }

    void recordGpioWrite(uint8_t pin, uint8_t value, bool inSpinlock) {
        gpioWrites.push_back({pin, value, currentMillis, inSpinlock});
        lastRelayValue = value;
    }

    void recordSerial(const char* msg) {
        serialOutput.push_back(msg);
    }
};

extern MockState g_mock;

#endif // MOCK_STATE_H