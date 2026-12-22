# Baş mühendis kararı

- Karar kimliği ve tarih
- Görev kimliği, plan revizyonu ve tam plan SHA’sı
- Başlangıç branch ve SHA
- Atanmış ajan, branch ve worktree
- Karar `APPROVED` / `CHANGES_REQUESTED` / `REJECTED` / `REVOKED`
- Onaylanan dosya kapsamı ve eylemler
- Kabul testleri ve gereken kanıt
- Kapsam dışı eylemler ve açık koşullar
- Kararın kaynak kaydı ve gerekiyorsa proje sahibinin kritik karar, risk kabulü veya entegrasyon izni
- Teknik kabul aşamasında bağımsız review SHA’sı, ürün SHA’sı, hedef ref, son değişiklik ve çakışma kontrolü, kilit devri

`main` push gerekiyorsa proje sahibinin onayı, gönderici, tam kaynak SHA ve hedef ref ayrı kaydedilir. Plan aşamasındaki taslak bu dosyayı onay kararıyla dolduramaz.
