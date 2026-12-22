# SmartSafe ajan çalışma protokolü

**Revizyon** COORD-4 · **Tarih** 22 Aralık 2026

## Yetki ve hiyerarşi

| Sıra | Rol | Karar ve sorumluluk |
|---|---|---|
| Proje sahibi | Kullanıcı | Projenin hedefini ve dış sistemlerde yapılabilecek işlemleri belirler. |
| 1 | Codex, baş mühendis | Ajanlar arasındaki son teknik karar merciidir. Mimarinin, görev kapsamlarının, plan revizyonlarının, dosya sahipliğinin, test kabulünün ve entegrasyonun onayını verir. Onayı geri çekebilir. |
| 2 | Antigravity, uygulama koordinatörü | Baş mühendisin görevlerini uygular veya onay kapsamındaki alt ajanlara dağıtır. Planları birleştirir, kilitleri denetler, teslimi ve test kanıtını inceler, uyuşmazlıkları baş mühendise taşır. |
| 3 | `opencode`, alt uygulama ajanı | Antigravity’nin verdiği ve baş mühendisçe onaylanmış dosya kapsamı üzerinde çalışır. Ara kararları Antigravity’ye iletir. Kapsamı genişletemez, başkasının kilidini devralamaz veya kendi teslimini kabul edemez. |

Baş mühendis başka bir ajanla doğrudan teknik görüşebilir. Görev ve dosya sahipliği değişikliklerini Antigravity ve kayıt üzerinden görünür tutar. Antigravity, baş mühendis adına onay veremez. Proje sahibinin talimatı üst yetkidir. Çelişki varsa uygulama durur ve baş mühendise yazılı olarak iletilir.

## İş akışı ve kayıtlar

1. **Okuma teyidi.** Her ajan `AGENTS.md`, bu dosya, mimari plan ve kendi görev handoff’unu okur. Her ajan kendi [teyit dosyasını](ACKNOWLEDGEMENTS.md) yazar. Antigravity, teyit SHA’sını ve protokol revizyonunu [durum kaydı](STATUS.md) üzerinden baş mühendise iletir. Teyit, rol ve kuralları kabul ettiğini gösterir. İş onayı ayrı kayıttır.
2. **Plan taslağı.** Antigravity her iş için [plan şablonunu](templates/PLAN.md) doldurur. Görev kimliği, plan revizyonu, kaynak commit/diff, uygulanacak dosya listesi, bağımlılıklar, kabul testleri ve geri dönüş planı bulunur. `DRAFT` veya `IN_REVIEW` iken yalnızca plan hazırlığı ve salt okunur inceleme yapılır. Koordinasyon belgelerindeki taslak/teyit kayıtları, uygulama yetkisi oluşturmaz.
3. **Baş mühendis onayı.** Baş mühendis `APPROVED`, `CHANGES_REQUESTED` veya `REJECTED` kararı yazar. Onay, görev kimliğine, plan revizyonuna, atanmış ajana, dosya listesine ve izin verilen eylemlere bağlanır. Sözlü niyet, sessizlik, geçmiş bir plan veya bir build’in geçmesi onay yerine geçmez. Kararın kaynağı baş mühendisin mesajı ve kayıt bağlantısıdır.
4. **Uygulama.** Antigravity, görev durumunu `IN_PROGRESS` yapmadan önce onayı ve kilitleri kontrol eder. Ajan yalnızca ayrılmış dosyaları düzenler. Kapsam değişikliği, başka ajanın farklı diff’i veya kilit çakışması görüldüğünde `BLOCKED` kaydedilir ve çalışma durur. Revizyon veya sahip değiştiğinde yeni onay gerekir.
5. **Teslim.** Ajan [handoff şablonunu](templates/HANDOFF.md) kullanır ve işi `READY_FOR_REVIEW` olarak devreder. Kaydedilmiş diff/commit, test çıktısı ve eksik kanıtlar belirtilir. Teslim, ajanın kendi uzak branch’i ve tam commit SHA’sına bağlanır. Dosya kilidi baş mühendisin devir veya bırakma kararıyla kapatılır. Antigravity ön incelemeyi yapar. Baş mühendis `ACCEPTED` veya `CHANGES_REQUESTED` kararını verir.
6. **Entegrasyon.** Birden fazla dosya sahibi olan bir değişiklikte API veya şema sözleşmesi önce onaylanır. Worktree ve hedef commit doğrulanır. Entegrasyon için dosya kilitleri baş mühendis tarafından yeniden belirlenir. Branch yetkileri aşağıdaki bölüme göre uygulanır. Canlı değişiklik yetkisi görev planında ayrıca bulunmalıdır.

Her görev için kayıtlar `docs/coordination/tasks/<görev-kimliği>/` altında tutulur. Dosya adları `PLAN.md`, `DECISION.md`, `HANDOFF-01.md`, `HANDOFF-02.md` şeklindedir. Aynı dosyadaki plan güncellenirse önceki revizyon ve değişiklik özeti belirtilir. Plan, karar ve handoff farklı belge türleridir.

## Branch, commit ve push yetkileri

| İşlem | Yetkili | Kural |
|---|---|---|
| Kendi branch’inde çalışma | Atanmış ajan | Her uygulama ajanına ayrı Git branch ve worktree verilir. Önerilen ad `agent/<ajan-kimliği>/<görev-kimliği>`. Mevcut branch adı korunabilir. Görev kaydında sahip, kaynak commit, worktree ve uzak ref belirtilir. |
| Kendi branch’inde commit ve push | Branch sahibi | Onaylı görev kapsamındaki yerel commit ve kendi uzak branch’ine push serbesttir. Her commit veya push için ayrı onay aranmaz. Ajan, teslimde tam SHA ve test durumunu kaydeder. |
| Başka ajanın branch’ine yazma | Branch sahibi | İnceleme için fetch ve diff yapılabilir. Düzenleme, commit ve push sahibine aittir. Sahip değişirse baş mühendis kararı ve handoff gerekir. |
| `main` üzerinde commit ve entegrasyon | Yalnız Codex | İncelenmiş görev branch’ini onaylı SHA üzerinden entegre eder. Entegrasyon ayrı bir Codex checkout/worktree’sinde yapılır. |
| `main` push | Proje sahibinin seçtiği herhangi bir ajan | Proje sahibinin açık onayı gerekir. Gönderici, kaynak SHA ve hedef `origin/main` karar kaydında belirtilir. Push öncesi SHA ve uzak uç doğrulanır. Beklenmeyen uzak değişiklik veya SHA uyuşmazlığında işlem durur. Gönderici `main` üzerinde yeni commit oluşturamaz. |

Görev onayı ve dosya kilidi branch izolasyonuyla birlikte uygulanır. Ayrı branch’ler dosya kapsamı çakışmasına izin vermez. Kendi branch’ine push izni canlı Firebase, OTA veya fiziksel çalışma yetkisi vermez. Bu politika repo içi bir çalışma sözleşmesidir. GitHub branch protection ayrı olarak yönetilir.

## Dosya kilitleri

Kilitler Git’in ortak dizinindeki yerel kayıt dosyasında tutulur. Aynı yerel depoya bağlı Git worktree’leri tek kayıt kullanır. Ayrı klonlar veya başka makineler bu kaydı otomatik paylaşmaz. Böyle bir durumda Antigravity tüm uygulama ajanlarını aynı ortak Git dizinine bağlar. Ayrı çalışma ortamı gerekiyorsa dosya kapsamını baş mühendis merkezi görev kaydında münhasır olarak ayırır ve dağıtım yapmadan önce iki taraftan teyit alır.

Örnek kullanım

```bash
python3 scripts/agent_lock.py list
python3 scripts/agent_lock.py acquire --agent antigravity/fw-01 --task SS-P0-01 --revision 2 FIRMWARE/Platform.IO/src/lock_real.cpp FIRMWARE/Platform.IO/include/lock.h
python3 scripts/agent_lock.py check --agent antigravity/fw-01 --task SS-P0-01 --revision 2 FIRMWARE/Platform.IO/src/lock_real.cpp
python3 scripts/agent_lock.py release --agent antigravity/fw-01 --task SS-P0-01 --revision 2 FIRMWARE/Platform.IO/src/lock_real.cpp FIRMWARE/Platform.IO/include/lock.h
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
