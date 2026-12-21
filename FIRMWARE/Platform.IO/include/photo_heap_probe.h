#pragma once

#include <stddef.h>

enum class PhotoHeapPhase { Camera, FirebaseAuth, FirebaseRest, Count };

#if defined(PHOTO_HEAP_PROBE) && PHOTO_HEAP_PROBE
void startPhotoHeapProbe();

class PhotoHeapWindow
{
public:
    PhotoHeapWindow(PhotoHeapPhase phase, const char* label, size_t requestBytes = 0);
    ~PhotoHeapWindow();
    PhotoHeapWindow(const PhotoHeapWindow&) = delete;
    PhotoHeapWindow& operator=(const PhotoHeapWindow&) = delete;
    void setHttpStatus(int status) { httpStatus = status; }

private:
    PhotoHeapPhase phase;
    const char* label;
    size_t requestBytes;
    int httpStatus = 0;
    bool active = false;
};
#else
inline void startPhotoHeapProbe() {}

class PhotoHeapWindow
{
public:
    PhotoHeapWindow(PhotoHeapPhase, const char*, size_t = 0) {}
    void setHttpStatus(int) {}
};
#endif
