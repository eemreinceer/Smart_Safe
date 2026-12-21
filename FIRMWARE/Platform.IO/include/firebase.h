#pragma once
#include <Arduino.h>
#include <stddef.h>

// ─── Başlatma ───────────────────────────────
void initFirebase();
bool firebaseIsReady();
bool firebaseIsConfigured();
void initFirebaseStructure();

// ─── Log Sistemi ────────────────────────────
bool sendLog(const String& status, const String& id,
             const char* photoData, size_t photoLen,
             uint32_t eventTimestamp = 0, const char* photoError = nullptr);
bool sendLog(const String& status, const String& id, const String& photoBase64 = "",
             uint32_t eventTimestamp = 0, const char* photoError = nullptr);

// ─── Cihaz Durumu ───────────────────────────
bool updateDeviceStatus(uint64_t activeLearnId);

// ─── Uzak Komut Kontrolü (tek SSL) ──────────
bool checkRemoteCommands(bool& alarmTrigger);
bool claimRemoteUnlock(uint64_t& requestedAtMs);
bool remoteUnlockIsFresh(uint64_t requestedAtMs);

// ─── Yetkili Kart Yönetimi (admin panelinden) ─
bool syncManagedCards();                    // /safe_001/cards -> cihaz allowlist (NVS)
bool checkLearnRequest(uint64_t& learnId);   // /safe_001/control/learn (taze istek tüketilir)
bool publishLearnedCard(const char* uid, uint64_t learnId);   // /safe_001/control/learned
