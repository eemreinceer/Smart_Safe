#ifndef CONFIG_H
#define CONFIG_H

// ══════════════════════════════════════════════
//  SİMÜLASYON MODU
//  true  → Donanım yok, Serial ile test
//  false → Gerçek sensörler bağlı
// ══════════════════════════════════════════════
#ifndef SIMULATION_MODE
#define SIMULATION_MODE 1
#endif
#ifndef RFID_MOCK
#define RFID_MOCK SIMULATION_MODE
#endif
#ifndef REQUIRE_PROVISIONING
#define REQUIRE_PROVISIONING 0
#endif
#ifndef NET_LOG_ENABLE
#define NET_LOG_ENABLE 0
#endif
#ifndef NET_LOG_PORT
#define NET_LOG_PORT 2323
#endif

// ══════════════════════════════════════════════
//  WiFi Ayarları
// ══════════════════════════════════════════════
// Wokwi simulator için Wokwi-GUEST kullanın (şifresiz, internet açık).
// Gerçek donanımda kendi WiFi'nızı yazın.
#if !SIMULATION_MODE && __has_include("secrets.h")
#include "secrets.h"
#define HAS_DEVICE_SECRETS 1
#else
#define HAS_DEVICE_SECRETS 0
#if SIMULATION_MODE
#define WIFI_SSID                 "Wokwi-GUEST"
#define WIFI_PASSWORD             ""
#define FIREBASE_API_KEY          ""
#define FIREBASE_DATABASE_URL     ""
#define FIREBASE_AUTH_EMAIL       ""
#define FIREBASE_AUTH_PASSWORD    ""
#define FIREBASE_ROOT_CA_PEM      ""
#define OTA_PASSWORD_HASH         ""
#define AUTHORIZED_UID_1          "A1B2C3D4"
#define AUTHORIZED_UID_2          ""
#define AUTHORIZED_UID_3          ""
#else
// Real hardware must never inherit simulator credentials or a demo UID.
#define WIFI_SSID                 ""
#define WIFI_PASSWORD             ""
#define FIREBASE_API_KEY          ""
#define FIREBASE_DATABASE_URL     ""
#define FIREBASE_AUTH_EMAIL       ""
#define FIREBASE_AUTH_PASSWORD    ""
#define FIREBASE_ROOT_CA_PEM      ""
#define OTA_PASSWORD_HASH         ""
#define AUTHORIZED_UID_1          ""
#define AUTHORIZED_UID_2          ""
#define AUTHORIZED_UID_3          ""
#endif
#endif

#ifndef DEVICE_SECRETS_PROVISIONED
#define DEVICE_SECRETS_PROVISIONED 0
#endif

// ══════════════════════════════════════════════
//  Firebase Ayarları
// ══════════════════════════════════════════════
#define API_KEY            FIREBASE_API_KEY
#define DATABASE_URL       FIREBASE_DATABASE_URL
#define AUTO_INIT_FIREBASE 1

// ══════════════════════════════════════════════
//  NTP Ayarları
// ══════════════════════════════════════════════
#define NTP_SERVER      "pool.ntp.org"
#define NTP_GMT_OFFSET  10800
#define NTP_DAYLIGHT    0

// ══════════════════════════════════════════════
//  Cihaz Bilgileri
// ══════════════════════════════════════════════
#define DEVICE_ID       "safe_001"
#define FIRMWARE_VER    "1.1.5"

// ══════════════════════════════════════════════
//  Sistem Ayarları
// ══════════════════════════════════════════════
#define LOCKDOWN_DURATION_MS  30000
#define ALARM_DURATION_MS     10000
#define MAX_FAIL_ATTEMPTS     3
#define LOCK_OPEN_DURATION_MS 3000
#define LOCK_OPEN_WARN_AFTER_MS     60000UL
#define LOCK_OPEN_ALARM_DURATION_MS 30000UL
#define LOCK_OPEN_ALARM_REPLAY_MS   10000UL
#define RFID_EVENT_MAX_AGE_MS 2000

// ══════════════════════════════════════════════
//  Kilit (Solenoid) Ayarları
// ══════════════════════════════════════════════
#define SOLENOID_MAX_ON_MS 3000

// Kilit sensörü (varsayılan: devre dışı, sensörsüz çalışma)
#ifndef LOCK_SENSE_PIN
#define LOCK_SENSE_PIN -1
#endif
#ifndef LOCK_SENSE_ENABLED
#define LOCK_SENSE_ENABLED 0
#endif
#ifndef LOCK_SENSE_ACTIVE_LOW
#define LOCK_SENSE_ACTIVE_LOW 1
#endif

// GPIO16 / PSRAM CS# koruması: PSRAM etkinse GPIO16 sensör pini olarak KULLANILAMAZ
#if !SIMULATION_MODE && defined(BOARD_HAS_PSRAM) && (LOCK_SENSE_PIN == 16)
#error "GPIO16 cannot be used as LOCK_SENSE_PIN when BOARD_HAS_PSRAM is defined (PSRAM CS# conflict)"
#endif

// ══════════════════════════════════════════════
//  Yetkili RFID Kart UID'leri
//  OWNER = AUTHORIZED_UID_1 (derleme zamanında gömülü, silinemez).
//  Ek yetkili kartlar web panelinden admin tarafından yönetilir;
//  listede olmayan tüm kart/NFC okumaları yetkisiz kabul edilir.
//  Format: 4/7/10 byte UID, 8/14/20 büyük harf hex karakter.
// ══════════════════════════════════════════════
// AUTHORIZED_UID_1 gömülü OWNER kartıdır (cards.cpp). Ek kartlar panelden yönetilir.

#if REQUIRE_PROVISIONING
static_assert(HAS_DEVICE_SECRETS,
              "Production firmware requires include/secrets.h");
static_assert(DEVICE_SECRETS_PROVISIONED == 1,
              "Set DEVICE_SECRETS_PROVISIONED to 1 after replacing every template value");
static_assert(sizeof(AUTHORIZED_UID_1) > 1,
              "Production firmware requires at least AUTHORIZED_UID_1 in secrets.h");
static_assert(sizeof(WIFI_SSID) > 1,
              "Production firmware requires WIFI_SSID in secrets.h");
static_assert(sizeof(FIREBASE_API_KEY) > 1,
              "Production firmware requires FIREBASE_API_KEY in secrets.h");
static_assert(sizeof(FIREBASE_DATABASE_URL) > 1,
              "Production firmware requires FIREBASE_DATABASE_URL in secrets.h");
static_assert(sizeof(FIREBASE_AUTH_EMAIL) > 1,
              "Production firmware requires FIREBASE_AUTH_EMAIL in secrets.h");
static_assert(sizeof(FIREBASE_AUTH_PASSWORD) > 1,
              "Production firmware requires FIREBASE_AUTH_PASSWORD in secrets.h");
static_assert(sizeof(FIREBASE_ROOT_CA_PEM) > 1,
              "Production firmware requires FIREBASE_ROOT_CA_PEM in secrets.h");
#endif

// ══════════════════════════════════════════════
//  Pin Tanımları (GERÇEK DONANIM)
//  ESP32-CAM AI Thinker, SCH-R7 netlist ile doğrulandı.
//  microSD kullanılamaz; GPIO4 onboard flash LED ile paylaşılır.
// ══════════════════════════════════════════════
#if !SIMULATION_MODE

    // Solenoid kilit (IRLZ44N MOSFET Gate)
    #define RELAY_PIN        2

    // RC522 RFID — HSPI (özel pin mapping)
    #define RFID_SS_PIN     15   // SDA/SS
    #define RFID_SCK_PIN    14   // SCK
    #define RFID_MISO_PIN    4   // MISO
    #define RFID_MOSI_PIN   13   // MOSI
    // RST → 3.3V'a sabit bağlı (UNUSED_PIN)

    // DFPlayer Mini — UART (tek yönlü, sadece TX)
    #define DF_TX           12   // ESP32 TX → DFPlayer RX
    // DF_RX bağlı değil, ACK devre dışı
    #define DF_ALARM_VOLUME  10   // İlk fiziksel test için düşük seviye (0..30)
    #define DF_ALARM_TRACK   1    // /mp3/0001.mp3

#endif

#endif
