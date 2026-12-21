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
static uint32_t s_authNextAttemptAt = 0;
static uint32_t s_authBackoffMs     = 5000;
static uint64_t s_lastUnlockClaimMs = 0;
static uint64_t s_lastLearnClaimMs  = 0;
static uint64_t s_lastAlarmClaimMs  = 0;
static uint64_t s_lastDiagClaimMs   = 0;

static String readBoundedResponse(HTTPClient& http, size_t maxBytes)
{
    String out;
    WiFiClient* stream = http.getStreamPtr();
    if (!stream) return out;

    const int contentLen = http.getSize();
    if (contentLen > 0)
        out.reserve(min(static_cast<size_t>(contentLen), maxBytes) + 1);

    uint8_t buf[128];
    const uint32_t deadline = millis() + 4000;
    while (http.connected() && static_cast<int32_t>(millis() - deadline) < 0 && out.length() < maxBytes)
    {
        if (contentLen >= 0 && out.length() >= static_cast<size_t>(contentLen)) break;
        const int avail = stream->available();
        if (avail <= 0)
        {
            if (contentLen == 0) break;
            delay(5);
            continue;
        }
        const size_t remain = maxBytes - out.length();
        const size_t toRead = min(min(static_cast<size_t>(avail), sizeof(buf)), remain);
        const int got = stream->readBytes(buf, toRead);
        if (got <= 0) break;
        if (!out.concat(reinterpret_cast<const char*>(buf), static_cast<size_t>(got))) break;
    }
    return out;
}

void firebaseDisconnect()
{
    if (!restMutex) return;
    if (xSemaphoreTake(restMutex, pdMS_TO_TICKS(5000)) == pdTRUE)
    {
        resetDbConnection();
        xSemaphoreGive(restMutex);
    }
}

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

    if (s_authNextAttemptAt != 0 && static_cast<int32_t>(millis() - s_authNextAttemptAt) < 0)
    {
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
        response = (code > 0) ? readBoundedResponse(http, 4096) : String();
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
            while (tokenIdx < static_cast<int>(response.length()) &&
                   (response[tokenIdx] == ' ' || response[tokenIdx] == '"')) tokenIdx++;
            int endIdx = response.indexOf('"', tokenIdx);
            if (endIdx > tokenIdx)
            {
                String parsedToken = response.substring(tokenIdx, endIdx);
                if (!parsedToken.isEmpty())
                {
                    idToken = parsedToken;
                    int expiresIdx = response.indexOf("\"expiresIn\":\"");
                    if (expiresIdx < 0) expiresIdx = response.indexOf("\"expiresIn\": \"");
                    if (expiresIdx >= 0)
                    {
                        expiresIdx = response.indexOf(':', expiresIdx) + 1;
                        while (expiresIdx < static_cast<int>(response.length()) &&
                               (response[expiresIdx] == ' ' || response[expiresIdx] == '"')) expiresIdx++;
                        int endExpiresIdx = response.indexOf('"', expiresIdx);
                        if (endExpiresIdx > expiresIdx)
                        {
                            int expiresIn = response.substring(expiresIdx, endExpiresIdx).toInt();
                            tokenExpirationMillis = millis() + static_cast<uint32_t>(max(60, expiresIn - 300)) * 1000UL;
                        }
                        else
                        {
                            tokenExpirationMillis = millis() + 3300UL * 1000UL;
                        }
                    }
                    else
                    {
                        tokenExpirationMillis = millis() + 3300UL * 1000UL;
                    }
                    s_authBackoffMs = 5000;
                    s_authNextAttemptAt = 0;
                    Serial.println("[FB-AUTH] Token alindi, giris basarili!");
                    return true;
                }
            }
        }
        // Asla HTTP 200 gövdesini (idToken / refreshToken içerebilir) seri porta basma.
        Serial.println("[FB-AUTH] HTTP 200 yaniti parse edilemedi");
    }
    else
    {
        Serial.printf("[FB-AUTH] Auth basarisiz: HTTP %d\n", code);
    }

    s_authNextAttemptAt = millis() + s_authBackoffMs;
    if (s_authNextAttemptAt == 0) s_authNextAttemptAt = 1;
    s_authBackoffMs = min<uint32_t>(s_authBackoffMs * 2, 60000);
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

            response = (code > 0) ? readBoundedResponse(dbHttp, path == "/safe_001/cards" ? 4096 : 512) : String();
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
            if (attempt == 0 && loginFirebase())
            {
                url = root + path + ".json?auth=" + idToken;
                continue;
            }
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
    // Reboot/OTA sonrasi cihaz normal cevrimici moda donebilsin diye OTA bayragini kapat.
    clearRemoteOtaFlag();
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
        "\"firmware\":\"" + String(FIRMWARE_VER) + "\","
        "\"reset_reason\":\"" + jsonEscape(getResetReasonName()) + "\"}";

    String resp;
    if (restRequest("PATCH", "/safe_001/status", body, resp))
        return true;

    Serial.println("[FB] Durum guncellenemedi");
    return false;
}

bool publishOtaOfflineStatus()
{
    if (!firebaseReady) return false;

    const String body = String("{\"learn_ready\":0,")
        + "\"is_online\":false,"
        + "\"remote_unlock\":false,"
        + "\"is_locked\":true,"
        + "\"last_seen\":" + String(static_cast<uint32_t>(time(nullptr))) + ","
        + "\"heartbeat_ms\":{\".sv\":\"timestamp\"},"
        + "\"ip\":\"" + WiFi.localIP().toString() + "\","
        + "\"wifi_rssi_dbm\":" + String(WiFi.RSSI()) + ","
        + "\"uptime_s\":" + String(millis() / 1000UL) + ","
        + "\"freeHeap\":" + String((int)ESP.getFreeHeap()) + ","
        + "\"state\":\"OTA_UPDATE\","
        + "\"firmware\":\"" + String(FIRMWARE_VER) + "\","
        + "\"reset_reason\":\"" + jsonEscape(getResetReasonName()) + "\"}";

    String resp;
    return restRequest("PATCH", "/safe_001/status", body, resp);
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

static bool claimTimestampControl(const char* path,
                                  uint64_t& requestedAtMs,
                                  uint64_t& lastClaimedMs,
                                  bool& claimed)
{
    claimed = false;
    requestedAtMs = 0;
    if (!firebaseReady) return false;

    String response;
    String etag;
    if (!restRequest("GET", path, "", response, &etag) || etag.isEmpty())
        return false;

    response.trim();
    if (response.length() != 13) return true; // null, 0 veya zaten claim edilmis (-...)

    uint64_t timestamp = 0;
    for (const char digit : response)
    {
        if (digit < '0' || digit > '9') return true;
        timestamp = timestamp * 10 + (digit - '0');
    }
    if (timestamp <= lastClaimedMs || !remoteUnlockIsFresh(timestamp)) return true;

    // Retain the claimed timestamp so a retried client write cannot replay it.
    const String marker = "-" + response;
    if (!restRequest("PUT", path, marker, response, nullptr, etag.c_str()))
        return false;

    if (!remoteUnlockIsFresh(timestamp)) return true;
    lastClaimedMs = timestamp;
    requestedAtMs = timestamp;
    claimed = true;
    return true;
}

// ══════════════════════════════════════════════
//  Uzak komut kontrolü (zaman damgalı + ETag claim)
// ══════════════════════════════════════════════
bool checkRemoteCommands(bool& alarmTrigger)
{
    alarmTrigger = false;
    uint64_t requestedAtMs = 0;
    return claimTimestampControl("/safe_001/control/alarm", requestedAtMs, s_lastAlarmClaimMs, alarmTrigger);
}

bool remoteUnlockIsFresh(uint64_t requestedAtMs)
{
    constexpr uint64_t kMaxAgeMs = 15000;
    constexpr uint64_t kClockSkewMs = 1000;
    timeval utc{};
    if (gettimeofday(&utc, nullptr) != 0 || utc.tv_sec < 1700000000) return false;

    const uint64_t nowMs = static_cast<uint64_t>(utc.tv_sec) * 1000 + utc.tv_usec / 1000;
    return nowMs >= kMaxAgeMs && requestedAtMs > nowMs - kMaxAgeMs && requestedAtMs <= nowMs + kClockSkewMs;
}

bool claimRemoteUnlock(uint64_t& requestedAtMs)
{
    bool claimed = false;
    claimTimestampControl("/safe_001/control/unlock", requestedAtMs, s_lastUnlockClaimMs, claimed);
    return claimed;
}

bool checkRemoteOtaEnabled(bool& enabled)
{
    enabled = false;
    if (!firebaseReady) return false;

    String resp;
    if (!restRequest("GET", "/safe_001/control/ota", "", resp)) return false;
    resp.trim();
    enabled = (resp == "true");
    return true;
}

bool clearRemoteOtaFlag()
{
    if (!firebaseReady) return false;
    String resp;
    return restRequest("PUT", "/safe_001/control/ota", "false", resp);
}

bool claimRemoteDiag(uint64_t& requestedAtMs)
{
    bool claimed = false;
    claimTimestampControl("/safe_001/control/diag", requestedAtMs, s_lastDiagClaimMs, claimed);
    return claimed;
}

bool publishDiagLog(uint64_t requestId, const char* text, size_t len)
{
    if (!firebaseReady || !text) return false;
    const size_t safeLen = min<size_t>(len, 2600);
    String safeText;
    safeText.reserve(safeLen + 1);
    safeText.concat(text, safeLen);
    String escaped = jsonEscape(safeText);
    if (escaped.length() > 4096)
        escaped.remove(4096);

    char id[24];
    snprintf(id, sizeof(id), "%llu", static_cast<unsigned long long>(requestId));
    const String body = String("{\"requestId\":") + id +
                        ",\"at\":{\".sv\":\"timestamp\"},\"text\":\"" + escaped + "\"}";
    String resp;
    return restRequest("PUT", "/safe_001/diag/log", body, resp, nullptr, nullptr, "firebase_diag");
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

static bool isValidManagedCardName(const String& name)
{
    if (name.isEmpty() || name.length() >= kCardNameMax) return false;
    if (name.startsWith(" ") || name.endsWith(" ")) return false;
    for (size_t i = 0; i < name.length(); ++i)
    {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                        (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '.' || c == '-';
        if (!ok) return false;
    }
    if (name.equalsIgnoreCase("OWNER") || name.equalsIgnoreCase("KART-1") || name.equalsIgnoreCase("REMOTE"))
        return false;
    if (name.length() >= 5 && strncasecmp(name.c_str(), "LOCK:", 5) == 0) return false;
    if (name.length() >= 4 && strncasecmp(name.c_str(), "UID:", 4) == 0) return false;
    return true;
}

static bool skipJsonWhitespace(const String& s, size_t& pos)
{
    while (pos < s.length() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\r' || s[pos] == '\n'))
        ++pos;
    return pos < s.length();
}

static bool parseJsonSimpleString(const String& s, size_t& pos, String& out)
{
    if (!skipJsonWhitespace(s, pos) || s[pos] != '"') return false;
    ++pos;
    const size_t start = pos;
    while (pos < s.length() && s[pos] != '"')
    {
        if (s[pos] == '\\' || static_cast<unsigned char>(s[pos]) < 0x20) return false;
        ++pos;
    }
    if (pos >= s.length() || s[pos] != '"') return false;
    out = s.substring(start, pos);
    ++pos;
    return true;
}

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
        size_t pos = 0;
        if (!skipJsonWhitespace(resp, pos) || resp[pos] != '{') return false;
        ++pos;
        if (!skipJsonWhitespace(resp, pos)) return false;
        if (resp[pos] == '}')
        {
            ++pos;
        }
        else
        {
            while (true)
            {
                String uid;
                String name;
                if (!parseJsonSimpleString(resp, pos, uid)) return false;
                if (!skipJsonWhitespace(resp, pos) || resp[pos] != ':') return false;
                ++pos;
                if (!parseJsonSimpleString(resp, pos, name)) return false;
                if (!isHexUid(uid) || !isValidManagedCardName(name)) return false;
                if (count >= kMaxManagedCards)
                {
                    Serial.println("[CARDS] Ek kart siniri asildi; liste reddedildi");
                    return false;
                }
                snprintf(cards[count].uid, sizeof(cards[count].uid), "%s", uid.c_str());
                snprintf(cards[count].name, sizeof(cards[count].name), "%s", name.c_str());
                ++count;

                if (!skipJsonWhitespace(resp, pos)) return false;
                if (resp[pos] == ',') { ++pos; continue; }
                if (resp[pos] == '}') { ++pos; break; }
                return false;
            }
        }
        if (skipJsonWhitespace(resp, pos)) return false;
    }

    if (!cardsReplaceManaged(cards, count)) return false;
    savedCards = resp;
    return true;
}

bool checkLearnRequest(uint64_t& learnId)
{
    bool claimed = false;
    const bool ok = claimTimestampControl("/safe_001/control/learn", learnId, s_lastLearnClaimMs, claimed);
    if (!ok || !claimed) learnId = 0;
    return ok;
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
