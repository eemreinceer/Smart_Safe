# SmartSafe ajan kuralları

Bu kurallar SmartSafe deposunda çalışan tüm ajanlar için geçerlidir. Görev almadan önce [çalışma protokolünü](docs/coordination/PROTOCOL.md), [sistem mimarisini](docs/coordination/ARCHITECTURE.md) ve [durum kaydını](docs/coordination/STATUS.md) oku. Ardından [okuma ve teyit kaydını](docs/coordination/ACKNOWLEDGEMENTS.md) kendi branch’inde doldur ve mesaj bağlantısını rolüne uygun alıcıya ilet.

1. Kullanıcı proje sahibidir. **Codex baş mühendis ve ajanlar arasındaki tek onay merciidir.** Antigravity ikinci sırada ve uygulama koordinatörüdür. Alt uygulama ajanı `opencode`’dur. Görevi, dosya kapsamı ve teslimi Antigravity üzerinden yürür.
2. Onay kaydı gelene kadar inceleme, plan taslağı ve soru iletimi yapabilirsin. Kod, yapılandırma, şema, test veya canlı sistem değişikliği için baş mühendisin görev, plan revizyonu ve dosya kapsamına bağlı yazılı onayı gerekir. Kapsam değişirse dur ve yeniden onay al.
3. Onaydan sonra ilk düzenlemeden önce bütün dosya kapsamını [kilit aracıyla](scripts/agent_lock.py) ayır. Başkasının kilidine dokunma. Bir dosyaya kapsam dışı müdahale gerekirse Antigravity üzerinden sahibine ve baş mühendise bildirim gönder.
4. [Handoff şablonunu](docs/coordination/templates/HANDOFF.md) kullan. Durum, diff özeti, test ve eksikleri kanıtıyla kaydet. Kabul ve entegrasyon kararını baş mühendis verir.
5. Her uygulama ajanı yalnızca kendisine ait branch ve worktree’de çalışır. Onaylanmış görev kapsamındaki commit ve push işlemleri kendi branch’inde serbesttir. Başka bir ajanın branch’ine yazma.
6. SmartSafe’te yeni Git commit’lerinin author ve committer adı `eemreinceer` olur. Push, `eemreinceer` GitHub oturumuyla yapılır. Ajan adı yalnızca görev ve handoff kayıtlarında yer alır.
7. `main` branch’inde commit ve entegrasyon yetkisi yalnızca Codex’e aittir. Ajan koordinasyonu ve ajan mimarisi kayıtları `main` veya `origin/main` içine alınmaz. `main` push’u yalnızca proje sahibinin açık onayıyla, onun yetkilendirdiği herhangi bir ajan tarafından, onaylı commit için yapılabilir. Firebase deploy, OTA, fiziksel enerjilendirme ve geri dönüşü zor işlemler kendi yetki süreçlerine tabidir. Anahtar, parola, gerçek UID, token ve olay fotoğrafı koordinasyon dosyalarına girmez.

[Repo hijyeni kuralları](docs/coordination/REPOSITORY_HYGIENE.md) her teslimde kontrol edilir. Geçerli bir karar kaydı bulunmuyorsa durumu Antigravity’ye bildir. Eski handoff veya plan taslağı tek başına uygulama yetkisi vermez.
