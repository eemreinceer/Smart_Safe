#include "config.h"

#if !SIMULATION_MODE && !RFID_MOCK

#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rfid.h"
#include "cards.h"
#include "rfid_field.h"

// RST pini donanımda 3.3V'a sabit bağlı
MFRC522 rfid(RFID_SS_PIN, MFRC522::UNUSED_PIN);

namespace
{
constexpr uint8_t  kActivationAttempts    = 4;
constexpr uint32_t kActivationRetryMs     = 12;
constexpr uint8_t  kAbsentPollsForRemoval = 3;

RfidFieldSession s_field;

bool    s_targetPresent = false;
bool    s_pendingNoUid  = false;
uint8_t s_absentPolls   = 0;

struct ProbeResult
{
    bool    detected;
    bool    uidValid;
    bool    absenceConfirmed;
    uint8_t uidBytes[10];
    uint8_t uidSize;
};

String uidBytesToHex(const uint8_t* bytes, uint8_t size)
{
    String result;
    result.reserve(size * 2);
    for (uint8_t i = 0; i < size; ++i)
    {
        if (bytes[i] < 0x10)
            result += '0';
        result += String(bytes[i], HEX);
    }
    result.toUpperCase();
    return result;
}

void writeCardInfo(char* outCardInfo, size_t outCardInfoSize, const char* text)
{
    if (outCardInfo && outCardInfoSize > 0)
        snprintf(outCardInfo, outCardInfoSize, "%s", text);
}

bool probeAttempt(ProbeResult& out)
{
    uint8_t atqa[2]{};
    uint8_t atqaLen = sizeof(atqa);

    MFRC522::StatusCode st = rfid.PICC_RequestA(atqa, &atqaLen);
    const bool requestTimedOut = st == MFRC522::STATUS_TIMEOUT;
    if (st != MFRC522::STATUS_OK && st != MFRC522::STATUS_COLLISION)
    {
        atqaLen = sizeof(atqa);
        st = rfid.PICC_WakeupA(atqa, &atqaLen);
    }

    if (st != MFRC522::STATUS_OK && st != MFRC522::STATUS_COLLISION)
    {
        out.absenceConfirmed = requestTimedOut && st == MFRC522::STATUS_TIMEOUT;
        return false;
    }

    out.detected = true;

    const MFRC522::StatusCode sel = rfid.PICC_Select(&rfid.uid, 0);
    if (sel == MFRC522::STATUS_OK && rfid.uid.size > 0)
    {
        out.uidValid = true;
        out.uidSize  = min<uint8_t>(rfid.uid.size, sizeof(out.uidBytes));
        memcpy(out.uidBytes, rfid.uid.uidByte, out.uidSize);
    }

    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return true;
}

ProbeResult probeField()
{
    ProbeResult best{};
    best.absenceConfirmed = true;
    for (uint8_t attempt = 0; attempt < kActivationAttempts; ++attempt)
    {
        ProbeResult current{};
        if (probeAttempt(current))
        {
            best = current;
            if (current.uidValid)
                return best;
        }
        best.absenceConfirmed = best.absenceConfirmed && current.absenceConfirmed;
        if (attempt + 1 < kActivationAttempts)
            vTaskDelay(pdMS_TO_TICKS(kActivationRetryMs));
    }
    return best;
}
} // namespace

// ── Başlatma ─────────────────────────────────
void initRFID()
{
    // ESP32-CAM'de HSPI pinlerini özel olarak tanımla
    SPI.begin(RFID_SCK_PIN, RFID_MISO_PIN, RFID_MOSI_PIN, RFID_SS_PIN);

    rfid.PCD_Init();
    rfid.PCD_SetAntennaGain(MFRC522::RxGain_max);
    rfid.PCD_AntennaOn();
    rfid.PCD_DumpVersionToSerial();   // Modül versiyonunu yazdır

    s_targetPresent = false;
    s_pendingNoUid  = false;
    s_absentPolls   = 0;

    Serial.println("[RFID] ✅ RC522 hazır (RxGain=max)");
    Serial.printf("[RFID] Gomulu OWNER karti: %s | ek kart sayisi: %u\n",
                  strlen(AUTHORIZED_UID_1) > 0 ? "var" : "yok",
                  static_cast<unsigned>(cardsManagedCount()));
}

// ── Kart Okuma ───────────────────────────────
int readRFID(char* outCardInfo, size_t outCardInfoSize, uint32_t& fieldSession)
{
    writeCardInfo(outCardInfo, outCardInfoSize, "");

    const ProbeResult probe = probeField();
    fieldSession = s_field.observe(probe.absenceConfirmed, millis());

    if (probe.detected && probe.uidValid)
    {
        s_absentPolls  = 0;
        s_pendingNoUid = false;

        // Kart antende tutulurken aynı yaklaştırma için tekrar olay üretme.
        if (s_targetPresent)
            return -1;
        s_targetPresent = true;

        const String uid = uidBytesToHex(probe.uidBytes, probe.uidSize);
#if REQUIRE_PROVISIONING
        Serial.println("[RFID] Kart okundu");
#else
        Serial.printf("[RFID] 📡 Kart okundu → UID: %s\n", uid.c_str());
#endif

        writeCardInfo(outCardInfo, outCardInfoSize, uid.c_str());
        return 1;
    }

    if (probe.detected && !probe.uidValid)
    {
        s_absentPolls = 0;
        if (s_targetPresent)
            return -1;

        // Yavaş yaklaşan yetkili karta UID verebilmesi için bir poll şans tanı;
        // ikinci ardışık poll'da da UID yoksa (ör. NFC telefon / uyumsuz kart) yetkisiz say.
        if (!s_pendingNoUid)
        {
            s_pendingNoUid = true;
            return -1;
        }

        s_pendingNoUid  = false;
        s_targetPresent = true;
        Serial.println("[RFID] ❌ RF hedef algilandi fakat UID okunamadi (yetkisiz)");
        writeCardInfo(outCardInfo, outCardInfoSize, "UID:UNREADABLE");
        return -2;
    }

    // Hedef bu poll'da alanda yok: ilk poll'da UID vermeden hızla çekildiyse kaçırma.
    if (s_pendingNoUid)
    {
        s_pendingNoUid  = false;
        s_targetPresent = false;
        s_absentPolls   = 0;
        Serial.println("[RFID] ❌ Kisa RF temasinda UID alinamadi (yetkisiz)");
        writeCardInfo(outCardInfo, outCardInfoSize, "UID:UNREADABLE");
        return -2;
    }

    if (s_targetPresent && ++s_absentPolls >= kAbsentPollsForRemoval)
    {
        s_targetPresent = false;
        s_absentPolls   = 0;
    }

    return -1;
}

#endif
