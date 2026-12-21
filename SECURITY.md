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
- Yerel RFID erişiminde cihaz, gömülü `OWNER` kartını (`AUTHORIZED_UID_1`) ve admin tarafından yönetilen ek kartları doğrular. Ek kart listesi `/safe_001/cards` altında tutulur, en fazla 10 kayıt alır ve çevrimdışı kullanım için NVS'ye kaydedilir. Panel, cihazın NVS teyidini ayrıca gösterir.
- Kart öğrenme penceresi 30 saniyedir ve ilk geçerli UID yakalandığında kapanır. Bu tarama, UID zaten yetkili olsa bile kilidi açmaz. Öğrenme penceresi açıkken uzaktan açma isteği de kilidi açmaz. Yakalanan kartı yetkilendirmek için admin ayrıca kartı kaydetmelidir.
- Uzaktan açma isteğini yalnızca `admin` claim'i olan hesap gönderebilir. Cihaz isteği Firebase üzerinden bir kez alır ve 15 saniyelik geçerlilik süresini, Wi-Fi bağlantısını, kilit komut durumunu, alarmı ve lockdown'ı kontrol eder. Kabul edilen istek 3 saniyelik açma komutu üretir.
- Admin hesabı ele geçirilirse ek kart listesi değiştirilebilir ve uzaktan açma isteği gönderilebilir. Admin hesabını günlük operator hesabından ayrı tutun. Güçlü parola ve hesabın desteklediği MFA yöntemlerini kullanın. Operator kart yönetemez, kart öğrenme başlatamaz veya uzaktan açma isteği gönderemez.
