# SmartSafe repo hijyeni

Bu kontrol her onaylı değişikliğin commit ve push öncesi yapılır. Ajan kendi branch/worktree dışındaki dosyaları değiştirmez. Şüpheli veya çakışan bir durum işi durdurur ve Antigravity üzerinden Codex’e yazılı olarak gider.

## Commit kapsamı

1. `git status --short --branch`, `git branch --show-current` ve `git diff --name-only` ile branch ve dosya kapsamını doğrula. Başkasının untracked veya unstaged dosyasını kendi işine katma.
2. Yalnızca onaylı ve kilitli dosyaları tek tek stage et. Çalışma dizininin tamamını topluca stage etme. `git diff --cached --name-status` ve `git diff --cached --check` ile kapsamı ve whitespace’i doğrula.
3. Commit’leri tek işe odakla. İlgisiz format, bağımlılık, çıktı ve toplu yeniden adlandırmaları aynı commit’e koyma. Geçersiz eski handoff’ları silmeden önce durumlarını açıkça işaretle ve sahiplerinden devir al.
4. Push öncesi kendi branch’inin uzak ref’ini ve etkin GitHub hesabının `eemreinceer` olduğunu doğrula. Yeni commit’lerin author ve committer kimliğini [protokole](PROTOCOL.md) göre kontrol et. Açık proje sahibi izni olmadan force push, branch silme, geçmişi yeniden yazma, hard reset veya yıkıcı clean yapma. Başkasının değişikliklerini stash etme veya geri alma. Silmeden önce bağımlılık ve referansları doğrula. `main` entegrasyon ve push yetkileri [protokolde](PROTOCOL.md) tanımlı.
5. Commit’te ve teslimde gerçek test durumunu belirt. Başarısız veya çalıştırılamayan testi gizleme. Logların tamamı yerine güvenli özetleri ve varsa yetkili CI kanıt bağlantısını paylaş.

## Depoya girmeyecek veriler

- `secrets.h`, `.env`, üretim `firebase-config.js`, servis hesabı dosyaları, özel anahtarlar, Wi-Fi/OTA parolaları, token veya OTP.
- Gerçek kart UID’leri, olay görüntüleri, kişisel cihaz veya kullanıcı logları.
- `.pio`, `node_modules`, cache, debug log, build ve geçici test çıktıları. Provisioning içeren binary ve üretim imajı Git’e veya CI artifact’ına konmaz.
- Denetim veya handoff içinde erişim bilgisi, yeniden kullanılabilir oturum verisi ve canlı sisteme ait gereksiz ayrıntı. Kişisel ve gizli bilgiler paylaşılmadan önce çıkarılır.

Şüpheli credential görünürse içeriği mesaja kopyalama. Güvenli bir yolla Codex’e dosya adı ve risk bildir. Rotasyon gerekiyorsa proje sahibiyle koordine edilir.

## Main kontrolü

Baş mühendis aday `main` commit’inin dosya ağacını ve `origin/main` ile diff’ini incelemeden entegrasyonu kabul etmez. `AGENTS.md`, `docs/coordination/`, ajanlara ait `HANDOFF*.md` ve benzeri kayıtlar, `.agents/`, `.codex/` ve `scripts/agent_lock.py` koordinasyon kapsamındadır. Bu listeye girmeyen ama yalnız ajan organizasyonunu tarif eden Markdown da `main` kapsamına girmez. Ürünün çalışma mimarisi veya donanım dokümanı bu istisnadan etkilenmez.

## Teslim kontrolü

Handoff’ta onay referansı, branch ve tam commit SHA’sı, dosya listesi, kilit/devir durumu, test özeti, açık riskler ve geri dönüş adımı bulunur. Baş mühendis onayı alınana kadar teslim durumunu tamamlanmış kabul etme.
