#pragma once

#include <stddef.h>
#include <stdint.h>

// Yetkili kart yönetimi:
//  - OWNER: derleme zamanında gömülü AUTHORIZED_UID_1, panelden silinemez.
//  - Managed: Firebase'den (admin yönetimli) senkronize edilen ek kartlar; NVS'te saklanır.
constexpr size_t kCardUidMax      = 21;  // 20 hex + NUL
constexpr size_t kCardNameMax     = 25;  // 24 karakter + NUL
constexpr size_t kMaxManagedCards = 10;

struct ManagedCard
{
    char uid[kCardUidMax];
    char name[kCardNameMax];
};

enum CardMatch { CARD_NONE = 0, CARD_OWNER = 1, CARD_MANAGED = 2 };

void      initCards();
// UID yetkiliyse label'a "OWNER" veya kart adını yazar.
CardMatch cardsLookup(const char* uid, char* label, size_t labelSize);
// Cloud'dan gelen tam listeyi değiştirir; değişiklik varsa NVS'e yazar.
bool      cardsReplaceManaged(const ManagedCard* cards, size_t count);
size_t    cardsManagedCount();

// Öğrenme modu: pencere açıkken okutulan ilk geçerli kartın UID'si yakalanır.
void cardsStartLearn(uint32_t durationMs, uint64_t requestId);
uint64_t cardsActiveLearnRequest();
bool cardsLearnCapture(const char* uid);
bool cardsPeekLearned(char* uidOut, size_t size, uint64_t& requestId);
void cardsClearLearned(uint64_t requestId);
