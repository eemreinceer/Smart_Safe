#ifndef ARDUINO_H
#define ARDUINO_H

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "mock_state.h"

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

inline void pinMode(uint8_t pin, uint8_t mode) {
    (void)pin;
    (void)mode;
}

inline void digitalWrite(uint8_t pin, uint8_t val) {
    g_mock.recordGpioWrite(pin, val, g_mock.inCriticalSection());
    // Allow initial RELAY_PIN LOW during initLock before first spinlock write.
    if (pin == 2 && !g_mock.inCriticalSection() && g_mock.initDone) {
        fprintf(stderr, "ASSERTION FAILED: digitalWrite(RELAY_PIN) called outside spinlock!\n");
        abort();
    }
    if (pin == 2 && g_mock.inCriticalSection()) {
        g_mock.initDone = true;
    }
}

inline int digitalRead(uint8_t pin) {
    (void)pin;
    return LOW;
}

inline unsigned long millis() {
    return g_mock.currentMillis;
}

inline void delay(uint32_t ms) {
    if (g_mock.inCriticalSection()) {
        fprintf(stderr, "ASSERTION FAILED: delay() called inside spinlock!\n");
        abort();
    }
    g_mock.currentMillis += ms;
}

inline void delayMicroseconds(uint32_t us) {
    (void)us;
}

class Serial_ {
public:
    void begin(unsigned long) {}
    void println(const char* s) {
        if (g_mock.inCriticalSection()) {
            fprintf(stderr, "ASSERTION FAILED: Serial.println() called inside spinlock!\n");
            abort();
        }
        g_mock.recordSerial(s);
    }
    void printf(const char* fmt, ...) {
        if (g_mock.inCriticalSection()) {
            fprintf(stderr, "ASSERTION FAILED: Serial.printf() called inside spinlock!\n");
            abort();
        }
        char buf[256];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        g_mock.recordSerial(buf);
    }
    void print(const char* s) {
        if (g_mock.inCriticalSection()) {
            fprintf(stderr, "ASSERTION FAILED: Serial.print() called inside spinlock!\n");
            abort();
        }
        g_mock.recordSerial(s);
    }
    int available() { return 0; }
    int read() { return -1; }
};

extern Serial_ Serial;

#define portMUX_TYPE int
#define portMUX_INITIALIZER_UNLOCKED 0

inline void portENTER_CRITICAL(portMUX_TYPE* mux) {
    (void)mux;
    g_mock.spinlockDepth++;
}

inline void portEXIT_CRITICAL(portMUX_TYPE* mux) {
    (void)mux;
    if (g_mock.spinlockDepth > 0) {
        g_mock.spinlockDepth--;
    }
    if (g_mock.spinlockDepth == 0 && g_mock.onPortExitCriticalHook) {
        auto hook = std::move(g_mock.onPortExitCriticalHook);
        g_mock.onPortExitCriticalHook = nullptr;
        hook();
    }
}

#endif // ARDUINO_H
