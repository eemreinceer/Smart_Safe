# Baş mühendis kararı

- Karar kimliği ve tarih
- Görev kimliği ve plan revizyonu
- Başlangıç branch ve SHA
- Atanmış ajan, branch ve worktree
- Karar `APPROVED` / `CHANGES_REQUESTED` / `REJECTED` / `REVOKED`
- Onaylanan dosya kapsamı ve eylemler
- Kabul testleri ve gereken kanıt
- Kapsam dışı eylemler ve açık koşullar
- Codex karar mesajı ve varsa proje sahibi dış işlem onayının bağlantısı

`main` push gerekiyorsa proje sahibinin onayı, gönderici, tam kaynak SHA ve hedef ref ayrı kaydedilir. Plan aşamasındaki taslak bu dosyayı onay kararıyla dolduramaz.
