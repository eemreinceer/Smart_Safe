# SmartSafe ajan çalışma protokolü

**COORD-5 · 22 Aralık 2026** — Proje sahibinin çoklu ajan kararı ve önceki Git kuralları birlikte uygulanır. COORD-4 ve daha eski kayıtlar geçmiş kanıtıdır. İletişim Türkçe yürür.

## Yetki ve hiyerarşi

| Seviye | Rol | Yetki ve sınır |
|---|---|---|
| 0 | Proje sahibi | Hedefler, öncelikler, rol değişiklikleri, büyük mimari kararlar, güvenlik politikası, donanım, önemli bağımlılıklar, geri alınması zor işlemler, açık yüksek risk kabulü, korunan dala entegrasyon/merge ve ayrıca main push izni. |
| 1 | Codex | Baş mimar, genel koordinatör ve entegrasyon sorumlusu. Arayüzleri, görev sırasını ve dosya sahipliğini belirler. Ajanlar arasında plan onayı, iptali ve son teknik kabul yalnız ona aittir. Entegrasyonu hazırlar, sahibinin izniyle uygular. |
| 2 | Antigravity | OpenCode görev yöneticisi, kalite sorumlusu ve bağımsız reviewer. Sözleşmeyi hazırlar, alt adımlara böler, ilerlemeyi ve kilitleri izler, teslimi reddedebilir. Kapsam genişletemez. İstisnai olarak kod yazarsa önceden atanmış başka bir reviewer gerçek diff’i inceler. |
| 3 | OpenCode (`opencode`) | Atanan geliştirme, debugging, test, onaylı refactoring ve bulgu düzeltmeleri. Tasarım, güvenlik politikası, kapsam ve korunan dal değişikliğine kendi başına karar veremez. |

Görev akışı **proje sahibi → Codex → Antigravity → opencode**. Teslim ters yönde ilerler. Güvenlik, veri kaybı veya kritik mimari riskte iş durur. Beklemeden ulaşılabilen üst mercilere bildir, Antigravity’yi kayda dahil et. Bu istisna uygulama izni vermez. Mimari uyuşmazlığı Codex çözer, karşı görüş ve açık bulgular korunur. Kritik kararlar proje sahibine gider.

## Görev ve iletişim

1. **BACKLOG** — Codex [durum kaydında](STATUS.md) sıra ve bağımlılıkları yönetir. Antigravity ve OpenCode önce [okuma teyidini](ACKNOWLEDGEMENTS.md) verir. Codex kendi kararını STATUS kaydında belirtir. Antigravity [planı](templates/PLAN.md) kendi dalında `DRAFT` veya `IN_REVIEW` olarak sunar. Bu aşamada yalnız okuma, açıkça izinli koordinasyon kayıtları ve soru iletimi serbesttir.
2. **READY** — Codex [kararını](templates/DECISION.md) görev, plan SHA/revizyonu, ürün tabanı, uygulayıcı, worktree, dosyalar ve eylemlere bağlar. Yalnız `APPROVED` ve gerekiyorsa proje sahibi kararı geçiş sağlar. Eksik sözleşme, sessizlik veya önceki onay yetmez.
3. **IN PROGRESS** — Antigravity işi atar, uygulayıcı tüm yolları kilitler ve sahipliği doğrular. Ortak API önce kararlaştırılır. Bağımlı işler sırayla yürür. Sahip, kapsam, taban veya plan değişirse yeni karar beklenir. Çakışma, onay eksikliği veya güvensiz durumda `BLOCKED` kaydıyla diff ve kilitler korunur.
4. **REVIEW** — Uygulayıcı [teslimi](templates/HANDOFF.md) kanıtlarla kaydeder. Antigravity gerçek base..teslim diff’ini inceler, uygulanabilir testleri bağımsız tekrarlar, `APPROVED`, `CHANGES REQUESTED` veya `BLOCKED` raporu verir. Bu rapor plan onayı değildir. Onaylı kapsam içindeki düzeltmeler Antigravity üzerinden geri gönderilir ve yeniden incelenir. Yeni ürün SHA’sı önceki review’u geçersiz kılar.
5. **DONE** — Codex doğrulanmış revizyon için `ACCEPTED` kaydı verir. Teknik kabul otomatik merge, push, OTA veya deploy başlatmaz. Kilitler Codex’in yazılı devir/bırakma kararıyla sahipleri tarafından kapatılır.

### Kayıtların yeri

Her oturum başında, devirde ve işlemden hemen önce `git ls-remote --heads origin <ilgili-ref>…` ile ilgili ref’leri kontrol et. Gereken ref’i fetch et, `git show <tam-SHA>:<yol>` ve `git diff <taban> <teslim>` ile içeriği doğrula. Yerel kopyayı güncellemek için başka ajanın checkout’unu değiştirme. Beklenmeyen farkta dur. Branch’e push bildirimin okunduğunu kanıtlamaz. Otomatik uyandırma varsayılmaz.

- Codex, `codex/agent-governance` üzerinde STATUS ve `docs/coordination/tasks/<ID>/DECISION.md` yazar. Protokol için yayımlanan revizyon SHA’sı sabitlenir. Yeni durum/karar commit’lerini ayrıca kontrol et.
- Antigravity kendi plan dalında aynı görev dizininde `PLAN.md` ve `REVIEW-<no>.md` yazar. Plan revizyonları önceki SHA ve değişiklik özetini içerir. OpenCode kendi dalında `HANDOFF-<no>.md` yazar. Her gönderen yalnız kendi kaydını kilitleyip yazar. Ürün ve koordinasyon commit’leri ayrı tutulur. Raporda ürün SHA’sını, teslim iletisinde ayrıca rapor SHA’sını belirt.
- Alıcı kendi dalından görev, revizyon, sıra ve okunan SHA ile ACK döner. Antigravity teyitleri izler. Gönderim, okunma, teknik kabul ve yayın bağımsız olaylardır. Kanıt yoksa beklemede kalır.

## Bağlam ve kanıt

Öncelik sırası güvenlik ve teknik doğruluk, yazılım kalitesi ve mimari bütünlük, repo hijyeni, ardından token verimliliğidir. Nihai karar Emre’ye aittir.

| Aranan bilgi | Kaynak |
|---|---|
| Sistem mimarisi ve arayüzler | [ARCHITECTURE.md](ARCHITECTURE.md). Göreve özel mimari karar ve yetki için ilgili DECISION.md. |
| Aktif görev, sahip, durum ve engel | [STATUS.md](STATUS.md). Tamamlanan satırı aktif listeden çıkar. Geçmiş kararın SHA’sını koru. |
| Amaç, kapsam ve kabul kriterleri | Görev sahibinin dalındaki PLAN.md ve aynı revizyonun Codex kararı. |
| Yapılan iş ve bağımsız doğrulama | Uygulayıcının HANDOFF kaydı ve reviewer’ın aynı ürün SHA’sına bağlı REVIEW kaydı. |

- Oturumu aktif görev satırı ve ilgili SHA ile aç. Son teyitten beri değişen kural veya kanıtı incele. Tüm sohbeti, kapanmış görevleri veya tüm repo ağacını aktarma. Kayıtlar çelişirse yetkili kaynağı ve kapsamı doğrula.
- Önce ilgili yol ve fonksiyonları belirle. İncelemeyi taban–teslim diff’i ve etkilenen çağrı yerlerinden yürüt. Uzun dosyalarda yalnız gerekli bölümü oku. Build, cache, binary, dependency ve generated içeriklerine ancak bir kriter veya hatanın tanısı gerektirirse gir.
- Basit işte amaç, kapsam ve başarı kriterini kısa yaz. İlişkili küçük işlemleri grupla. Aynı başarısız işlemi yeniden çalıştırmadan önce nedeni veya değişen koşulu belirle. En dar ilgili testle başla, risk ve mevcut zorunlu kontroller kadar genişlet. Başarı kriterleri ve gerekli teslim tamamlanınca dur.
- Rutin uygulamayı Antigravity üzerinden OpenCode’a yönlendir. Ek ajanı yalnız ayrı uzmanlık veya bağımsız inceleme gerektiren işte kullan. Antigravity gerçek diff’i ve uygulanabilir testleri bağımsız inceler. Codex aynı SHA için doğrulanmış rutin çalışmayı tekrarlamadan mimari, bağımlılık, kanıt ve yetki kontrolünü yapar. Kritik güvenlik, timing, veri kaybı, çelişkili veya eksik kanıtta ilgili yolu bağımsız doğrular. Yeni ürün SHA’sı yeniden inceleme gerektirir.
- Önceki test kanıtını kullanmadan ürün SHA’sını, komutu ve test kapsamını eşleştir. Sonuca etkili test ortamını (hedef, toolchain/runtime, gerekiyorsa cihaz), çözülmüş bağımlılık sürümlerini ve etkin yapılandırmayı (build profili, bayraklar, emulator/fixture) önceki kayda karşı doğrula. Eşleşme kanıtını referansla. Fark veya bilinmeyen varsa etkilenen testi yeniden çalıştır; çalıştırılamazsa sonucu açık bırak.
- Türkçe ve kısa raporla. Çıktıda komut, sonuç, ilgili hata satırı ve kanıt referansı yeterlidir. Gözlemi varsayımdan ayır. Aynı bilgiyi ikinci bir belgeye kopyalamak yerine SHA, yol veya diff’e bağla. Belirsizlik ve kritik riskleri açık bırakma.

## Kalite ve entegrasyon

Sırayla kapsam ve diff, hedef build ve yeni uyarılar, unit/integration/regression testleri, statik analiz/bağımlılık/secret kontrolü, bağımsız review, Codex mimari kontrolü ve gereken proje sahibi onayı uygulanır. Her kontrol için `PASS`, `FAIL`, `NOT RUN`, `BLOCKED` veya `HARDWARE UNVERIFIED` ile komut, SHA ve kanıt/gerekçe yazılır. Build fiziksel doğrulama sağlamaz.

Reviewer doğruluk, hata yolları, modül sınırları, geriye uyumluluk, okunabilirlik, auth, GPIO, timing, blocking, bellek, concurrency, watchdog ve güvenli toparlanmayı değerlendirir. Her bulguya `CRITICAL/HIGH/MEDIUM/LOW`, dosya-satır, kanıt, etki, çözüm ve regresyon testi ekler. Açık CRITICAL veya HIGH entegrasyonu durdurur. İstisna yalnız proje sahibinin somut riske ilişkin açık kararıyla mümkündür. Diğer onaylar yine gerekir.

Codex incelenen SHA’yı, sonradan gelen commit’leri, kanıtları, ortak arayüzleri, hedef ref’i, çakışmaları ve izinleri doğrular. Ürün tabanı main’den ilerideyse bağımlılıkları ve yalnız ürün içeren aday diff’i ayrıca inceletir. Temiz aday farklıysa yeniden test ve review gerekir. Yerel main ile origin/main eşit tutulur. Hazırlık izole Codex dalında yapılır. İzinli entegrasyon ve push arasında fark varsa açıkça raporlanır.

## Branch, commit ve push yetkileri

| İşlem | Yetkili | Kural |
|---|---|---|
| Kendi branch’inde çalışma | Atanmış ajan | Her uygulama ajanına ayrı Git branch ve worktree verilir. Önerilen ad `agent/<ajan-kimliği>/<görev-kimliği>`. Mevcut branch adı korunabilir. Görev kaydında sahip, kaynak commit, worktree ve uzak ref belirtilir. |
| Kendi branch’inde commit ve push | Branch sahibi | Onaylı görev kapsamındaki yerel commit ve kendi uzak branch’ine push serbesttir. Her commit veya push için ayrı onay aranmaz. Ajan, teslimde tam SHA ve test durumunu kaydeder. |
| Başka ajanın branch’ine yazma | Branch sahibi | İnceleme için fetch ve diff yapılabilir. Düzenleme, commit ve push sahibine aittir. Sahip değişirse baş mühendis kararı ve handoff gerekir. |
| `main` üzerinde commit ve entegrasyon | Yalnız Codex | Proje sahibinin ayrı entegrasyon/merge izninden sonra incelenmiş ürün değişikliğini onaylı SHA üzerinden entegre eder. Entegrasyon ayrı bir Codex checkout/worktree’sinde yapılır. |
| `main` push | Proje sahibinin seçtiği herhangi bir ajan | Proje sahibinin açık onayı gerekir. Gönderici, kaynak SHA ve hedef `origin/main` karar kaydında belirtilir. Push öncesi SHA ve uzak uç doğrulanır. Beklenmeyen uzak değişiklik veya SHA uyuşmazlığında işlem durur. Push yetkisi yeni commit oluşturma yetkisi vermez. Sonrasında yerel ve uzak SHA tekrar karşılaştırılır. |

Görev onayı ve dosya kilidi branch izolasyonuyla birlikte uygulanır. Ayrı branch’ler dosya kapsamı çakışmasına izin vermez. Kendi branch’ine push izni canlı Firebase, OTA veya fiziksel çalışma yetkisi vermez. Bu politika repo içi bir çalışma sözleşmesidir. GitHub branch protection ayrı olarak yönetilir.

## Dosya kilitleri

Kilitler Git’in ortak dizinindeki yerel kayıt dosyasında tutulur. Aynı yerel depoya bağlı Git worktree’leri tek kayıt kullanır. Ayrı klonlar veya başka makineler bu kaydı otomatik paylaşmaz. Böyle bir durumda Antigravity tüm uygulama ajanlarını aynı ortak Git dizinine bağlar. Ayrı çalışma ortamı gerekiyorsa dosya kapsamını baş mühendis merkezi görev kaydında münhasır olarak ayırır ve dağıtım yapmadan önce iki taraftan teyit alır.

Ürün tabanında araç yoksa aynı ortak Git dizinine bağlı ürün worktree kökünden, doğrulanmış koordinasyon checkout’undaki scripti mutlak yoluyla çalıştır. Aracı ürün branch’ine kopyalama. Aşağıdaki örnek yalnızca kullanım biçimini gösterir.

```bash
python3 scripts/agent_lock.py list
python3 scripts/agent_lock.py acquire --agent opencode --task ORNEK --revision 1 FIRMWARE/Platform.IO/src/lock_real.cpp FIRMWARE/Platform.IO/include/lock.h
python3 scripts/agent_lock.py check --agent opencode --task ORNEK --revision 1 FIRMWARE/Platform.IO/src/lock_real.cpp
python3 scripts/agent_lock.py release --agent opencode --task ORNEK --revision 1 FIRMWARE/Platform.IO/src/lock_real.cpp FIRMWARE/Platform.IO/include/lock.h
```

- Yol repo köküne göre tekil dosya yoludur. Tüm kapsam bir komutta ayrılır. Bir dosyada çakışma varsa hiçbir kilit alınmaz. Yeni ve silinecek dosyalar da kapsama dahildir.
- Ajan kimliği, görev ve revizyon birlikte sahipliği tanımlar. İlk değişiklikten ve teslimden önce `check` kullan. Son diff’in onaylı kapsamla eşleştiğini doğrula.
- Bir işi durdurduğunda kilit kaydını ve mevcut diff’i teslim et. Kilit süre dolunca kendiliğinden açılmaz. Ajan erişilemiyorsa Antigravity, çalışma süreçlerinin durduğunu ve diff’in korunduğunu doğrular. Baş mühendis devir kararı verdikten sonra kayıt mevcut kimlikle serbest bırakılır ve yeni sahibine alınır. Karar handoff’a yazılır.
- Araç aynı kayıt üzerinde eşzamanlı kilit almayı engeller. Editörün doğrudan dosya yazmasını veya bir ajanın yanlış kimlik beyan etmesini engellemez. Onay kaydı ve kapsam denetimi bu yüzden zorunludur. Ajanlar işletim sistemi izinlerini veya Git geçmişini kilit aracı olarak değiştirmez.

## Git kimliği ve main hijyeni

- Yeni commit’lerde author ve committer adı tam olarak `eemreinceer`, e-posta `239610457+eemreinceer@users.noreply.github.com` olmalı. GitHub’a push etmeden önce etkin hesabın `eemreinceer` olduğunu doğrula. Ajan adı ve `Co-authored-by` gibi farklı kişilere atıf yapan trailer’lar commit mesajlarına eklenmez. Ajan izlenebilirliği branch, plan, ACK ve handoff kayıtlarında tutulur.
- Repo kimliği linked worktree’lerde paylaşılır. Başka klonda işe başlamadan önce aynı **repo-local** ayarları kontrol et. `git var GIT_AUTHOR_IDENT`, `git var GIT_COMMITTER_IDENT` ve `gh api user --jq .login` ile doğrula. Bu kural yeni commit ve push’lar için geçerlidir. Geçmiş commit’ler yeniden yazılmaz.
- `main` ve `origin/main` yalnız SmartSafe ürün dosyaları ve ürüne ait dokümanları taşır. `AGENTS.md`, `docs/coordination/`, ajanlara özel mimari veya operasyon belgeleri, handoff, ACK, plan ve onay kayıtları, ajan çalışma profilleri ve kilit aracı koordinasyon branch’lerinde kalır.
- Entegrasyon öncesi hedef commit ağacını, değişen dosyaları ve yeni commit’lerin kimliğini kontrol et. Yalnızca ürün kapsamındaki commit veya dosyaları aktar. Bir ajan branch’inin geçmişini toptan birleştirmek koordinasyon belgelerini de taşıyacaksa değişiklikleri ayır. `main` push yetkisi ve ayrı canlı dağıtım kuralı geçerliliğini korur.

## Repo hijyeni ve ihlal halinde durma

[Repo hijyeni kontrolünü](REPOSITORY_HYGIENE.md) teslimden önce tamamla. Yetkisiz dosya, yanlış branch veya beklenmeyen başka ajan diff’i görürsen dur. Diff’i sakla, `BLOCKED` bildir ve rapora yalnızca güvenli dosya adlarını ekle. Başka ajanın değişikliğini revert etme. Proje sahibinin ayrı talimatı olmadan geçmişi yeniden yazma veya force push yapma.

## Handoff teslimi

Handoff gönderilince alıcı görev kimliği, plan revizyonu ve teslim numarasıyla `ACK` verir. Antigravity alındı teyidini takip eder. `ACK`, teslimin okunduğunu gösterir. Test kabulü, entegrasyon veya deploy yetkisi için ayrı karar gerekir. Bir madde belirsizse işlem başlatmadan yazılı soru veya `BLOCKED` kaydı bırak.
