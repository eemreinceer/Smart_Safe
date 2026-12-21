#include "config.h"

#if SIMULATION_MODE

#include <Arduino.h>
#include "camera.h"

SemaphoreHandle_t cameraMutex = NULL;

void initCamera()
{
    Serial.println("[MOCK-CAM] ✅ Kamera simülasyonu hazır");
}

CapturedPhoto capturePhotoBuffer(const char*& photoError)
{
    photoError = "simulation";
    Serial.println("[MOCK-CAM] 📸 Fotoğraf çekildi (simülasyon — fotoğraf yok)");
    return {nullptr, 0};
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
    CapturedPhoto buf = capturePhotoBuffer(photoError);
    if (!buf.data || buf.length == 0)
    {
        freeCapturedPhoto(buf);
        return "";
    }
    String out(buf.data);
    freeCapturedPhoto(buf);
    return out;
}

#endif
