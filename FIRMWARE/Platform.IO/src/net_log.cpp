#include "net_log.h"
#include "config.h"

#include <Arduino.h>
#include <driver/uart.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

#if NET_LOG_ENABLE
#include <WiFi.h>
#include "wifi_manager.h"
#endif

namespace {
constexpr size_t kRingSize = 3072;

uint8_t s_ring[kRingSize];
uint32_t s_writeTotal = 0;
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

void ringAppend(const uint8_t* data, size_t size)
{
    portENTER_CRITICAL(&s_mux);
    for (size_t i = 0; i < size; ++i)
    {
        s_ring[s_writeTotal % kRingSize] = data[i];
        ++s_writeTotal;
    }
    portEXIT_CRITICAL(&s_mux);
}

#if NET_LOG_ENABLE
constexpr size_t kChunkSize = 256;
WiFiServer s_server(NET_LOG_PORT);
WiFiClient s_client;
bool s_serverStarted = false;
volatile bool s_paused = false;
uint32_t s_clientReadTotal = 0;
#endif
} // namespace

extern "C" int __real_uart_write_bytes(uart_port_t uart_num, const void* src, size_t size);
extern "C" int __wrap_uart_write_bytes(uart_port_t uart_num, const void* src, size_t size)
{
    const int written = __real_uart_write_bytes(uart_num, src, size);
    if (uart_num == UART_NUM_0 && src != nullptr && size > 0 && !xPortInIsrContext())
    {
        ringAppend(static_cast<const uint8_t*>(src), size);
    }
    return written;
}

size_t netLogCopyRecent(char* outBuf, size_t maxLen)
{
    if (!outBuf || maxLen == 0) return 0;
    if (maxLen == 1)
    {
        outBuf[0] = '\0';
        return 0;
    }

    const size_t cap = maxLen - 1;
    size_t copied = 0;

    portENTER_CRITICAL(&s_mux);
    const uint32_t total = s_writeTotal;
    const size_t avail = (total > kRingSize) ? kRingSize : static_cast<size_t>(total);
    const size_t take = (avail > cap) ? cap : avail;
    const uint32_t start = total - static_cast<uint32_t>(take);
    for (size_t i = 0; i < take; ++i)
    {
        const uint8_t b = s_ring[(start + static_cast<uint32_t>(i)) % kRingSize];
        if (b == '\n' || b == '\r' || b == '\t' || (b >= 0x20 && b <= 0x7E))
        {
            outBuf[copied++] = static_cast<char>(b);
        }
        else if (b >= 0x80)
        {
            outBuf[copied++] = static_cast<char>(b);
        }
    }
    portEXIT_CRITICAL(&s_mux);

    outBuf[copied] = '\0';
    return copied;
}

#if NET_LOG_ENABLE

void initNetLog()
{
    // Ring capture starts from boot via __wrap_uart_write_bytes.
    // TCP server starts lazily in handleNetLog() once Wi-Fi connects.
}

void pauseNetLog(bool paused)
{
    s_paused = paused;
    if (paused)
    {
        if (s_client) s_client.stop();
        if (s_serverStarted)
        {
            s_server.end();
            s_serverStarted = false;
        }
    }
}

void handleNetLog()
{
    if (!wifiIsConnected())
    {
        if (s_serverStarted)
        {
            if (s_client) s_client.stop();
            s_server.end();
            s_serverStarted = false;
        }
        return;
    }

    if (!s_serverStarted)
    {
        s_server.begin(NET_LOG_PORT);
        s_server.setNoDelay(true);
        s_serverStarted = true;
        Serial.printf("[NETLOG] TCP log hazir: %s:%u\n",
                      WiFi.localIP().toString().c_str(),
                      static_cast<unsigned>(NET_LOG_PORT));
    }

    if (s_paused) return;

    if (s_server.hasClient())
    {
        WiFiClient incoming = s_server.available();
        if (incoming)
        {
            if (s_client) s_client.stop();
            s_client = incoming;
            s_client.setNoDelay(true);
            s_client.setTimeout(1);

            portENTER_CRITICAL(&s_mux);
            const uint32_t total = s_writeTotal;
            portEXIT_CRITICAL(&s_mux);
            s_clientReadTotal = (total > kRingSize) ? (total - kRingSize) : 0;
        }
    }

    if (!s_client) return;
    if (!s_client.connected())
    {
        s_client.stop();
        return;
    }

    // Read-only stream: discard up to 64 bytes; disconnect flooding clients to protect WDT.
    int drained = 0;
    while (s_client.available() > 0 && drained < 64)
    {
        (void)s_client.read();
        ++drained;
    }
    if (s_client.available() > 0)
    {
        s_client.stop();
        return;
    }

    uint8_t chunk[kChunkSize];
    size_t toCopy = 0;

    portENTER_CRITICAL(&s_mux);
    uint32_t available = s_writeTotal - s_clientReadTotal;
    if (available > kRingSize)
    {
        s_clientReadTotal = s_writeTotal - kRingSize;
        available = kRingSize;
    }
    toCopy = (available > kChunkSize) ? kChunkSize : static_cast<size_t>(available);
    for (size_t i = 0; i < toCopy; ++i)
    {
        chunk[i] = s_ring[(s_clientReadTotal + i) % kRingSize];
    }
    portEXIT_CRITICAL(&s_mux);

    if (toCopy > 0)
    {
        const size_t sent = s_client.write(chunk, toCopy);
        if (sent == 0)
        {
            s_client.stop();
        }
        else
        {
            s_clientReadTotal += static_cast<uint32_t>(sent);
        }
    }
}

#else

void initNetLog() {}
void handleNetLog() {}
void pauseNetLog(bool) {}

#endif
