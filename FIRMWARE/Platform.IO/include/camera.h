#ifndef CAMERA_H
#define CAMERA_H

#include <Arduino.h>
#include <stddef.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

struct CapturedPhoto
{
    char*  data;
    size_t length;
};

extern SemaphoreHandle_t cameraMutex;

void          initCamera();
CapturedPhoto capturePhotoBuffer(const char*& photoError);
void          freeCapturedPhoto(CapturedPhoto& photo);
String        capturePhotoBase64(const char*& photoError);

#endif
