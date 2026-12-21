// ══════════════════════════════════════════════
//  MOCK RFID — Serial üzerinden simülasyon
//
//  Kullanım (Serial Monitor'a yaz):
//    RFID:A1B2C3D4   → config.h'daki UID ile eşleşirse yetkili
//    RFID:XXXXXXXX   → eşleşmezse yetkisiz
// ══════════════════════════════════════════════

#include "config.h"

#if SIMULATION_MODE || RFID_MOCK

#include <Arduino.h>
#include "rfid.h"
#include "cards.h"

static void writeMockCardInfo(char* outCardInfo, size_t outCardInfoSize, const char* text)
{
    if (outCardInfo && outCardInfoSize > 0)
        snprintf(outCardInfo, outCardInfoSize, "%s", text);
}

void initRFID()
{
    Serial.println("[MOCK-RFID] RFID simülasyonu hazır");
    Serial.println("[MOCK-RFID] Komut: RFID:AABBCCDD");
}

int readRFID(char* outCardInfo, size_t outCardInfoSize)
{
    writeMockCardInfo(outCardInfo, outCardInfoSize, "");

    if (!Serial.available())
        return -1;

    String input = Serial.readStringUntil('\n');
    input.trim();
    input.toUpperCase();

    if (!input.startsWith("RFID:"))
        return -1;

    String uid = input.substring(5);
    Serial.printf("[MOCK-RFID] Kart okundu → UID: %s\n", uid.c_str());

    // Yetkili UID listesiyle karşılaştır
    if (uid.length() != 8 && uid.length() != 14 && uid.length() != 20)
    {
        Serial.println("[MOCK-RFID] Gecersiz UID uzunlugu (yetkisiz)");
        writeMockCardInfo(outCardInfo, outCardInfoSize, "UID:INVALID");
        return -2;
    }

    char label[kCardNameMax];
    const CardMatch match = cardsLookup(uid.c_str(), label, sizeof(label));
    if (match != CARD_NONE)
    {
        Serial.printf("[MOCK-RFID] ✅ Yetkili kart: %s (%s)\n", uid.c_str(), label);
        writeMockCardInfo(outCardInfo, outCardInfoSize, label);
        return match;
    }

    Serial.printf("[MOCK-RFID] ❌ Yetkisiz kart: %s\n", uid.c_str());
    char unauthLabel[32];
    snprintf(unauthLabel, sizeof(unauthLabel), "UID:%s", uid.c_str());
    writeMockCardInfo(outCardInfo, outCardInfoSize, unauthLabel);
    return -2;
}

#endif
