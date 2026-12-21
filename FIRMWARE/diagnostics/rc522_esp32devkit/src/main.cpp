#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

namespace
{
constexpr uint8_t kSckPin = 18;
constexpr uint8_t kMisoPin = 19;
constexpr uint8_t kMosiPin = 23;
constexpr uint8_t kSsPin = 21;
constexpr uint8_t kResetPin = 22;
constexpr unsigned kVersionSamples = 10;
constexpr unsigned long kVersionReportMs = 5000;

MFRC522 reader(kSsPin, kResetPin);
unsigned long lastVersionReport = 0;

bool hasSelfTestReference(uint8_t version)
{
    return version == 0x88 || version == 0x90 || version == 0x91 || version == 0x92;
}
}

void setup()
{
    Serial.begin(115200);
    delay(1500);
    Serial.println("\n[DIAG] ESP32-WROOM + RC522 independent test");
    Serial.printf("[DIAG] SCK=%u MISO=%u MOSI=%u SS=%u RST=%u SPI=%lu Hz\n",
                  kSckPin, kMisoPin, kMosiPin, kSsPin, kResetPin,
                  static_cast<unsigned long>(MFRC522_SPICLOCK));

    SPI.begin(kSckPin, kMisoPin, kMosiPin, kSsPin);
    reader.PCD_Init();
    delay(50);

    const uint8_t firstVersion = reader.PCD_ReadRegister(MFRC522::VersionReg);
    bool stable = true;
    for (unsigned i = 0; i < kVersionSamples; ++i)
    {
        const uint8_t version = reader.PCD_ReadRegister(MFRC522::VersionReg);
        stable = stable && version == firstVersion;
        Serial.printf("[DIAG] Version sample %u/%u: 0x%02X\n",
                      i + 1, kVersionSamples, version);
        delay(50);
    }
    Serial.printf("[DIAG] Version stable: %s\n", stable ? "YES" : "NO");
    reader.PCD_DumpVersionToSerial();

    if (stable && hasSelfTestReference(firstVersion))
    {
        const bool passed = reader.PCD_PerformSelfTest();
        Serial.printf("[DIAG] Self-test: %s\n", passed ? "PASS" : "FAIL");
        // Re-init after both PASS and FAIL: the test changes reader registers.
        reader.PCD_Init();
        delay(50);
    }
    else
    {
        Serial.println("[DIAG] Self-test skipped: unknown/unstable version; not proof of a broken module");
    }

    Serial.println("[DIAG] Scanning for cards; no authorization or actuator commands");
    lastVersionReport = millis();
}

void loop()
{
    if (millis() - lastVersionReport >= kVersionReportMs)
    {
        lastVersionReport = millis();
        Serial.printf("[DIAG] VersionReg: 0x%02X\n",
                      reader.PCD_ReadRegister(MFRC522::VersionReg));
    }

    if (reader.PICC_IsNewCardPresent() && reader.PICC_ReadCardSerial())
    {
        Serial.printf("[DIAG] UID (%u bytes): ", reader.uid.size);
        for (uint8_t i = 0; i < reader.uid.size; ++i)
            Serial.printf("%02X", reader.uid.uidByte[i]);
        Serial.printf(" | SAK: 0x%02X\n", reader.uid.sak);
        reader.PICC_HaltA();
        reader.PCD_StopCrypto1();
    }
    delay(20);
}
