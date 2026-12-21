#include "photo_heap_probe.h"

#if defined(PHOTO_HEAP_PROBE) && PHOTO_HEAP_PROBE
#include <Arduino.h>
#include <algorithm>
#include "esp_heap_caps.h"
#include "esp_timer.h"

namespace
{
constexpr uint32_t kInternal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr uint32_t kPsram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr uint32_t kSampleIntervalMs = 5;
constexpr size_t kPhaseCount = static_cast<size_t>(PhotoHeapPhase::Count);

struct HeapSample
{
    size_t internal;
    size_t largest;
    size_t psram;
};

struct Window
{
    bool active = false;
    int64_t startedUs = 0;
    HeapSample baseline{};
    HeapSample minimum{};
    size_t samples = 0;
    size_t overlapSamples = 0;
    size_t overlapLargest = 0;
};

Window windows[kPhaseCount];
portMUX_TYPE probeLock = portMUX_INITIALIZER_UNLOCKED;
uint32_t generation = 0;
bool probeReady = false;

Window& windowFor(PhotoHeapPhase phase)
{
    return windows[static_cast<size_t>(phase)];
}

HeapSample readHeap()
{
    return {heap_caps_get_free_size(kInternal),
            heap_caps_get_largest_free_block(kInternal),
            heap_caps_get_free_size(kPsram)};
}

void accumulate(HeapSample& minimum, const HeapSample& sample)
{
    minimum.internal = std::min(minimum.internal, sample.internal);
    minimum.largest = std::min(minimum.largest, sample.largest);
    minimum.psram = std::min(minimum.psram, sample.psram);
}

void sampleActiveWindows(void*)
{
    for (;;)
    {
        portENTER_CRITICAL(&probeLock);
        const uint32_t before = generation;
        const bool camera = windowFor(PhotoHeapPhase::Camera).active;
        const bool tls = windowFor(PhotoHeapPhase::FirebaseAuth).active ||
                         windowFor(PhotoHeapPhase::FirebaseRest).active;
        portEXIT_CRITICAL(&probeLock);

        if (camera || tls)
        {
            const HeapSample sample = readHeap();
            portENTER_CRITICAL(&probeLock);
            // Discard samples that straddle a window boundary on either core.
            if (before == generation)
            {
                for (Window& window : windows)
                {
                    if (!window.active) continue;
                    accumulate(window.minimum, sample);
                    ++window.samples;
                    if (camera && tls)
                    {
                        window.overlapLargest = window.overlapSamples == 0
                            ? sample.largest : std::min(window.overlapLargest, sample.largest);
                        ++window.overlapSamples;
                    }
                }
            }
            portEXIT_CRITICAL(&probeLock);
        }
        vTaskDelay(pdMS_TO_TICKS(kSampleIntervalMs) > 0 ? pdMS_TO_TICKS(kSampleIntervalMs) : 1);
    }
}
}

void startPhotoHeapProbe()
{
    probeReady = xTaskCreate(sampleActiveWindows, "photo_heap", 3072, nullptr, 1, nullptr) == pdPASS;
    Serial.println(probeReady ? "[HEAP] probe=ready" : "[HEAP] probe=task_create_failed");
}

PhotoHeapWindow::PhotoHeapWindow(PhotoHeapPhase phase, const char* label, size_t requestBytes)
    : phase(phase), label(label), requestBytes(requestBytes)
{
    if (!probeReady) return;
    const HeapSample initial = readHeap();
    const int64_t startedUs = esp_timer_get_time();
    portENTER_CRITICAL(&probeLock);
    Window& window = windowFor(phase);
    if (!window.active)
    {
        window = Window{};
        window.active = active = true;
        window.startedUs = startedUs;
        window.baseline = window.minimum = initial;
        ++generation;
    }
    portEXIT_CRITICAL(&probeLock);
}

PhotoHeapWindow::~PhotoHeapWindow()
{
    if (!active) return;
    const int64_t endedUs = esp_timer_get_time();
    const HeapSample end = readHeap();
    portENTER_CRITICAL(&probeLock);
    Window& window = windowFor(phase);
    accumulate(window.minimum, end);
    const Window result = window;
    window.active = false;
    ++generation;
    portEXIT_CRITICAL(&probeLock);

    Serial.printf("[HEAP] phase=%s start_us=%lld end_us=%lld http=%d request_B=%zu "
                  "internal_start_B=%zu internal_min_B=%zu largest_min_B=%zu "
                  "psram_min_B=%zu samples=%zu overlap_samples=%zu overlap_largest_min_B=%zu\n",
                  label, static_cast<long long>(result.startedUs), static_cast<long long>(endedUs),
                  httpStatus, requestBytes, result.baseline.internal, result.minimum.internal,
                  result.minimum.largest, result.minimum.psram, result.samples,
                  result.overlapSamples, result.overlapLargest);
}
#endif
