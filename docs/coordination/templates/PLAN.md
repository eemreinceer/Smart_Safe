# Görev planı

- Görev kimliği, amaç, öncelik, revizyon, önceki plan SHA’sı ve değişen maddeler
- Protokol SHA’sı, ürün taban SHA’sı ve ilgili proje sahibi kararları
- Durum `DRAFT` / `IN_REVIEW`
- Gönderen, Antigravity sorumlusu ve önerilen uygulama ajanı
- Kaynak branch ve HEAD, varsa başlangıç diff’i, atanan ajanın branch’i, worktree yolu ve uzak ref
- Sorun, önerilen değişiklik ve etkilenen katman
- Kilitlenecek repo-relative dosyalar, her dosyanın sahibi
- Bağımlılıklar ve başka görevlerle çakışan dosyalar
- Korunan dosyalar ve arayüzler, güvenlik sınırları, izinli ve yasak eylemler
- Beklenen davranış, ölçülebilir kabul kriterleri, bağımsız reviewer ve teslimat formatı
- Kabul senaryoları, test komutları ve gerekli cihaz ölçümleri
- Geri dönüş yolu ve açık kararlar

## Baş mühendis karar kaydı

Kararı ayrı `DECISION.md` dosyasına koy. Görev kimliği, plan revizyonu, atanmış ajan, izin verilen dosya listesi ve eylemler, verilme tarihi, karar metni ve kararın kaynak mesaj bağlantısı yer alsın. Karar seçenekleri `APPROVED`, `CHANGES_REQUESTED`, `REJECTED`, `REVOKED`. Baş mühendis kararı gelene kadar uygulama başlatılmaz. Onaylı görevde kendi branch’ine commit ve push için ayrı karar gerekmez. `main` entegrasyonu proje sahibi kararından sonra yalnız Codex tarafından yapılır. `main` push’u için proje sahibinin ayrı onayı, yetkilendirilen gönderici ve hedeflenen tam SHA kayda girer.
