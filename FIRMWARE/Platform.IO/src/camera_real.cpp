#include "config.h"

#if !SIMULATION_MODE

#include <Arduino.h>
#include "camera.h"
#include "photo_heap_probe.h"
#include "esp_camera.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mbedtls/base64.h"

SemaphoreHandle_t cameraMutex;
static bool       cameraReady  = false;
static int        camFailCount = 0;
static int64_t    qualityChangedAtUs = 0;
constexpr size_t kMaxEncodedPhotoBytes = 80 * 1024;
constexpr char kPhotoPrefix[] = "data:image/jpeg;base64,";
constexpr size_t kPhotoPrefixLen = sizeof(kPhotoPrefix) - 1;
constexpr size_t kMaxJpegBytes = ((kMaxEncodedPhotoBytes - kPhotoPrefixLen) / 4) * 3;

static bool cameraInit()
{
    camera_config_t config{};

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;

    config.pin_d0    = 5;
    config.pin_d1    = 18;
    config.pin_d2    = 19;
    config.pin_d3    = 21;
    config.pin_d4    = 36;
    config.pin_d5    = 39;
    config.pin_d6    = 34;
    config.pin_d7    = 35;
    config.pin_xclk  = 0;
    config.pin_pclk  = 22;
    config.pin_vsync = 25;
    config.pin_href  = 23;

    config.pin_sccb_sda = 26;
    config.pin_sccb_scl = 27;

    config.pin_pwdn  = 32;
    config.pin_reset = -1;

    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_JPEG;
    config.grab_mode = CAMERA_GRAB_LATEST;

    if (psramFound())
    {
#if defined(CAMERA_TEST_SVGA) && CAMERA_TEST_SVGA
        config.frame_size   = FRAMESIZE_SVGA;
        config.jpeg_quality = 10;
#elif defined(CAMERA_TEST_VGA) && CAMERA_TEST_VGA
        config.frame_size   = FRAMESIZE_VGA;
        config.jpeg_quality = 10;
#elif defined(CAMERA_TEST_QVGA) && CAMERA_TEST_QVGA
        config.frame_size   = FRAMESIZE_QVGA;
        config.jpeg_quality = 10;
#else
        // Default to XGA (1024x768) with balanced JPEG quality to keep TLS uploads fast and reliable.
        config.frame_size   = FRAMESIZE_XGA;
        config.jpeg_quality = 16;
#endif
        config.fb_count     = 2;
        config.fb_location  = CAMERA_FB_IN_PSRAM;
    }
    else
    {
        config.frame_size   = FRAMESIZE_QQVGA;
        config.jpeg_quality = 12;
        config.fb_count     = 1;
        config.fb_location  = CAMERA_FB_IN_DRAM;
    }

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK)
    {
        Serial.printf("[CAM] ❌ Kamera başlatılamadı (0x%x)\n", err);
        return false;
    }

    // OV2640 görüntü kalitesi ve iç mekân pozlama ayarları
    if (sensor_t* s = esp_camera_sensor_get())
    {
        if (s->set_whitebal)    s->set_whitebal(s, 1);
        if (s->set_awb_gain)    s->set_awb_gain(s, 1);
        if (s->set_wb_mode)     s->set_wb_mode(s, 0);
        if (s->set_exposure_ctrl) s->set_exposure_ctrl(s, 1);
        if (s->set_aec2)        s->set_aec2(s, 1);
        if (s->set_gain_ctrl)   s->set_gain_ctrl(s, 1);
        if (s->set_gainceiling) s->set_gainceiling(s, GAINCEILING_8X);
        if (s->set_bpc)         s->set_bpc(s, 1);
        if (s->set_wpc)         s->set_wpc(s, 1);
        if (s->set_raw_gma)     s->set_raw_gma(s, 1);
        if (s->set_lenc)        s->set_lenc(s, 1);
    }

    qualityChangedAtUs = 0;
    Serial.println("[CAM] ✅ Kamera hazır");
    return true;
}

void initCamera()
{
    if (cameraMutex == NULL)
        cameraMutex = xSemaphoreCreateMutex();

    if (cameraMutex == NULL)
    {
        Serial.println("[CAM] Mutex olusturulamadi; kamera devre disi");
        return;
    }

    cameraReady = cameraInit();
}

static camera_fb_t* captureCurrentQuality(int64_t deadlineUs = INT64_MAX)
{
    if (qualityChangedAtUs == 0) return esp_camera_fb_get();

    // With two frame buffers, pending frames can still carry the preceding quality.
    // Also discard the first frame starting after the register update.
    constexpr int kMaxFrameReads = 4;
    bool transitionFrameDiscarded = false;
    for (int i = 0; i < kMaxFrameReads && esp_timer_get_time() < deadlineUs; ++i)
    {
        camera_fb_t* fb = esp_camera_fb_get();
        if (!fb) return nullptr;
        const int64_t startedUs = static_cast<int64_t>(fb->timestamp.tv_sec) * 1000000 +
                                  fb->timestamp.tv_usec;
        if (startedUs >= qualityChangedAtUs)
        {
            if (transitionFrameDiscarded)
            {
                qualityChangedAtUs = 0;
                return fb;
            }
            transitionFrameDiscarded = true;
        }
        esp_camera_fb_return(fb);
    }
    return nullptr;
}

static camera_fb_t* retryOversizedPhoto(camera_fb_t* fb, const char*& photoError)
{
    sensor_t* sensor = esp_camera_sensor_get();
    if (!sensor || !sensor->set_quality)
    {
        esp_camera_fb_return(fb);
        photoError = "photo_too_large";
        return nullptr;
    }

    const int originalQuality = sensor->status.quality;
    constexpr int kRetryQualities[] = {22, 30, 40};
    constexpr int64_t kRetryBudgetUs = 2000000;
    const int64_t deadlineUs = esp_timer_get_time() + kRetryBudgetUs;
    bool qualityChanged = false;
    for (const int quality : kRetryQualities)
    {
        if (esp_timer_get_time() >= deadlineUs) break;
        if (quality <= originalQuality) continue;
        esp_camera_fb_return(fb);
        fb = nullptr;
        if (sensor->set_quality(sensor, quality) != 0)
        {
            photoError = "jpeg_quality_change_failed";
            break;
        }
        qualityChanged = true;
        qualityChangedAtUs = esp_timer_get_time();
        fb = captureCurrentQuality(deadlineUs);
        if (!fb)
        {
            photoError = esp_timer_get_time() >= deadlineUs
                ? "photo_retry_timeout" : "retry_frame_unavailable";
            break;
        }
        Serial.printf("[CAM] JPEG retry quality=%d, %zu bytes\n", quality, fb->len);
        if (fb->len <= kMaxJpegBytes) break;
    }

    if (qualityChanged)
    {
        if (sensor->set_quality(sensor, originalQuality) != 0)
        {
            if (fb) esp_camera_fb_return(fb);
            esp_camera_deinit();
            cameraReady = cameraInit();
            photoError = "jpeg_quality_restore_failed";
            return nullptr;
        }
        qualityChangedAtUs = esp_timer_get_time();
    }

    if (fb && fb->len > kMaxJpegBytes)
    {
        esp_camera_fb_return(fb);
        photoError = "photo_too_large";
        return nullptr;
    }
    return fb;
}

CapturedPhoto capturePhotoBuffer(const char*& photoError)
{
    photoError = nullptr;
    if (!cameraReady)
    {
        photoError = "camera_not_ready";
        Serial.println("[CAM] Kamera hazır değil, atlanıyor");
        return {nullptr, 0};
    }

    // PSRAM varsa Base64 tamponu PSRAM'de tutulur; internal DRAM tüketilmez.
    const bool usePsram = psramFound();
    if (!usePsram && ESP.getFreeHeap() < 90000)
    {
        photoError = "capture_heap_low";
        Serial.printf("[CAM] Heap yetersiz (%u), fotoğraf atlandı\n", ESP.getFreeHeap());
        return {nullptr, 0};
    }

    if (xSemaphoreTake(cameraMutex, pdMS_TO_TICKS(5000)) != pdTRUE)
    {
        photoError = "camera_busy";
        return {nullptr, 0};
    }

    PhotoHeapWindow heapWindow(PhotoHeapPhase::Camera, "camera");
    camera_fb_t* fb = captureCurrentQuality();
    if (!fb)
    {
        photoError = "frame_unavailable";
        Serial.println("[CAM] ❌ Frame alınamadı");
        camFailCount++;
        Serial.printf("[CAM] Ardışık hata: %d\n", camFailCount);

        // 3 ardışık hata → kamerayı yeniden başlat
        if (camFailCount >= 3)
        {
            Serial.println("[CAM] Kamera yeniden başlatılıyor...");
            cameraReady  = false;   // önce false — araya başka çağrı girmesin
            esp_camera_deinit();
            delay(500);
            cameraReady  = cameraInit();
            camFailCount = 0;
        }
        xSemaphoreGive(cameraMutex);
        return {nullptr, 0};
    }

    camFailCount = 0;  // başarılı frame → sayacı sıfırla
    Serial.printf("[CAM] Fotograf: %zux%zu, JPEG %zu bytes\n", fb->width, fb->height, fb->len);

    if (fb->len > kMaxJpegBytes)
    {
        fb = retryOversizedPhoto(fb, photoError);
        if (!fb)
        {
            xSemaphoreGive(cameraMutex);
            return {nullptr, 0};
        }
    }

    size_t b64Len = 0;
    const size_t b64BufSz = ((fb->len + 2) / 3) * 4 + kPhotoPrefixLen + 1;
    auto* b64Buf = static_cast<uint8_t*>(usePsram ? ps_malloc(b64BufSz) : malloc(b64BufSz));
    if (!b64Buf)
    {
        photoError = "base64_buffer_allocation";
        Serial.println("[CAM] malloc basarisiz");
        esp_camera_fb_return(fb);
        xSemaphoreGive(cameraMutex);
        return {nullptr, 0};
    }

    memcpy(b64Buf, kPhotoPrefix, kPhotoPrefixLen);
    const int encodeResult = mbedtls_base64_encode(
        b64Buf + kPhotoPrefixLen, b64BufSz - kPhotoPrefixLen, &b64Len, fb->buf, fb->len);
    if (encodeResult != 0)
    {
        photoError = "base64_encode_failed";
        free(b64Buf);
        esp_camera_fb_return(fb);
        xSemaphoreGive(cameraMutex);
        Serial.println("[CAM] Base64 encode basarisiz");
        return {nullptr, 0};
    }
    const size_t totalLen = kPhotoPrefixLen + b64Len;
    b64Buf[totalLen] = '\0';

    esp_camera_fb_return(fb);
    xSemaphoreGive(cameraMutex);
    Serial.printf("[CAM] Base64 hazir (%u bytes, %s)\n",
                  static_cast<unsigned>(totalLen), usePsram ? "PSRAM" : "DRAM");
    return {reinterpret_cast<char*>(b64Buf), totalLen};
}

void freeCapturedPhoto(CapturedPhoto& photo)
{
    if (photo.data)
        free(photo.data);
    photo.data   = nullptr;
    photo.length = 0;
}

String capturePhotoBase64(const char*& photoError)
{
    CapturedPhoto photo = capturePhotoBuffer(photoError);
    if (!photo.data || photo.length == 0)
    {
        freeCapturedPhoto(photo);
        return "";
    }

    String result(photo.data);
    freeCapturedPhoto(photo);
    if (result.isEmpty())
    {
        photoError = "photo_string_allocation";
        Serial.println("[CAM] Fotograf icin String bellegi ayrilamadi");
    }
    return result;
}

#endif
