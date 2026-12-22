# Ajanlara iletilecek mesajlar

Her mesajdan önce koordinasyon branch’ini ve yayımlanan tam commit SHA’sını ekle. İki ajan aynı SHA üzerinden aşağıdaki zorunlu belgeleri okusun.

## Zorunlu okuma listesi

- [AGENTS.md](../../AGENTS.md)
- [Yetki, iş akışı ve dosya kilitleri](PROTOCOL.md)
- [Sistem mimarisi ve görev paketleri](ARCHITECTURE.md)
- [Repo hijyeni](REPOSITORY_HYGIENE.md)
- [Durum ve mevcut çalışma](STATUS.md) ve [başlangıç özeti](BASELINE.md)
- [Antigravity devri](ANTIGRAVITY_HANDOFF.md)
- [Okuma teyidi](ACKNOWLEDGEMENTS.md) ve [ACK şablonu](templates/ACK.md)
- [Plan](templates/PLAN.md), [karar](templates/DECISION.md) ve [handoff](templates/HANDOFF.md) şablonları

Yerel ortama ait önceki denetim belgeleri, Antigravity görev gerektiğinde erişimi ve paylaşım kapsamını doğruladıktan sonra ek girdi olarak kullanılabilir.

## Antigravity’ye gönder

> SmartSafe **COORD-4** protokolünü koordinasyon branch’inin belirttiğim commit’inden aç. `docs/coordination/AGENT_MESSAGES.md` içindeki zorunlu listenin tamamını oku. Codex baş mühendis ve tek teknik onay merciidir. Sen ikinci sırada uygulama koordinatörüsün. Alt ajan `opencode` yalnız senin dağıttığın ve Codex’in onayladığı kapsamda çalışır.
>
> Önce kendi branch/worktree’ni kaydet ve `docs/coordination/acks/antigravity.md` dosyasını ACK şablonuyla doldur. Bu dosyayı kendi branch’inde commit/push et ve teyit commit SHA’sını Codex’e ilet. Ardından aşağıdaki opencode mesajını aynı koordinasyon SHA’sıyla aktar. Onun teyit SHA’sını da alıp kapsam ve hijyen açısından ön incelemeden sonra Codex’e gönder.
>
> Mevcut yerel diff’e dokunmadan dosya sahiplerini ve çakışmaları çıkar. SS-P0-01 ve SS-P0-02 için ayrı planlar hazırla. Solenoid süre sınırı ve geciken uzaktan kapatma komutunun açmaya dönüşmemesi için testleri, dosya kapsamlarını, bağımlılıkları ve devir sırasını yaz. Planları Codex’e gönder. Yazılı plan onayı ve dosya kilitleri gelene kadar uygulama yok. Yeni commit ve push’larda yalnız `eemreinceer` kimliğini kullan. Koordinasyon kayıtlarını `main` dışında tut. Repo hijyeni, ajan hiyerarşisi ve dosya sahipliği ihlalinde durup yazılı `BLOCKED` bildir.

## opencode’a gönder

> SmartSafe **COORD-4** protokolünün belirttiğim commit’ini aç ve `docs/coordination/AGENT_MESSAGES.md` içindeki zorunlu belgelerin tamamını oku. Codex baş mühendis ve tek teknik onay merciidir. Antigravity ikinci sırada ve uygulama koordinatöründür. Sen alt uygulama ajanı `opencode` olarak yalnız sana atanmış ve Codex tarafından onaylanmış dosya kapsamında çalışırsın.
>
> Kendi branch/worktree’ni kaydet. `docs/coordination/acks/opencode.md` dosyasını ACK şablonuyla doldur, kilitle ve kendi branch’inde commit/push et. Teyit SHA’sını Antigravity’ye gönder. Teyit dosyası dışında hiçbir dosyayı değiştirme. İlk uygulama görevi ancak Codex’in yazılı plan onayı ve kapsamın tamamı için dosya kilidi geldikten sonra başlar.
>
> Kendi branch’indeki onaylı değişikliklere commit/push serbest. `main` commit’leri yalnız Codex’e ait, `main` push’u proje sahibinin açık ve commit’e bağlı onayını gerektirir. Yeni commit’lerin author ve committer kimliği ile push hesabı `eemreinceer` olmalı. Ajan kayıtlarını `main` dışında tut. Başka ajan dosyasına, kilidine veya branch’ine müdahale etme. Repo hijyeni ihlali veya kapsam uyuşmazlığında dur ve Antigravity’ye bildir.

## Teyitleri toplama

Antigravity, iki ajan teyidinin branch ve tam SHA’larını Codex’e tek handoff ile gönderir. Handoff, her ajanın okuduğu koordinasyon SHA’sını, kendi branch’ini, görülen çakışmaları ve açık soruları içermeli. Codex teyitleri okuduktan sonra sonucu kayda geçirir. Erişilmeyen veya yanıt vermeyen ajan için teyit yazılmaz.
