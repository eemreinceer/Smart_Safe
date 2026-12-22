# SmartSafe sistem mimarisi ve görev dağılımı

**Durum** Çalışma planı. Kodun ve sahadaki cihazın bu hedefleri karşıladığı, ilgili kabul testleriyle ayrı doğrulanır.

## Katmanlar ve sınırlar

| Katman | Bileşen | Sözleşme |
|---|---|---|
| Mekanik | Kasa, sürgü, solenoid | Sürgü hareketi ve konumu fiziksel doğrulama gerektirir. Komut durumu panelde ayrı kalır. |
| Güç | 12 V solenoid yolu, MOSFET, LM2596 ve lojik besleme | Güç yolu şema ve gerçek modül verileriyle doğrulanır. İlk enerjilendirme ve süre ölçümünde bring-up checklist kullanılır. |
| Low-level control | ESP32-CAM, RC522, solenoid çıkışı, DFPlayer | Solenoidin bağımsız ve uzatılamayan HIGH süresi ağ, kamera ve güvenlik kuyruğundan etkilenmemeli. Reset, alarm ve OTA davranışında çıkış güvenli duruma geçmeli. |
| Sensing / perception | UID okuma ve alan boşluğu, kamera olay görüntüsü, opsiyonel sürgü sensörü | Aynı RF alan oturumunda öğrenilen kart tekrar açma üretmemeli. Sensör takılı/değil ve fiziksel konum ayrı temsil edilmeli. GPIO16 sensör için kullanılmaz. |
| Communication | Wi-Fi, TLS/RTDB, OTA | Paylaşılan HTTP/TLS nesnesinin tek sahibi olmalı. Yeniden bağlantı veya yükleme yerel güvenlik kararını durdurmamalı. |
| High-level control | Yerel allowlist, firmware güvenlik task’ı, Firebase RTDB ve dashboard | Yerel erişim kararı cihazda. Bulut komutu admin yetkisi, tazelik ve tek seferlik claim ile sınırlandırılır. Panel ve firmware komutun niyetini aynı şekilde yorumlamalı. |
| Safety / audit | Deadline, lockdown, OTA inhibit, offline queue, olay kaydı | Kamera ve bulut aksasa bile çıkış süre sınırı işler. Saat güvenilir değilse olay zamanı bilinmiyor kalır. Olay alım zamanı ayrı tutulur. |

```mermaid
flowchart LR
  Card[RC522] --> Sec[Firmware güvenlik kararı]
  Sec --> Lock[Solenoid sürücüsü ve süre sınırı]
  Sec --> Audit[Olay ve offline queue]
  Audit --> RTDB[Firebase RTDB]
  Admin[Admin dashboard] --> RTDB
  RTDB --> Sec
  Sensor[Opsiyonel fiziksel konum] --> Sec
```

## Değişiklik kararı

Tek sorumluluk, düşük bağımlılık ve test edilebilir küçük değişiklikleri koru. Donanım sürücüsünü iş mantığından ayır. Ortak sözleşmeyi değiştirmeden önce gerekçeyi, etkilenen modülleri, eski istemcilerin davranışını, çakışmaları, güvenlik ve bakım maliyetini, alternatifleri ve geri dönüş yolunu plana yaz. Kritik kararlarda proje sahibinin onayını kaydet. Auth, kilit, OTA, elektriksel çıkış ve pin değişikliklerini yüksek riskli incele.

## Uygulama paketleri

Aşağıdaki liste atama veya uygulama onayı değildir. Antigravity planlar ve bağımsız inceler. Varsayılan uygulayıcı `opencode` olur. İstisnai uygulayıcı için Codex kararı ve ayrı reviewer gerekir. Uzmanlık başlıkları yeni ajan veya ayrı onay yetkisi oluşturmaz. Baş mühendis onay kaydında kilit kapsamını kesinleştirir.

| İş | Öncelik ve sorumlu rol | Beklenen kapsam ve bağımlılık |
|---|---|---|
| SS-P0-01 | P0 · Aktüatör firmware | Solenoid deadline, GPIO16 varsayılan kapatma, mock ve testler. Hata, retry, wraparound, alarm, OTA inhibit ve queue baskısı. Cihaz üzerinde çıkış ölçümü ayrı kabul. |
| SS-P0-02 | P0 · Firmware, panel ve RTDB | Remote açma ile kapatma niyetini ayıran sözleşme. Eski panel/yeni firmware ve tersi için uyumluluk testleri. SS-P0-01 ile ortak dosyalar sırayla devredilir. Geciken kapatma hiçbir sürüm kombinasyonunda açma üretmemeli. |
| SS-P1-01 | P1 · Firebase firmware | Kalıcı istemciyi ve token’ı tek mutex ile koru. Hata sonrası ikinci istek ilerlemeli. Audit/WDT işi aynı dosyaları etkiliyorsa sıralı yürüt. |
| SS-P1-02 | P1 · Bulut ve panel | Öğrenme sonucunu aktif claim’e bağla, önceki sonucu güvenli biçimde değiştir. Panel ve güvenlik kurallarını emulator ile geri doğrula. |
| SS-P1-03 | P1 · CI | Mevcut firmware-ci, Node 24, Java 25 ve emulator portu 19011. Clean checkout build ve test. Mükerrer workflow veya production credential artifact ekleme. |
| SS-P1-04 | P1 · Firmware platform | Provisioning ayırımı, güvenilir NTP ve audit timestamp, offlinequeue ölçümleri. SS-P1-01 ile ortak dosyalar için Antigravity sıra ve devir kaydı tutar. |
| SS-HW-01 | Donanım kararı · Elektronik | Solenoid çalışma sınıfı, MOSFET ve opsiyonel sürgü sensörü için şema, teknik kaynak ve ölçüm planı. Fiziksel değişiklik ayrı yetki gerektirir. |

## Entegrasyon ve yayın kapıları

- Yerel kabul için ilgili host regresyonları, firmware build’leri ve Firebase emulator testleri. Cihaz veya canlı Firebase’in güncel durumu bu testlerden çıkarılmaz.
- Uzaktan komut sözleşmesi değişirse rollout/rollback sırası ve sürüm matrisi baş mühendisçe incelenir. Eski komutların süresi dolmadan veya güvenli şekilde boşaltılmadan protokol varsayımları değiştirilmez.
- Solenoid süre testi önce mock, sonra solenoid bağlı değilken çıkış ölçümüyle yapılır. Üretim OTA’sında imaj ve hedef doğrulanır; sürüm ve taze heartbeat, gerçek yükleme sonrası ayrı teyit edilir.
- Her ajan ayrı branch ve worktree kullanır. Ortak kaynakları paralel değiştirmek yerine onaylı API sınırlarında dosya sahipliğini ayır. Aynı dosyaya ihtiyaç duyan işleri sıraya al. Bunun bedeli kısa bir bekleme olabilir ve karşılığında sessiz diff çakışması önlenir.
