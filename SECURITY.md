# Security Policy

## Supported scope

Bu repository bir prototype'tır. `main` branch'in son sürümü için security fix kabul edilir; eski firmware binary'leri desteklenmez.

## Vulnerability reporting

Public issue açıp credential, exploit veya kişisel veri yayınlamayın. GitHub repository sayfasındaki **Security > Report a vulnerability** private reporting kanalını kullanın.

## Secret handling

- `secrets.h`, `.env`, service-account key ve token'lar commit edilmez.
- Firebase device ve dashboard hesapları ayrı olmalıdır.
- Sızan credential yalnızca Git'ten silinmez; derhal revoke/rotate edilir.
- Production key'leri firmware image içinde extraction'a karşı mutlak gizli kabul edilmez. Device authorization minimum yetkiyle ve server-side rules ile sınırlanır.

## Security assumptions

- RC522 UID allowlist, klonlamaya dayanıklı authentication değildir.
- `is_locked`, fiziksel kilit sensörü eklenene kadar commanded state'tir.
- TLS certificate verification ve authenticated OTA zorunludur.
- Kilidi açan yetkilendirme yolu cihazdaki allowlist'e tanımlı fiziksel RFID karttır. Allowlist iki kaynaktan oluşur: derleme zamanında gömülü `OWNER` kartı (`AUTHORIZED_UID_1`, panelden silinemez) ve yalnızca `admin` claim'i olan hesabın web panelinden yönettiği ek kartlar (`/safe_001/cards`, en fazla 10, cihazın NVS belleğinde saklanır).
- Admin hesabı ele geçirilirse saldırgan kendi kartının UID'sini allowlist'e ekleyebilir; admin hesabını ayrı tut, güçlü parola/MFA kullan. Operator hesabı kart ekleyemez/silemez.
