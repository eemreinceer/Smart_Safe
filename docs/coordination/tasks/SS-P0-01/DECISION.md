# SS-P0-01 · Teknik inceleme kararları

## Rev 3 · İstisnai uygulayıcı devri onaylandı

Proje sahibinin talimatıyla bu düzeltmenin uygulayıcısı Antigravity, bağımsız reviewer’ı Codex’tir. Bu karar, önceki görev dağılımının yerini yalnız SS-P0-01 rev 3 düzeltmesi için alır. Plan `b39481c`, uygulama koşulları `98f536a` ve REVIEW-01 (`8cbc3fa`) için `b08e966` düzeltme kararı geçerlidir.

- Antigravity, incelenmiş ürün commit’i `95102bd37666175733d4d37534c2a0ce6c865a85` üzerinden `agent/antigravity/ss-p0-01-impl` dalında, `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl` içinde çalışır. OpenCode’un `c33ce74` dalı ve sekiz dosyalık WIP’i yerinde korunur. Hatalı kök handoff’u bu tabanda yoktur.
- Plan §4’teki 11 ürün kilidinin OpenCode’dan Antigravity’ye devri yetkilidir. Yazma öncesi 11 yol birlikte `--agent antigravity --task SS-P0-01 --revision 3` ile doğrulanır. Antigravity, ürün commit’inden sonra ayrı kilit ve commit ile `docs/coordination/tasks/SS-P0-01/HANDOFF-02.md` teslimini yapar.
- Codex, `faa3d4b77ac543bbb4b9f40960de7757ce1c194c..yeni_ürün_SHA` diff’ini, REVIEW-01 bulgularını ve yeni SHA’ya bağlı test kanıtlarını bağımsız inceleyerek REVIEW-02 kararını verir. Kanıtın yeniden kullanımı için test, ortam, çözülmüş bağımlılıklar ve yapılandırma eşleşmelidir. SS-P0-02 ayrı başlangıç kararını bekler.

## Rev 3 · APPROVED · 23 Aralık 2026

Plan `b39481c8bef13c5fdd713ec75b2b1c8bb1f0a86a`, ürün tabanı `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`. Antigravity yönetiminde OpenCode, `agent/opencode/ss-p0-01` ve ayrı `Smart_Safe-opencode-p0-01` worktree’sinde yalnız plan §4’teki 11 yolu rev 3 adına birlikte kilitleyip doğrulayarak uygulamaya başlayabilir. Tek açma çağırıcısı tabanda doğrulandı. Timer işlemlerini seri yürüt, spinlock ile korunan alanları tüm okuyucularda aynı kilitle oku. Mutex oluşturma/alma hatasında HIGH üretme; callback/servis süre kontrolü ve LOW geçişi atomik olsun. Bu hata yollarını host testte göster.

§6.1 bağlantı testi gerçek taskSystem adımını derleyip bağlamalı; yalnız extern bildirimi/test kopyası yeterli değildir. Teslimde çalışan tam komutu ver. GPIO16 negatif testinde aynı tanı satırında beklenen config.h #error mesajını ara. İki dalın testlerini ürün SHA ve ortamla ilişkilendir. Antigravity bağımsız incelemesi ve Codex teknik kabulü gereklidir.


## Rev 2 · CHANGES_REQUESTED · 23 Aralık 2026

Codex planı `agent/antigravity/ss-p0-01` @ `41563f6d65564ba293c9984b420b18fd1f2a4ee4` ve ürün tabanını `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` inceledi. Rev 2 WIP envanterini, sensör telemetrisinin ertelenmesini ve iki sürücü için ayrı test hedeflerini belgeliyor. 3000 ms yazılım hedefidir. Fiziksel darbe ve tekrar sınırı SS-HW-01 kapsamında açıktır.

1. **HIGH · Pulse sahipliği (plan §2, §6.1).** Planda LOW sonrasında spinlock dışında stop var. Eski stop ile sonraki reset farklı yürütme bağlamlarında sıralanabiliyorsa yeni darbenin timer’ı iptal edilebilir. Benzer biçimde, arm sırasında sıradan bir kapatma isteği gelirse GPIO zaten LOW olduğundan yalnız durum bitini kontrol etmek bekleyen arm işlemini iptal etmeye yetmeyebilir. Rev 3 her çağrının sahibini tabandaki çağrı yerleriyle gösterir. Olası sıralamalarda iptal önceliğini tanımlar ve olanaksız dediği sıralamaların nedenini belgeler. Test, eski callback kadar eski stop ve arm sırasında kapanmayı da kapsar.
2. **HIGH · Deadline ve ölçüm (plan §2).** Tabanın `tasks.cpp:356–395` döngüsünde servis dışında OTA doğrulama, log ve durum sorguları var. Sondaki 50 ms göreli bekleme en uzun servis aralığını belirlemez. Rev 3 arm başlangıcını, GPIO HIGH kenarını ve LOW kenarını ayrı tanımlar. Arm gecikirse güvenli biçimde kısalan darbenin kabulünü açıklar. +50/+100 ms hedeflerinin koşullarını, iki yol gecikirse davranışı ve fiziksel ölçüm kapısını gösterir. Host saati donanım zamanlama kanıtı sayılmaz.
3. **MEDIUM · Testin doğru nedenle geçmesi (plan §6).** GPIO16 negatif testindeki terslenmiş derleyici çıkışı eksik header veya test dosyasıyla da geçer. Aynı fixture için önce geçerli pinle başarılı derleme, sonra 16 ile yalnız beklenen PSRAM tanısı aranır. İki build ve dashboard/emulator komutlarının her biri için başlangıç dizini belirtilir. Kuyruk senaryosunda elle `serviceLock()` çağırmak yerine taskSystem servis bağlantısının nasıl doğrulanacağı yazılır.
4. **HIGH · Bağımlılık (§7).** [SS-P0-02 kararı](../SS-P0-02/DECISION.md) geçerlidir. Mevcut admin uzaktan açma korunur. Yeni komut kanalı/capability eklenmez. Eski panelin kapatma niyetini açmaya dönüştürebilen sürüm eşleşmesi için iki planın ortak kabul ve geri dönüş koşulu gerekir.

**Görevlendirme.** Antigravity rev 3 planının sahibi ve OpenCode görev yöneticisidir. Aynı plan dalında yalnız `docs/coordination/tasks/SS-P0-01/PLAN.md` revize edilebilir. Yazmadan önce mevcut rev 2 plan kilidini sahibi rev 3’e geçirip kontrol eder. OpenCode, Antigravity üzerinden yalnız salt okunur çağrı sırası ve test matrisi hazırlayıp Antigravity’ye teslim eder. Her satırda önkoşul, gözlenebilir çıktı ve doğrulama katmanı bulunur. Antigravity rev 3 tam SHA ve matrisi Codex’e sunar. Yeni teknik karara kadar ürün uygulaması kapalıdır.

## Rev 1 inceleme kararı

**CHANGES_REQUESTED · 22 Aralık 2026 · Codex · COORD-5**
[Antigravity planı](https://github.com/eemreinceer/Smart_Safe/blob/55ff87e99a18c6842e46403ec035349f22ef88e2/docs/coordination/tasks/SS-P0-01/PLAN.md) · `agent/antigravity/ss-p0-01` · `55ff87e99a18c6842e46403ec035349f22ef88e2`
Önerilen taban `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`, önerilen uygulayıcı `opencode`. Ürün dosyası ve uygulama izni yok. Kararın kaynağı bu kayıt ve proje sahibinin 22 Aralık çoklu ajan talimatıdır. Yalnız [planlama devri](../../ANTIGRAVITY_HANDOFF.md) geçerlidir.

## Rev 2 için zorunlu düzeltmeler

1. **HIGH · Başlangıç ve sahiplik.** Rev 1 eski protokole ve eksik WIP envanterine dayanıyor. [Taban kaydındaki](../../BASELINE.md) 22 değişen ve 25 ek dosyayı salt okunur karşılaştır. Solenoid kodu, varsayılan kapalı sensör, mock ve testlerin bir bölümü zaten var. Her yol için koru/uyarla/yeniden yaz gerekçesi ve sahibin devir kanıtı gerekli. Stash apply/pop/drop yok. Yeni tabanda ürün dışı dosyaları taşıma. Uygulama worktree’sinde script yoksa aynı Git ortak dizinindeki doğrulanmış koordinasyon scriptini kullan.
2. **CRITICAL · Çıkış süresi.** Tabanın `lock_real.cpp:20–47` kodunda HIGH sonrası otomatik kesme yok. İlk enerjilenmede uzatılamayan hedefi, zaman kaynağını, dispatch gecikmesini, ölçüm toleransını ve kabul eşiğini ayır. 3000 ms şimdilik yazılım hedefidir. Timer ile taskSystem aynı MCU’ya bağlıdır. Gecikmiş callback ve periyodik servis tek başına garantili fiziksel üst sınır sağlamaz. İzin verilen darbe ve tekrar oranı donanım kanıtına bağlanmalı. Gerekirse bağımsız donanımsal kesme seçeneği proje sahibine sunulmalı.
3. **HIGH · Test boşluğu.** Gerçek ve mock sürücüye ayrı test komutları ekle. Timer oluşturma/reset hatası, iptal başarısızlığı, eski callback, erken kapama ve yeni darbe, sayaç taşması, yeniden açma, arm sırasında OTA inhibit, alarm, timer gecikmesi ve dolu kuyrukta yedek kapanmayı test et. GPIO LOW geçişi log, ağ ve bildirimden önce olsun. Spinlock içinde bekleme veya task bildirimi olmasın. Kapanma bildirimi iki servis çağrısı arasındaki geçişi de yakalasın. GPIO16 negatif build ve sensörsüz durumda fiziksel konumun bilinmiyor kalması için okuma testi ekle. Sensör telemetrisi ayrı değişiklikse gerekçelendir veya ertele.
4. **CRITICAL · Komut niyeti.** Panelde `web/script.js:776–804` ve firmware’de `security_manager.cpp:415–461` aynı komutu iki yönlü kullanıyor. Kapatma isteği işlenmeden otomatik kapanırsa toggle yeniden açabilir. SS-P0-02 taslağını şimdi hazırla. Ortak dosyaları sırayla, kilit devriyle işle. Eski/yeni panel × eski/yeni firmware, eski bekleyen istek, stale status, tekrar, yetkisiz rol, süre aşımı, tek claim, alarm/OTA ve OWNER öğrenme testlerini tanımla. Belirsiz kapatma hiçbir zaman açma üretmemeli. Yeni protokolde admin uzaktan açma korunmalı. İki sözleşme birlikte doğrulanmadan P0-01 tek başına sahaya çıkamaz.

## Kabul sınırı

Antigravity rev 2’de tam taban, worktree, izinli/korunan yollar, kabul ölçütleri, test komutları, rollback ve bağımsız incelemeyi belirtir. Yetki ancak yeni yazılı kararla açılır. Solenoid ayrılmış çıkış ölçümü ve yük testi ayrı proje sahibi iznine bağlıdır. Bu kayıt hiçbir entegrasyon, main push, Firebase işlemi, OTA veya fiziksel test başlatmaz.
