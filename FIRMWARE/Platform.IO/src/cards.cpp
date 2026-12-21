#include "cards.h"
#include "config.h"

#include <Arduino.h>
#include <Preferences.h>
#include <strings.h>

namespace
{
constexpr char kNvsNamespace[] = "cards";
constexpr char kNvsListKey[]   = "list";
constexpr char kNvsCountKey[]  = "n"; // legacy count, now also guards interrupted writes
constexpr uint8_t kWritePending = 0xff;

// A single NVS blob also represents an empty list. Only the cloud task writes it.
struct CardSnapshot {
    uint8_t count;
    ManagedCard cards[kMaxManagedCards];
};
bool s_persisted = false;
ManagedCard s_cards[kMaxManagedCards];
size_t      s_count = 0;
portMUX_TYPE s_cardsMux = portMUX_INITIALIZER_UNLOCKED;

unsigned long s_learnUntil     = 0;
bool          s_learnedPending = false;
uint64_t      s_learnRequestId = 0;
char          s_learnedUid[kCardUidMax]{};

bool deadlinePending(unsigned long deadline)
{
    return deadline != 0 && static_cast<long>(millis() - deadline) < 0;
}

bool isValidUid(const char* uid)
{
    const size_t len = strlen(uid);
    if (len != 8 && len != 14 && len != 20) return false;
    for (size_t i = 0; i < len; ++i)
        if (!isxdigit(static_cast<unsigned char>(uid[i]))) return false;
    return true;
}
} // namespace

void initCards()
{
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true))
    {
        Serial.println("[CARDS] NVS acilamadi; yalniz gomulu OWNER karti gecerli");
        return;
    }
    CardSnapshot snapshot{};
    auto& loaded = snapshot.cards;
    const uint8_t legacy = prefs.getUChar(kNvsCountKey, 0);
    if (legacy == kWritePending)
    {
        prefs.end();
        Serial.println("[CARDS] Eksik NVS kaydi; senkronizasyona kadar yalniz OWNER");
        return;
    }
    const size_t bytes = prefs.getBytesLength(kNvsListKey);
    if (bytes == sizeof(snapshot))
    {
        s_persisted = prefs.getBytes(kNvsListKey, &snapshot, bytes) == bytes &&
                      snapshot.count <= kMaxManagedCards;
        if (!s_persisted) snapshot.count = 0;
    }
    else
    {
        // Read the previous two-key format once, migrate on the next sync.
        if (legacy && legacy <= kMaxManagedCards && bytes == legacy * sizeof(ManagedCard) &&
            prefs.getBytes(kNvsListKey, loaded, bytes) == bytes)
            snapshot.count = legacy;
    }
    size_t valid = 0;
    for (size_t i = 0; i < snapshot.count; ++i)
    {
        loaded[i].uid[kCardUidMax - 1] = '\0';
        loaded[i].name[kCardNameMax - 1] = '\0';
        if (isValidUid(loaded[i].uid)) loaded[valid++] = loaded[i];
        else s_persisted = false;
    }
    prefs.end();

    portENTER_CRITICAL(&s_cardsMux);
    memcpy(s_cards, loaded, sizeof(loaded));
    s_count = valid;
    portEXIT_CRITICAL(&s_cardsMux);
    Serial.printf("[CARDS] NVS'ten %u ek kart yuklendi\n", static_cast<unsigned>(valid));
}

CardMatch cardsLookup(const char* uid, char* label, size_t labelSize)
{
    if (label && labelSize > 0) label[0] = '\0';
    if (!uid || uid[0] == '\0') return CARD_NONE;

    if (AUTHORIZED_UID_1[0] != '\0' && strcasecmp(uid, AUTHORIZED_UID_1) == 0)
    {
        if (label) snprintf(label, labelSize, "OWNER");
        return CARD_OWNER;
    }

    ManagedCard local[kMaxManagedCards];
    size_t count;
    portENTER_CRITICAL(&s_cardsMux);
    count = s_count;
    memcpy(local, s_cards, sizeof(local));
    portEXIT_CRITICAL(&s_cardsMux);

    for (size_t i = 0; i < count; ++i)
    {
        if (strcasecmp(uid, local[i].uid) == 0)
        {
            const char* rawName = local[i].name;
            const bool reserved = strcasecmp(rawName, "REMOTE") == 0 ||
                                  strcasecmp(rawName, "OWNER") == 0 ||
                                  strcasecmp(rawName, "KART-1") == 0 ||
                                  strncasecmp(rawName, "LOCK:", 5) == 0 ||
                                  strncasecmp(rawName, "UID:", 4) == 0;
            if (label) snprintf(label, labelSize, "%s", reserved ? "RFID" : rawName);
            return CARD_MANAGED;
        }
    }
    return CARD_NONE;
}

size_t cardsManagedCount()
{
    portENTER_CRITICAL(&s_cardsMux);
    const size_t count = s_count;
    portEXIT_CRITICAL(&s_cardsMux);
    return count;
}

bool cardsReplaceManaged(const ManagedCard* cards, size_t count)
{
    if (count > kMaxManagedCards) return false;

    CardSnapshot snapshot{};
    auto& next = snapshot.cards;
    size_t valid = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (!isValidUid(cards[i].uid)) return false;
        // Gömülü OWNER kartı yinelenemez.
        if (AUTHORIZED_UID_1[0] != '\0' && strcasecmp(cards[i].uid, AUTHORIZED_UID_1) == 0) continue;
        next[valid++] = cards[i];
    }

    bool changed;
    portENTER_CRITICAL(&s_cardsMux);
    changed = valid != s_count || memcmp(next, s_cards, sizeof(next)) != 0;
    if (changed)
    {
        memcpy(s_cards, next, sizeof(next));
        s_count = valid;
    }
    portEXIT_CRITICAL(&s_cardsMux);
    if (!changed && s_persisted) return true;

    s_persisted = false;
    snapshot.count = static_cast<uint8_t>(valid);
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) return false;
    CardSnapshot verified{};
    // If power fails after this marker, boot must not restore revoked cards.
    s_persisted = prefs.putUChar(kNvsCountKey, kWritePending) == 1 &&
                  prefs.putBytes(kNvsListKey, &snapshot, sizeof(snapshot)) == sizeof(snapshot) &&
                  prefs.getBytes(kNvsListKey, &verified, sizeof(verified)) == sizeof(verified) &&
                  memcmp(&snapshot, &verified, sizeof(snapshot)) == 0 &&
                  prefs.putUChar(kNvsCountKey, 0) == 1;
    prefs.end();
    if (!s_persisted) Serial.println("[CARDS] NVS dogrulanamadi; tekrar denenecek");
    return s_persisted;
}

void cardsStartLearn(uint32_t durationMs, uint64_t requestId)
{
    unsigned long deadline = millis() + durationMs;
    if (deadline == 0) deadline = 1;
    portENTER_CRITICAL(&s_cardsMux);
    s_learnRequestId = requestId;
    s_learnUntil     = deadline;
    s_learnedPending = false;
    portEXIT_CRITICAL(&s_cardsMux);
}

uint64_t cardsActiveLearnRequest()
{
    portENTER_CRITICAL(&s_cardsMux);
    const uint64_t active = deadlinePending(s_learnUntil) ? s_learnRequestId : 0;
    portEXIT_CRITICAL(&s_cardsMux);
    return active;
}

bool cardsLearnCapture(const char* uid)
{
    if (!uid || !isValidUid(uid)) return false;
    bool captured = false;
    portENTER_CRITICAL(&s_cardsMux);
    if (deadlinePending(s_learnUntil))
    {
        snprintf(s_learnedUid, sizeof(s_learnedUid), "%s", uid);
        s_learnedPending = true;
        s_learnUntil     = 0;   // pencere tek kartla kapanır
        captured         = true;
    }
    portEXIT_CRITICAL(&s_cardsMux);
    return captured;
}

bool cardsPeekLearned(char* uidOut, size_t size, uint64_t& requestId)
{
    bool pending;
    portENTER_CRITICAL(&s_cardsMux);
    pending = s_learnedPending;
    requestId = s_learnRequestId;
    if (pending && uidOut && size > 0) snprintf(uidOut, size, "%s", s_learnedUid);
    portEXIT_CRITICAL(&s_cardsMux);
    return pending;
}

void cardsClearLearned(uint64_t requestId)
{
    portENTER_CRITICAL(&s_cardsMux);
    if (requestId == s_learnRequestId) s_learnedPending = false;
    portEXIT_CRITICAL(&s_cardsMux);
}
