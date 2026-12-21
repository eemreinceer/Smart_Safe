// Firebase REST istemcisi — sadece HTTP/REST sorumluluğu
// WiFi bağlantısı ve NTP: wifi_manager modülü tarafından yönetilir.

#include "firebase.h"
#include "wifi_manager.h"
#include "config.h"
#include "systemstate.h"
#include "lock.h"
#include "photo_heap_probe.h"
#include "cards.h"

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include <sys/time.h>
#include "esp_task_wdt.h"

static bool              firebaseReady = false;
static const char*       DB_HOST       = DATABASE_URL;
static SemaphoreHandle_t restMutex     = NULL;

// Kalıcı RTDB bağlantısı — yalnızca restMutex altında erişilir.
static WiFiClientSecure  dbClient;
static HTTPClient        dbHttp;
static bool              dbClientConfigured = false;

static void resetDbConnection()
{
    dbHttp.end();
    dbClient.stop();
    dbClientConfigured = false;
}

static void configureDbClient()
{
    if (dbClientConfigured) return;
    dbClient.setCACert(FIREBASE_ROOT_CA_PEM);
    dbClient.setHandshakeTimeout(10);
    dbClient.setTimeout(15); // 15 sn TCP timeout — SSL donma önlemi
    dbClientConfigured = true;
}

static bool hasFirebaseConfig()
{
    return strlen(API_KEY) > 0 && strlen(DATABASE_URL) > 0 &&
           strlen(FIREBASE_AUTH_EMAIL) > 0 &&
           strlen(FIREBASE_AUTH_PASSWORD) > 0 &&
           strlen(FIREBASE_ROOT_CA_PEM) > 0;
}

static String   idToken             = "";
static uint32_t tokenExpirationMillis = 0;

static String jsonEscape(const String& value)
{
    String escaped;
    escaped.reserve(value.length() + 8);
    for (size_t i = 0; i < value.length(); ++i)
    {
        const char c = value[i];
        if (c == '"' || c == '\\') escaped += '\\';
        if (static_cast<uint8_t>(c) < 0x20)
        {
            char encoded[7];
            snprintf(encoded, sizeof(encoded), "\\u%04X", static_cast<unsigned char>(c));
            escaped += encoded;
        }
        else
        {
            escaped += c;
        }
    }
    return escaped;
}

// ══════════════════════════════════════════════
//  Firebase Giriş (Auth REST API)
// ══════════════════════════════════════════════
static bool loginFirebase()
{
    if (!hasFirebaseConfig())
    {
        Serial.println("[FB-AUTH] Eksik Firebase/TLS yapilandirmasi");
        return false;
    }

    if (!wifiIsConnected())
    {
        Serial.println("[FB-AUTH] WiFi bagli degil");
        return false;
    }

    // Kritik heap kontrolü — SSL ~40 KB ister
    if (ESP.getFreeHeap() < 60000)
    {
        Serial.printf("[FB-AUTH] Heap kritik (%u), giris iptal\n", ESP.getFreeHeap());
        return false;
    }

    Serial.println("[FB-AUTH] Firebase auth deneniyor...");

    WiFiClientSecure client;
    client.setCACert(FIREBASE_ROOT_CA_PEM);
    client.setTimeout(15);
    client.setHandshakeTimeout(10);

    HTTPClient http;
    String url = "https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=" + String(API_KEY);

    if (!http.begin(client, url))
    {
        Serial.println("[FB-AUTH] http.begin() basarisiz");
        return false;
    }

    http.addHeader("Content-Type", "application/json");
    http.setTimeout(10000);
    http.setConnectTimeout(8000);

    String body = "{\"email\":\"" + jsonEscape(FIREBASE_AUTH_EMAIL) + "\",\"password\":\"" + jsonEscape(FIREBASE_AUTH_PASSWORD) + "\",\"returnSecureToken\":true}";
    
    Serial.println("[FB-AUTH] POST gonderiliyor...");
    int code;
    String response;
    {
        PhotoHeapWindow heapWindow(PhotoHeapPhase::FirebaseAuth, "firebase_auth", body.length());
        code = http.POST(body);
        response = http.getString();
        http.end();
        heapWindow.setHttpStatus(code);
    }

    Serial.printf("[FB-AUTH] Yanit: HTTP %d\n", code);

    if (code == 200)
    {
        // Firebase bazen "idToken":"..." bazen "idToken": "..." döndürür
        int tokenIdx = response.indexOf("\"idToken\":\"");
        if (tokenIdx < 0) tokenIdx = response.indexOf("\"idToken\": \"");
        if (tokenIdx >= 0)
        {
            tokenIdx = response.indexOf(':', tokenIdx) + 1;
            while (response[tokenIdx] == ' ' || response[tokenIdx] == '"') tokenIdx++;
            int endIdx = response.indexOf('"', tokenIdx);
            idToken = response.substring(tokenIdx, endIdx);

            int expiresIdx = response.indexOf("\"expiresIn\":\"");
            if (expiresIdx < 0) expiresIdx = response.indexOf("\"expiresIn\": \"");
            if (expiresIdx >= 0)
            {
                expiresIdx = response.indexOf(':', expiresIdx) + 1;
                while (response[expiresIdx] == ' ' || response[expiresIdx] == '"') expiresIdx++;
                int endExpiresIdx = response.indexOf('"', expiresIdx);
                int expiresIn = response.substring(expiresIdx, endExpiresIdx).toInt();
                tokenExpirationMillis = millis() + static_cast<uint32_t>(max(60, expiresIn - 300)) * 1000UL;
            }
            else
            {
                tokenExpirationMillis = millis() + 3300UL * 1000UL;
            }
            Serial.println("[FB-AUTH] Token alindi, giris basarili!");
            return true;
        }
    }

    Serial.printf("[FB-AUTH] HTTP %d: %s\n", code, response.c_str());
    return false;
}

// ══════════════════════════════════════════════
//  REST: PATCH / PUT / POST / GET
// ══════════════════════════════════════════════
static bool restRequestRaw(const String& method,
                           const String& path,
                           const uint8_t* bodyData,
                           size_t        bodyLen,
                           String&       response,
                           String*       responseEtag = nullptr,
                           const char*   ifMatch = nullptr,
                           const char*   heapLabel = "firebase_rest")
{
    if (!wifiIsConnected()) return false;

    if (!restMutex)
    {
        Serial.println("[FB] REST mutex yok; istek reddedildi");
        return false;
    }

    if (xSemaphoreTake(restMutex, pdMS_TO_TICKS(12000)) != pdTRUE)
    {
        Serial.println("[FB] Mutex timeout, istek atlandi");
        return false;
    }
    esp_task_wdt_reset();

    // Oturum kontrolü ve token yenileme — çift TLS buffer çakışmasını önlemek için önce RTDB soketini kapat.
    if (idToken == "" || static_cast<long>(millis() - tokenExpirationMillis) >= 0)
    {
        resetDbConnection();
        Serial.println("[FB-AUTH] Token yok/suresi dolmus, giris yapiliyor...");
        if (!loginFirebase())
        {
            Serial.println("[FB-AUTH] Yeniden giris basarisiz, istek iptal");
            xSemaphoreGive(restMutex);
            return false;
        }
    }

    // Bağlantı durumuna göre mutex sonrası heap kontrolü (yeniden kullanılan TLS yeni 40 KB istemez).
    {
        const bool reused = dbClient.connected();
        const uint32_t minHeap = reused ? 20000U : 55000U;
        if (ESP.getFreeHeap() < minHeap)
        {
            Serial.printf("[FB] Post-mutex heap kritik (%u, reused=%d)\n", ESP.getFreeHeap(), reused ? 1 : 0);
            xSemaphoreGive(restMutex);
            return false;
        }
    }

    String root(DB_HOST);
    while (root.endsWith("/")) root.remove(root.length() - 1);
    String url = root + path + ".json";
    if (idToken != "")
    {
        url += "?auth=" + idToken;
    }

    int code = -1;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        esp_task_wdt_reset();
        const bool wasConnected = dbClient.connected();
        if (!wasConnected && ESP.getFreeHeap() < 55000U)
        {
            Serial.printf("[FB] Yeni TLS icin heap yetersiz (%u)\n", ESP.getFreeHeap());
            xSemaphoreGive(restMutex);
            return false;
        }

        configureDbClient();
        dbHttp.setReuse(true);
        if (!dbHttp.begin(dbClient, url))
        {
            Serial.println("[FB] http.begin() basarisiz");
            resetDbConnection();
            if (wasConnected && attempt == 0) continue;
            xSemaphoreGive(restMutex);
            return false;
        }

        dbHttp.addHeader("Content-Type", "application/json");
        if (responseEtag)
        {
            const char* headers[] = {"ETag"};
            dbHttp.collectHeaders(headers, 1);
            dbHttp.addHeader("X-Firebase-ETag", "true");
        }
        if (ifMatch) dbHttp.addHeader("If-Match", ifMatch);
        // WiFiClientSecure::connect() stores connectTimeout as ssl_client->socket_timeout
        // and setTimeout() does not refresh it; match connectTimeout so TLS writes don't fail at 3s.
        const uint16_t ioTimeoutMs = bodyLen > 32768 ? 15000 : 10000;
        dbHttp.setTimeout(ioTimeoutMs);
        dbHttp.setConnectTimeout(ioTimeoutMs);

        auto* mutableBody = const_cast<uint8_t*>(bodyData);
        {
            PhotoHeapWindow heapWindow(PhotoHeapPhase::FirebaseRest, heapLabel, bodyLen);
            if      (method == "PATCH") code = dbHttp.PATCH(mutableBody, bodyLen);
            else if (method == "PUT")   code = dbHttp.PUT(mutableBody, bodyLen);
            else if (method == "POST")  code = dbHttp.POST(mutableBody, bodyLen);
            else                        code = dbHttp.GET();

            response = (code > 0) ? dbHttp.getString() : String();
            if (responseEtag) *responseEtag = (code > 0) ? dbHttp.header("ETag") : String();
            dbHttp.end();
            heapWindow.setHttpStatus(code);
        }

        if (code >= 200 && code < 300)
        {
            xSemaphoreGive(restMutex);
            return true;
        }
        if (code == 401)
        {
            idToken = "";
            resetDbConnection();
            break;
        }
        if (code <= 0)
        {
            resetDbConnection();
            if (wasConnected && attempt == 0) continue;
            break;
        }
        // Geçerli HTTP hata kodu (ör. 412 ETag uyuşmazlığı): keep-alive soketi koru.
        break;
    }

    xSemaphoreGive(restMutex);
    Serial.printf("[FB] HTTP %d: %s\n", code, response.c_str());
    return false;
}

static bool restRequest(const String& method,
                        const String& path,
                        const String& body,
                        String&       response,
                        String*       responseEtag = nullptr,
                        const char*   ifMatch = nullptr,
                        const char*   heapLabel = "firebase_rest")
{
    return restRequestRaw(method, path,
                          reinterpret_cast<const uint8_t*>(body.c_str()),
                          body.length(), response, responseEtag, ifMatch, heapLabel);
}

// ══════════════════════════════════════════════
//  Firebase başlangıç yapısı
// ══════════════════════════════════════════════
void initFirebaseStructure()
{
    String resp;
    if (restRequest("PUT", "/safe_001/control/alarm", "\"IDLE\"", resp))
        Serial.println("[FB] Komut kanali guvenli duruma getirildi");
    else
        Serial.println("[FB] Komut kanali baslatilamadi");
}

// ══════════════════════════════════════════════
//  Firebase başlat
//  WiFi + NTP artık wifi_manager sorumluluğunda.
// ══════════════════════════════════════════════
void initFirebase()
{
    if (restMutex == NULL)
        restMutex = xSemaphoreCreateMutex();

    if (restMutex == NULL)
    {
        Serial.println("[FB] REST mutex olusturulamadi; cloud devre disi");
        firebaseReady = false;
        return;
    }

    if (!hasFirebaseConfig())
    {
        Serial.println("[FB] Firebase veya CA tanimsiz; cloud fail-closed devre disi.");
        return;
    }

    if (!wifiIsConnected())
    {
        Serial.println("[FB] WiFi yok, offline modda.");
        return;
    }

    firebaseReady = true;
    Serial.println("[FB] Firebase REST hazir");

    #if AUTO_INIT_FIREBASE
    initFirebaseStructure();
    #endif

    updateDeviceStatus(0);
}

bool firebaseIsReady()
{
    return firebaseReady;
}

bool firebaseIsConfigured()
{
    return hasFirebaseConfig();
}

// ══════════════════════════════════════════════
//  Cihaz durumu
// ══════════════════════════════════════════════
// Cloud task only. An empty string means no verified snapshot this session.
static String savedCards;

bool updateDeviceStatus(uint64_t activeLearnId)
{
    if (!firebaseReady) return false;

    char learnId[24];
    snprintf(learnId, sizeof(learnId), "%llu", static_cast<unsigned long long>(activeLearnId));
    String body = String("{\"learn_ready\":") + learnId + ","
        "\"is_online\":true,"
        "\"cards_saved\":\"" + jsonEscape(savedCards) + "\","
        "\"remote_unlock\":true,"
        "\"is_locked\":" + String(isSafeLocked() ? "true" : "false") + ","
        "\"last_seen\":" + String(static_cast<uint32_t>(time(nullptr))) + ","
        "\"heartbeat_ms\":{\".sv\":\"timestamp\"},"
        "\"ip\":\""       + WiFi.localIP().toString()  + "\","
        "\"wifi_rssi_dbm\":" + String(WiFi.RSSI()) + ","
        "\"uptime_s\":"     + String(millis() / 1000UL) + ","
        "\"freeHeap\":"   + String((int)ESP.getFreeHeap()) + ","
        "\"state\":\""    + String(getStateName(getState())) + "\","
        "\"firmware\":\"" + String(FIRMWARE_VER) + "\"}";

    String resp;
    if (restRequest("PATCH", "/safe_001/status", body, resp))
        return true;

    Serial.println("[FB] Durum guncellenemedi");
    return false;
}

// ══════════════════════════════════════════════
//  Log gönder
// ══════════════════════════════════════════════
bool sendLog(const String& status, const String& id,
             const char* photoData, size_t photoLen,
             uint32_t eventTimestamp, const char* photoError)
{
    if (!firebaseReady) return false;

    String prefix =
        "{\"event\":\""  + jsonEscape(status) + "\","
        "\"method\":\"" + jsonEscape(id)     + "\","
        "\"timestamp\":" + String(eventTimestamp) + ","
        "\"state\":\"" + jsonEscape(status) + "\","
        "\"received_at\":{\".sv\":\"timestamp\"}";

    const bool hasPhoto = (photoData != nullptr && photoLen > 0);
    String resp;
    bool ok = false;

    if (hasPhoto)
    {
        // Büyük yüksek kaliteli fotoğraf JSON gövdesini internal DRAM yerine PSRAM'de kur.
        constexpr char kPhotoField[] = ",\"photo_base64\":\"";
        constexpr size_t kPhotoFieldLen = sizeof(kPhotoField) - 1;
        constexpr char kSuffix[] = "\"}";
        constexpr size_t kSuffixLen = sizeof(kSuffix) - 1;

        const size_t totalLen = prefix.length() + kPhotoFieldLen + photoLen + kSuffixLen;
        auto* buf = static_cast<uint8_t*>(psramFound() ? ps_malloc(totalLen) : malloc(totalLen));
        if (!buf)
        {
            Serial.println("[FB] Fotograf govdesi icin bellek ayrilamadi");
            return false;
        }

        size_t offset = 0;
        memcpy(buf + offset, prefix.c_str(), prefix.length());
        offset += prefix.length();
        memcpy(buf + offset, kPhotoField, kPhotoFieldLen);
        offset += kPhotoFieldLen;
        memcpy(buf + offset, photoData, photoLen);
        offset += photoLen;
        memcpy(buf + offset, kSuffix, kSuffixLen);
        offset += kSuffixLen;

        ok = restRequestRaw("POST", "/safe_001/logs", buf, offset, resp, nullptr, nullptr, "firebase_photo");
        free(buf);
    }
    else
    {
        if (photoError)
            prefix += ",\"photo_error\":\"" + jsonEscape(photoError) + "\"";
        prefix += "}";
        ok = restRequest("POST", "/safe_001/logs", prefix, resp, nullptr, nullptr, "firebase_audit");
    }

    if (ok)
    {
        Serial.println("[FB] Log gonderildi");
        return true;
    }
    Serial.println("[FB] Log gonderilemedi");
    return false;
}

bool sendLog(const String& status, const String& id, const String& photoBase64,
             uint32_t eventTimestamp, const char* photoError)
{
    return sendLog(status, id,
                   photoBase64.length() > 0 ? photoBase64.c_str() : nullptr,
                   photoBase64.length(),
                   eventTimestamp, photoError);
}

// ══════════════════════════════════════════════
//  Uzak komut kontrolü — cloud yalnızca alarm tetikleyebilir
// ══════════════════════════════════════════════
bool checkRemoteCommands(bool& alarmTrigger)
{
    alarmTrigger = false;

    if (!firebaseReady) return false;

    String resp;
    if (!restRequest("GET", "/safe_001/control/alarm", "", resp))
        return false;

    resp.trim();
    alarmTrigger = (resp == "\"TRIGGER\"");

    if (alarmTrigger)
    {
        if (!restRequest("PUT", "/safe_001/control/alarm", "\"IDLE\"", resp))
        {
            alarmTrigger = false;
            Serial.println("[FB] Komut claim edilemedi; guvenli sekilde reddedildi");
            return false;
        }
    }

    return true;
}

bool remoteUnlockIsFresh(uint64_t requestedAtMs)
{
    constexpr uint64_t kMaxAgeMs = 15000;
    constexpr uint64_t kClockSkewMs = 1000;
    timeval utc{};
    if (gettimeofday(&utc, nullptr) != 0 || utc.tv_sec < 1700000000) return false;

    const uint64_t nowMs = static_cast<uint64_t>(utc.tv_sec) * 1000 + utc.tv_usec / 1000;
    return requestedAtMs > nowMs - kMaxAgeMs && requestedAtMs <= nowMs + kClockSkewMs;
}

bool claimRemoteUnlock(uint64_t& requestedAtMs)
{
    constexpr char kPath[] = "/safe_001/control/unlock";
    String response;
    String etag;
    if (!firebaseReady || !restRequest("GET", kPath, "", response, &etag) || etag.isEmpty())
        return false;

    response.trim();
    if (response.length() != 13) return false;
    uint64_t timestamp = 0;
    for (const char digit : response)
    {
        if (digit < '0' || digit > '9') return false;
        timestamp = timestamp * 10 + (digit - '0');
    }
    if (!remoteUnlockIsFresh(timestamp)) return false;

    // Retain the claimed timestamp so a retried client write cannot replay it.
    const String claimed = "-" + response;
    if (!restRequest("PUT", kPath, claimed, response, nullptr, etag.c_str())) return false;
    requestedAtMs = timestamp;
    return remoteUnlockIsFresh(timestamp);
}

// ══════════════════════════════════════════════
//  Yetkili kart yönetimi
// ══════════════════════════════════════════════
static bool isHexUid(const String& s)
{
    const size_t len = s.length();
    if (len != 8 && len != 14 && len != 20) return false;
    for (size_t i = 0; i < len; ++i)
        if (!isxdigit(static_cast<unsigned char>(s[i]))) return false;
    return true;
}

// Yanıt: {"UID1":"ad1","UID2":"ad2"} veya null. RTDB kuralları isimde tırnak/ters bölüye
// izin vermediği için tırnaklı token'lar sırayla anahtar, değer, anahtar, değer şeklindedir.
bool syncManagedCards()
{
    if (!firebaseReady) return false;

    savedCards = "";
    String resp;
    if (!restRequest("GET", "/safe_001/cards", "", resp)) return false;
    resp.trim();

    ManagedCard cards[kMaxManagedCards]{};
    size_t count = 0;

    if (resp != "null")
    {
        if (!resp.startsWith("{") || !resp.endsWith("}")) return false;
        size_t pos = 0;
        while (true)
        {
            const int keyStart = resp.indexOf('"', pos);
            if (keyStart < 0) break;
            const int keyEnd = resp.indexOf('"', keyStart + 1);
            const int valStart = keyEnd < 0 ? -1 : resp.indexOf('"', keyEnd + 1);
            const int valEnd = valStart < 0 ? -1 : resp.indexOf('"', valStart + 1);
            if (keyEnd < 0 || valStart < 0 || valEnd < 0) return false;

            const String uid  = resp.substring(keyStart + 1, keyEnd);
            const String name = resp.substring(valStart + 1, valEnd);
            if (!isHexUid(uid) || name.isEmpty() || name.length() >= kCardNameMax)
                return false;   // beklenmeyen veri: mevcut listeyi bozma
            if (count >= kMaxManagedCards)
            {
                Serial.println("[CARDS] Ek kart siniri asildi; liste reddedildi");
                return false;
            }

            snprintf(cards[count].uid, sizeof(cards[count].uid), "%s", uid.c_str());
            snprintf(cards[count].name, sizeof(cards[count].name), "%s", name.c_str());
            ++count;
            pos = valEnd + 1;
        }
    }

    if (!cardsReplaceManaged(cards, count)) return false;
    savedCards = resp;
    return true;
}

bool checkLearnRequest(uint64_t& learnId)
{
    learnId = 0;
    if (!firebaseReady) return false;

    String resp;
    String etag;
    if (!restRequest("GET", "/safe_001/control/learn", "", resp, &etag) || etag.isEmpty()) return false;
    resp.trim();
    if (resp.length() != 13) return true;   // null veya 0: istek yok

    uint64_t requestedAtMs = 0;
    for (const char digit : resp)
    {
        if (digit < '0' || digit > '9') return true;
        requestedAtMs = requestedAtMs * 10 + (digit - '0');
    }
    if (!remoteUnlockIsFresh(requestedAtMs)) return true;

    // İsteği tüket; claim başarısızsa tekrar tetiklenmesin.
    const String claimed = "-" + resp;
    if (!restRequest("PUT", "/safe_001/control/learn", claimed, resp, nullptr, etag.c_str())) return false;
    learnId = requestedAtMs;
    return true;
}

bool publishLearnedCard(const char* uid, uint64_t learnId)
{
    if (!firebaseReady || !uid || uid[0] == '\0') return false;
    char id[24];
    snprintf(id, sizeof(id), "%llu", static_cast<unsigned long long>(learnId));
    const String body = String("{\"requestId\":") + id + ",\"uid\":\"" + uid + "\",\"at\":{\".sv\":\"timestamp\"}}";
    String resp;
    return restRequest("PUT", "/safe_001/control/learned", body, resp);
}
