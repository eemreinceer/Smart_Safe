#include <Arduino.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <esp_partition.h>
#include "offlinequeue.h"
#include "firebase.h"

Preferences offlinePrefs;

static int readIndex  = 0;
static int writeIndex = 0;
static SemaphoreHandle_t queueMutex = NULL;
static bool photoStorageReady = false;
constexpr int kPhotoSlots = 3;
constexpr size_t kMaxOfflinePhotoBytes = 30 * 1024;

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

static String readPhoto(int index)
{
    if (!photoStorageReady) return "";
    const String expected = String(index);
    for (int slot = 0; slot < kPhotoSlots; ++slot)
    {
        File photo = LittleFS.open(slotPath(slot), "r");
        if (!photo) continue;
        if (photo.readStringUntil('\n') == expected)
            return photo.readString();
    }
    return "";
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
        const bool match = (photo.readStringUntil('\n') == expected);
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
        const String header = file.readStringUntil('\n');
        file.close();
        if (header.isEmpty())
            return slot;
        const int existingIndex = header.toInt();
        if (existingIndex < readIndex)
            return slot;
        if (existingIndex < oldestIndex)
        {
            oldestIndex = existingIndex;
            oldestSlot  = slot;
        }
    }
    return oldestSlot;
}

static void storePhoto(int index, const char* photoData, size_t photoLen)
{
    if (!photoStorageReady || !photoData || photoLen == 0 || photoLen > kMaxOfflinePhotoBytes) return;
    constexpr char kTempPath[] = "/incident.tmp";
    File file = LittleFS.open(kTempPath, "w");
    if (!file) return;
    const String header = String(index) + "\n";
    const bool complete = file.print(header) == header.length() &&
                          file.write(reinterpret_cast<const uint8_t*>(photoData), photoLen) == photoLen;
    file.close();
    const String path = slotPath(selectPhotoSlot());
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

void trySyncOfflineLogs()
{
    if (!queueMutex || xSemaphoreTake(queueMutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return;
    if (readIndex >= writeIndex)
    {
        xSemaphoreGive(queueMutex);
        return;
    }

    Serial.printf("[OFFLINE] Sync basliyor (%d log bekliyor)\n", writeIndex - readIndex);

    int synced = 0;

    while (readIndex < writeIndex && synced < 1)  // WDT bütçesi: çağrı başına tek istek
    {
        // Her iterasyonda heap kontrolü
        if (ESP.getFreeHeap() < 80000)
        {
            Serial.printf("[OFFLINE] Heap yetersiz (%u), sync ertelendi\n", ESP.getFreeHeap());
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
        uint32_t eventTimestamp = static_cast<uint32_t>(timestamp.toInt());
        const String photoError = errorAt < 0 ? String() : payload.substring(errorAt + 1);

        // Legacy uptime values and events recorded before NTP do not identify an event time.
        if (eventTimestamp < 1000000000UL)
            eventTimestamp = 0;

        // NVS kilidi ağ isteği boyunca tutulmaz; security task log ekleyebilir.
        const int pendingIndex = readIndex;
        const String photo = readPhoto(pendingIndex);
        const char* error = nullptr;
        if (status == "UNAUTHORIZED" && photo.isEmpty())
            error = photoError.isEmpty() ? "offline_photo_unavailable" : photoError.c_str();
        xSemaphoreGive(queueMutex);
        const bool sent = sendLog(status, id, photo, eventTimestamp, error);
        if (xSemaphoreTake(queueMutex, pdMS_TO_TICKS(100)) != pdTRUE)
            return;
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
            // Sunucuya ulaşılamadı — bu sefer bırak, sonraki çağrıda tekrar dene
            break;
        }
    }
    xSemaphoreGive(queueMutex);
}
