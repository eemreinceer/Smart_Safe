#include <Arduino.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <esp_partition.h>
#include <stdlib.h>
#include "offlinequeue.h"
#include "firebase.h"

Preferences offlinePrefs;

static int readIndex  = 0;
static int writeIndex = 0;
static SemaphoreHandle_t queueMutex = NULL;
static bool photoStorageReady = false;
constexpr int kPhotoSlots = 1;
constexpr size_t kMaxOfflinePhotoBytes = 80 * 1024;

static bool readHeaderLine(File& file, char* buf, size_t maxLen)
{
    if (!buf || maxLen < 2) return false;
    size_t len = 0;
    while (file.available() > 0 && len + 1 < maxLen)
    {
        const int ch = file.read();
        if (ch < 0 || ch == '\n') break;
        if (ch == '\r') continue;
        buf[len++] = static_cast<char>(ch);
    }
    buf[len] = '\0';
    return len > 0;
}

#define MAX_OFFLINE_LOGS 50  // NVS namespace sınırı ~128 entry; 50 güvenli üst sınır

static bool photoPartitionIsBlank()
{
    const auto* partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                      ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "spiffs");
    if (!partition) return false;
    uint8_t block[256];
    for (size_t offset = 0; offset < partition->size; offset += sizeof(block))
    {
        const size_t count = min(sizeof(block), partition->size - offset);
        if (esp_partition_read(partition, offset, block, count) != ESP_OK) return false;
        for (size_t i = 0; i < count; ++i)
            if (block[i] != 0xff) return false;
    }
    return true;
}

static String slotPath(int slot)
{
    return "/incident-" + String(slot);
}

static char* readPhotoBuffer(int index, size_t& outLen)
{
    outLen = 0;
    if (!photoStorageReady) return nullptr;
    const String expected = String(index);
    char header[16]{};
    for (int slot = 0; slot < kPhotoSlots; ++slot)
    {
        File photo = LittleFS.open(slotPath(slot), "r");
        if (!photo) continue;
        const bool hasHeader = readHeaderLine(photo, header, sizeof(header));
        if (!hasHeader || strcmp(header, expected.c_str()) != 0)
        {
            photo.close();
            continue;
        }
        const size_t totalSize = photo.size();
        const size_t pos = photo.position();
        if (totalSize <= pos)
        {
            photo.close();
            return nullptr;
        }
        const size_t remaining = totalSize - pos;
        if (remaining > kMaxOfflinePhotoBytes)
        {
            photo.close();
            return nullptr;
        }
        auto* buf = static_cast<char*>(psramFound() ? ps_malloc(remaining + 1) : malloc(remaining + 1));
        if (!buf)
        {
            photo.close();
            return nullptr;
        }
        const size_t readBytes = photo.readBytes(buf, remaining);
        photo.close();
        if (readBytes != remaining)
        {
            free(buf);
            return nullptr;
        }
        buf[readBytes] = '\0';
        outLen = readBytes;
        return buf;
    }
    return nullptr;
}

static void removePhoto(int index)
{
    if (!photoStorageReady) return;
    const String expected = String(index);
    for (int slot = 0; slot < kPhotoSlots; ++slot)
    {
        const String path = slotPath(slot);
        File photo = LittleFS.open(path, "r");
        if (!photo) continue;
        char header[16]{};
        const bool match = readHeaderLine(photo, header, sizeof(header)) &&
                           strcmp(header, expected.c_str()) == 0;
        photo.close();
        if (match)
        {
            LittleFS.remove(path);
            return;
        }
    }
}

static int selectPhotoSlot()
{
    int oldestSlot  = 0;
    int oldestIndex = INT32_MAX;
    for (int slot = 0; slot < kPhotoSlots; ++slot)
    {
        File file = LittleFS.open(slotPath(slot), "r");
        if (!file)
            return slot;
        char header[16]{};
        const bool hasHeader = readHeaderLine(file, header, sizeof(header));
        file.close();
        if (!hasHeader)
            return slot;
        char* endPtr = nullptr;
        const long existingIndex = strtol(header, &endPtr, 10);
        if (endPtr == header || *endPtr != '\0' || existingIndex < readIndex)
            return slot;
        if (existingIndex < oldestIndex)
        {
            oldestIndex = static_cast<int>(existingIndex);
            oldestSlot  = slot;
        }
    }
    return oldestSlot;
}

static void storePhoto(int index, const char* photoData, size_t photoLen)
{
    if (!photoStorageReady || !photoData || photoLen == 0 || photoLen > kMaxOfflinePhotoBytes) return;
    constexpr char kTempPath[] = "/incident.tmp";
    // Tepe LittleFS kullanımını 2 slot (~160 KB) içinde tutmak için hedef slotu önce sil.
    const String path = slotPath(selectPhotoSlot());
    LittleFS.remove(path);
    File file = LittleFS.open(kTempPath, "w");
    if (!file) return;
    const String header = String(index) + "\n";
    const bool complete = file.print(header) == header.length() &&
                          file.write(reinterpret_cast<const uint8_t*>(photoData), photoLen) == photoLen;
    file.close();
    if (!complete || !LittleFS.rename(kTempPath, path))
        LittleFS.remove(kTempPath);
}

void initOfflineQueue()
{
    queueMutex = xSemaphoreCreateMutex();
    if (!queueMutex || !offlinePrefs.begin("offlineLogs", false))
    {
        if (queueMutex) vSemaphoreDelete(queueMutex);
        queueMutex = NULL;
        Serial.println("[OFFLINE] NVS/mutex baslatilamadi; kuyruk devre disi");
        return;
    }
    readIndex  = offlinePrefs.getInt("read",  0);
    writeIndex = offlinePrefs.getInt("write", 0);
    if (readIndex < 0 || writeIndex < readIndex || (writeIndex - readIndex) > MAX_OFFLINE_LOGS)
    {
        Serial.println("[OFFLINE] Bozuk NVS indeksleri sifirlandi");
        readIndex = 0;
        writeIndex = 0;
        offlinePrefs.putInt("read", 0);
        offlinePrefs.putInt("write", 0);
    }
    // Initialize only erased storage. Never format an occupied or unrecognized partition.
    photoStorageReady = LittleFS.begin(false);
    if (!photoStorageReady && photoPartitionIsBlank()) photoStorageReady = LittleFS.begin(true);
    if (photoStorageReady) LittleFS.remove("/incident.tmp");
    Serial.printf("[OFFLINE] Fotograf deposu: %s\n", photoStorageReady ? "hazir" : "kullanilamiyor");
    Serial.printf("[OFFLINE] Queue hazir (bekleyen: %d)\n", writeIndex - readIndex);
}

void storeOfflineLog(const String& status, const String& id, uint32_t eventTimestamp,
                     const char* photoData, size_t photoLen, const char* photoError)
{
    if (!queueMutex || xSemaphoreTake(queueMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        Serial.println("[OFFLINE] Kuyruk erisimi basarisiz; log kaydedilemedi");
        return;
    }
    // Kuyruk doluysa en eski kaydı sil (dairesel)
    if ((writeIndex - readIndex) >= MAX_OFFLINE_LOGS)
    {
        removePhoto(readIndex);
        offlinePrefs.remove(("log" + String(readIndex)).c_str());
        readIndex++;
        offlinePrefs.putInt("read", readIndex);
        Serial.println("[OFFLINE] Kuyruk dolu, en eski log silindi");
    }

    String key     = "log" + String(writeIndex);
    String payload = status + "," + id + "," + String(eventTimestamp);
    if (photoError)
    {
        payload += '|';
        payload += photoError;
    }

    if (offlinePrefs.putString(key.c_str(), payload) == 0 ||
        offlinePrefs.putInt("write", writeIndex + 1) == 0)
    {
        Serial.println("[OFFLINE] Olay flash'a yazilamadi");
        xSemaphoreGive(queueMutex);
        return;
    }
    storePhoto(writeIndex, photoData, photoLen);
    writeIndex++;
    xSemaphoreGive(queueMutex);

    Serial.println("[OFFLINE] Log kaydedildi: " + payload);
}

void storeOfflineLog(const String& status, const String& id, uint32_t eventTimestamp,
                     const String& photo, const char* photoError)
{
    storeOfflineLog(status, id, eventTimestamp,
                    photo.length() > 0 ? photo.c_str() : nullptr,
                    photo.length(), photoError);
}

OfflineSyncResult trySyncOfflineLogs()
{
    if (!queueMutex || xSemaphoreTake(queueMutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return OfflineSyncResult::Idle;
    if (readIndex >= writeIndex)
    {
        xSemaphoreGive(queueMutex);
        return OfflineSyncResult::Idle;
    }

    Serial.printf("[OFFLINE] Sync basliyor (%d log bekliyor)\n", writeIndex - readIndex);

    int synced = 0;
    bool failed = false;

    while (readIndex < writeIndex && synced < 1)  // WDT bütçesi: çağrı başına tek istek
    {
        // Kalıcı TLS açıkken ekstra 40 KB gerekmez; kesin heap kontrolü restRequest'te mutex sonrası yapılır.
        if (ESP.getFreeHeap() < 20000)
        {
            Serial.printf("[OFFLINE] Heap kritik (%u), sync ertelendi\n", ESP.getFreeHeap());
            failed = true;
            break;
        }

        String key     = "log" + String(readIndex);
        String payload = offlinePrefs.getString(key.c_str(), "");

        if (payload.length() == 0)
        {
            // Bozuk/eksik kayıt, atla
            offlinePrefs.remove(key.c_str());
            readIndex++;
            offlinePrefs.putInt("read", readIndex);
            continue;
        }

        int p1 = payload.indexOf(",");
        int p2 = payload.lastIndexOf(",");

        if (p1 < 0 || p2 <= p1)
        {
            // Parse edilemeyen kayıt, atla
            offlinePrefs.remove(key.c_str());
            readIndex++;
            offlinePrefs.putInt("read", readIndex);
            continue;
        }

        String status = payload.substring(0, p1);
        String id     = payload.substring(p1 + 1, p2);
        // Legacy records end with the timestamp and have no optional error suffix.
        const int errorAt = payload.indexOf('|', p2 + 1);
        const String timestamp = errorAt < 0 ? payload.substring(p2 + 1) : payload.substring(p2 + 1, errorAt);
        uint32_t eventTimestamp = static_cast<uint32_t>(strtoul(timestamp.c_str(), nullptr, 10));
        const String photoError = errorAt < 0 ? String() : payload.substring(errorAt + 1);

        // Legacy uptime values and events recorded before NTP do not identify an event time.
        if (eventTimestamp < 1000000000UL)
            eventTimestamp = 0;

        // NVS kilidi ağ isteği boyunca tutulmaz; security task log ekleyebilir.
        const int pendingIndex = readIndex;
        size_t photoLen = 0;
        char* photoBuf = readPhotoBuffer(pendingIndex, photoLen);
        const char* error = nullptr;
        if (status == "UNAUTHORIZED" && (!photoBuf || photoLen == 0))
            error = photoError.isEmpty() ? "offline_photo_unavailable" : photoError.c_str();
        xSemaphoreGive(queueMutex);
        const bool sent = sendLog(status, id, photoBuf, photoLen, eventTimestamp, error);
        if (photoBuf) free(photoBuf);
        if (xSemaphoreTake(queueMutex, pdMS_TO_TICKS(1000)) != pdTRUE)
            return sent ? OfflineSyncResult::Synced : OfflineSyncResult::Failed;
        if (sent)
        {
            // Bu sırada dolu kuyruktan düşürülen kaydı ikinci kez ilerletme.
            if (readIndex == pendingIndex)
            {
                removePhoto(pendingIndex);
                offlinePrefs.remove(key.c_str());
                readIndex++;
                offlinePrefs.putInt("read", readIndex);
            }
            synced++;
            Serial.printf("[OFFLINE] Log senkronize edildi (%d kaldi)\n", writeIndex - readIndex);

        }
        else
        {
            // Sunucuya ulaşılamadı — bu sefer bırak, sonraki çağrıda backoff ile tekrar dene
            failed = true;
            break;
        }
    }
    xSemaphoreGive(queueMutex);
    return synced > 0 ? OfflineSyncResult::Synced : (failed ? OfflineSyncResult::Failed : OfflineSyncResult::Idle);
}
