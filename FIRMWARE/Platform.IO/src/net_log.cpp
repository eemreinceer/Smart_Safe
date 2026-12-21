#include "net_log.h"
#include "config.h"

#include <Arduino.h>
#include <driver/uart.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

#if NET_LOG_ENABLE
#include <WiFi.h>
#include "wifi_manager.h"

namespace {
constexpr size_t kRingSize = 2048;
constexpr size_t kChunkSize = 256;

uint8_t s_ring[kRingSize];
uint32_t s_writeTotal = 0;
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

WiFiServer s_server(NET_LOG_PORT);
WiFiClient s_client;
bool s_serverStarted = false;
volatile bool s_paused = false;
uint32_t s_clientReadTotal = 0;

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
} // namespace
#endif

extern "C" int __real_uart_write_bytes(uart_port_t uart_num, const void* src, size_t size);
extern "C" int __wrap_uart_write_bytes(uart_port_t uart_num, const void* src, size_t size)
{
    const int written = __real_uart_write_bytes(uart_num, src, size);
#if NET_LOG_ENABLE
    if (uart_num == UART_NUM_0 && src != nullptr && size > 0 && !xPortInIsrContext())
    {
        ringAppend(static_cast<const uint8_t*>(src), size);
    }
#endif
    return written;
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

    // Read-only stream: discard any incoming bytes so RX buffers never back up.
    while (s_client.available() > 0)
    {
        (void)s_client.read();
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
