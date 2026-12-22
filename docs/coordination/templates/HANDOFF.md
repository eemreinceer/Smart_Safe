# Handoff

- Görev kimliği, tek cümleyle amaç, plan revizyonu ve teslim sıra numarası
- Gönderen, alıcı ve Antigravity koordinatörü
- Tarih, durum ve baş mühendis karar kaydı
- Başlangıç commit’i, ajan branch’i, worktree, uzak ref ve teslim edilen tam commit SHA’sı veya diff
- Dosya listesi, sahipleri ve kilit durumu
- Yapılan işler ve plan dışı gözlemler
- Test komutları, sonuçlar ve doğrulama kanıtları
- Test edilmemiş davranışlar, riskler ve kalan kararlar
- Sıradaki gerekli işlem, sahibi ve bağımlılığı
- Entegrasyon veya geri dönüş adımları
- Alıcı teyidi `ACK <görev> rev=<revizyon> handoff=<sıra>`

Aynı SHA ve ortamı rapor başında bir kez belirt. Tekrarlanan ayrıntılar için plan, karar veya test kaydına referans ver. İlgili hata satırı ve sonucu koru.

Teyit, yalnızca alındığını ve okunduğunu gösterir. Baş mühendis kabul kararı ayrı kaydedilir.

## Rapor türü

- **OpenCode → Antigravity** — Commit listesi, davranış ve arayüz farkı, kriter bazında test ve sınırlama, fiziksel doğrulama.
- **Antigravity → Codex** — İncelenen taban ve ürün SHA’sı, bağımsız tekrarlar, her kriterin karşılığı, bulgular, mimari risk ve teknik borç, entegrasyon önerisi. Karar `APPROVED`, `CHANGES REQUESTED` veya `BLOCKED`.
- **Codex → proje sahibi** — Tamamlanan ve incelenen işler, mimari etki, test/CI, güvenlik riskleri, entegrasyona hazır işler, onaylar ve sonraki adım.

Her test satırına komut, SHA, kanıt veya eksik gerekçesi ile `PASS`, `FAIL`, `NOT RUN`, `BLOCKED` ya da `HARDWARE UNVERIFIED` yaz. Bulgular için önem, dosya-satır, kanıt, etki, düzeltme ve regresyon testi belirt.
