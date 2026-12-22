# SmartSafe çalışma devri özeti

Bu belge uygulama veya yayın onayı vermez. Koordinasyon branch’inin kaynak commit’i `faa3d4b` ve dalı `codex/schematic-cleanup` idi. Önceki firmware ve panel düzenlemeleri ayrı yerel çalışma dizininde kaldı. Üretim cihazının güncel durumu bu commit’ten çıkarılmaz.

- Öncelik bağımsız solenoid süre sınırı ve GPIO16 üzerinde sensör kullanımını kapatma. GPIO16/PSRAM, timer başarısızlığı, tekrarlı açma ve sayaç taşması için açık kabul senaryoları planlanmalı.
- Otomatik kapanma ile eski toggle komutu arasında anlam kayması yaşanabilir. Geciken kapatma isteği açmaya dönüşmemeli. Admin uzaktan açma korunmalı. Firmware, kurallar ve panel uyumluluk planı Codex’e sunulmalı.
- Firebase ortak bağlantı sahipliği, bounded audit/WDT beklemeleri, sonraki geçerli öğrenme sonucunun eski kayıt tarafından engellenmemesi, provisioning ve güvenilir audit zamanı takip işidir.
- Mevcut firmware-ci, emulator ve dashboard testleri korunur. Fiziksel süre ölçümü, emulator testi, firmware build ve canlı heartbeat ayrı kanıt türleridir.

`HANDOFF_SECURITY_AUDIT.md`, `HANDOFF_SECURITY_AUDIT_VERIFIED.md`, `HANDOFF_SECURITY_REVIEW_FOLLOWUP.md` ve `HANDOFF_IMPLEMENTATION_PLAN.md` önceki yerel çalışma belgeleridir. Koordinasyon branch’ine dahil edilmedi. Güncel uygulama planı ve karar kaydı oluştuğunda onaylı ve paylaşılabilir kısmı görev dizinine alınır.
