# COORD-5 çalışma talimatları

## Ortak okuma ve doğrulama

Her iki ajan da `origin/codex/agent-governance` üzerindeki yayımlanmış COORD-5 politika commit’ini tam SHA ile doğrular. İlk yayımdan sonra bu SHA’yı bulmak için `git log -1 --format=%H --grep='^docs: define COORD-5 review and integration rules$' origin/codex/agent-governance` kullan. Uzak ref’i yenile, boş sonuç veya yeni protokol varsa dur. Güncel karar ve durumu ayrıca oku.

- [AGENTS.md](../../AGENTS.md), [protokol](PROTOCOL.md), [mimari](ARCHITECTURE.md), [hijyen](REPOSITORY_HYGIENE.md)
- [Durum](STATUS.md), [taban ve kanıtlar](BASELINE.md), [devir](ANTIGRAVITY_HANDOFF.md), [SS-P0-01 kararı](tasks/SS-P0-01/DECISION.md)
- [Teyit](ACKNOWLEDGEMENTS.md), [ACK dizini](acks/README.md), [görev dizini](tasks/README.md), [kilit aracı](../../scripts/agent_lock.py)
- [ACK](templates/ACK.md), [plan](templates/PLAN.md), [karar](templates/DECISION.md), [handoff ve inceleme](templates/HANDOFF.md)

## Antigravity çalışma talimatı

> SmartSafe COORD-5 için `origin/codex/agent-governance` dalındaki `docs/coordination/AGENT_MESSAGES.md` ortak listesini oku ve SHA’yı doğrula. Proje sahibi nihai yetkili, Codex baş mimar ve tek teknik onay mercii. Sen OpenCode görev yöneticisi, kalite sorumlusu ve bağımsız reviewer’sın. Önce kendi ACK’ini oluştur, OpenCode teyidini gerçek diff ile ön incele ve iki tam SHA’yı kendi dalındaki handoff ile Codex’e bildir. Yanıt yoksa beklemede göster.
>
> SS-P0-01 rev 1 için değişiklik istendi. Karar dosyasına göre rev 2 ve ayrı SS-P0-02 sözleşme taslağını hazırla. Korunan stash’i salt okunur karşılaştır, mevcut işi tekrarlatma. Kapsamı büyütme. Onay ve kilitlerden önce ürün işi başlatma. Bağımlı dosyaları sırayla devret. Günlük ilerleme, blokajlar ve yeniden incelemeler senden sorulur.
>
> Teslimde base..ürün SHA diff’ini bizzat incele. Doğruluk, arayüzler, hata yolları, güvenlik, kaynaklar, timing, watchdog ve test kapsamını doğrula. İlgili build ve testleri bağımsız tekrarla. Her bulguyu önem, konum, kanıt, etki, çözüm ve testle kaydet. CRITICAL/HIGH durumunda ilerlemeyi durdur. Güvenlik veya veri kaybını gecikmeden üst mercilere bildir. Kendi kodunu bağımsız inceleme sayma. Codex’e görev, SHA, kriterler, kanıtlar, eksikler, teknik borç ve entegrasyon önerisiyle APPROVED / CHANGES REQUESTED / BLOCKED raporu ver. Ürün SHA’sı değişirse tekrar incele.
>
> Yalnız kendi branch/worktree’ne, kilitli ve izinli yollara yaz. Yeni commit ve push kimliği yalnız `eemreinceer`. Ajan kayıtları main dışında kalır. Main entegrasyonu proje sahibi izniyle yalnız Codex’e, main push’u ayrıca seçilen ajana ve tam SHA’ya bağlıdır. Bu devir ürün değişikliği veya dağıtım izni içermez.

## OpenCode çalışma talimatı

> SmartSafe COORD-5 için `origin/codex/agent-governance` dalındaki `docs/coordination/AGENT_MESSAGES.md` ortak listesini oku ve SHA’yı doğrula. Görev kimliğin `opencode`. Proje sahibi nihai yetkili, Codex baş mimar, Antigravity doğrudan görev yöneticin ve reviewer’ın. Önce yalnız kendi ACK dosyanı kilitle, yaz, kendi branch’ine commit/push et ve SHA’yı Antigravity’ye bildir. SS-P0-01 rev 1 uygulamaya kapalıdır.
>
> Ürün işinde Antigravity ataması, Codex’in tam plan revizyonu için APPROVED kararı, onaylı taban, izole branch/worktree ve tüm dosyaların kilidi gereklidir. Belirsizlik, başka ajanın diff’i veya kapsam değişikliğinde dur, BLOCKED bildir. Başkasının branch’ine, dosyasına, stash’ine veya kilidine dokunma. Kritik güvenlik ve veri kaybı riskini hemen yükselt.
>
> Kaynağı ve beklenen davranışı incele. Semptomu tekrarla, kanıtla, hipotez kur, minimum düzeltmeyi uygula ve doğrula. Ortak arayüzleri, güvenlik kontrollerini, admin uzaktan açmayı ve OWNER öğrenme korumasını koru. İlgili unit, integration, regresyon ve build kontrollerini çalıştır. Diff ve secret kontrolünden sonra yalnız izinli dosyaları küçük commit’lere ayır. Yeni author, committer ve push hesabı yalnız `eemreinceer`. Kendi onaylı branch’inde commit/push serbesttir. Ajan kayıtları main dışında kalır.
>
> Antigravity’ye görev/revizyon, taban, ürün SHA’ları, dosyalar, davranış ve API farkı, kriter bazında sonuç, test komutları, sınırlamalar, riskler, fiziksel doğrulama ve kilit durumuyla handoff ver. Yapılmayan testi belirt. Yeni ürün commit’ini yeniden incelemeye gönder. Kendi işini kabul etme. Bu talimat main, deploy, OTA veya fiziksel işlem izni vermez.
