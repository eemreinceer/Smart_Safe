# Antigravity koordinasyon devri

- Handoff kimliği `COORD-4/HANDOFF-01`
- Gönderen Codex, SmartSafe baş mühendisi
- Alıcı Antigravity, uygulama koordinatörü
- Durum `ACK BEKLENİYOR`. Uygulama öncesi hazırlık ve planlama devri.
- Kaynak durum `codex/schematic-cleanup`, referans HEAD `faa3d4b`, yerel diff mevcut. Alırken tekrar doğrula.
- Dosya kapsamı Koordinasyon belgelerini oku ve görev plan taslaklarını teslim et. Firmware, panel, RTDB, PCB, CI ve canlı sistem için uygulama onayı verilmedi.

## İlk teslim

1. [AGENTS.md](../../AGENTS.md), [protokol](PROTOCOL.md), [mimari](ARCHITECTURE.md) ve [durum kaydını](STATUS.md) oku.
2. Baş mühendise `ACK COORD-4 — Antigravity — okudum ve kabul ediyorum` ile rol ve yetki sınırını teyit et. Teyit kaydında mesaj bağlantısı veya konuşma referansı bulunsun.
3. Mevcut değişikliklerin sahipliğini ve alt ajanların durumunu salt okunur olarak çıkar. `opencode`’a [iletim mesajını](AGENT_MESSAGES.md) gönder ve [rol teyidini](ACKNOWLEDGEMENTS.md) iste. Aktif bir çalışma varsa dosya sahibiyle yazılı devir olmadan müdahale etme.
4. İlk planları [plan şablonuyla](templates/PLAN.md) hazırla. Tüm yeni commit ve push’larda `eemreinceer` kimliğini doğrula. Koordinasyon dosyalarını `main` kapsamı dışında tut. Her uygulama ajanına ayrı branch/worktree ata ve teslimde uzak ref ile tam commit SHA’sı iste. Önce SS-P0-01 ve SS-P0-02’nin ortak dosyalarını, çalışma sırasını ve ayrı kabul ölçütlerini belirle. Önceki uygulama planı ile saha durumundan kalan belirsizlikleri plan taslağında listele.
5. Görev, revizyon ve kesin dosya listelerini Codex’e sun. Baş mühendis kararı gelene kadar kod veya canlı sistem değişikliği başlatma. Uygulama onayı gelirse kapsamın kilitlerini kaydet ve sonraki devri [handoff şablonuyla](templates/HANDOFF.md) yap.
