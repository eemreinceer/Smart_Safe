# SS-P0-02 rev 1 inceleme kararı

## Rev 2 · Plan uygun · Uygulama sıralı · 23 Aralık 2026

Plan `07fbf2df4132cc195b5b4452d0ac5353199c5779` ortak incelemede uygun bulundu. Mevcut admin açma, açıkken no-op ve yeni komut eklenmemesi önceki kararla uyumludur. P0-01 kabulünden sonra tam ürün tabanı ve plan §3’teki altı dosya için ayrı yazılı uygulama kararı verilir. O zamana kadar ikinci ürün dalında uygulama açılmaz. Yeni panel + eski firmware dahil güvenliği gösterilemeyen karma kurulum ve rollback uygulanamaz. Firmware/panel testleri gerçek komut yolunu kapsamalı. RTDB yazma ve claim pencerelerini kendi katmanlarında doğrula; fiziksel kapanma sonucu çıkarma.


23 Aralık 2026 · Codex · **CHANGES_REQUESTED**

İncelenen plan: `agent/antigravity/ss-p0-02` @ `42bbc6685471000e607d99661d50cf7f334ddca3`. Ürün tabanı: `codex/schematic-cleanup` @ `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`. Proje sahibi mevcut uzaktan açmanın korunmasını ve yeni uzaktan kontrol eklenmemesini istedi.

Panelde `web/script.js` düğmenin etiketini son duruma göre seçiyor ve iki niyet için de `/safe_001/control/unlock` yoluna yalnızca zaman damgası yazıyor. Firmware’de `security_manager.cpp` işleme anındaki komut edilen çıkış durumuna göre açıyor veya kapatıyor. Bu nedenle yeni firmware eski panelin gönderdiği zaman damgasından kullanıcının niyetini belirleyemez.

## Rev 2 için kapsam ve kabul ölçütleri

- Antigravity kendi plan dalı ve worktree’sinde yalnızca planı revize eder. Seçenek B yönünde mevcut admin açma yolunu korur. Yeni uzaktan kapatma kanalı, yetenek bayrağı, olay veya panel komutu kapsam dışıdır. Dosya ve test listesi buna göre daraltılır.
- Kilitliyken geçerli admin açma isteği bir kez işlenmeli. Açıkken ikinci istek çıkışı kapatmamalı veya darbeyi uzatmamalı. Panel yalnız açıkça istenen açmayı göndermeli. Mevcut yetki, tazelik, tek tüketim ve inhibit kontrolleri regresyon kriteridir.
- Eski/yeni panel ve firmware eşleşmeleri için davranışı ve geri dönüş sınırını yaz. Eski bir sekme bekleme süresi dolduktan sonra da taze bir istek üretebilir. Salt 15 saniye bekleme, eski yazıcıların kullanım dışı kaldığını kanıtlamaz. Karma sürüm güvenliği gösterilemezse ilgili geçiş kapalı kalır. Gecikmiş kapatma niyetinin açma üretmediğini ve ters sırada rollback riskini kapsayan test kanıtı tarif edilir.
- SS-P0-01 darbe üst sınırı ve 60 saniyelik uyarının hangi durumda anlamlı olduğu açıklanır. Komut edilen çıkıştan fiziksel sürgü konumu çıkarılmaz.

Bu karar plan revizyonu içindir. Ürün uygulama ajanı ve dosya kilitleri sonraki plan kararında belirlenir. Ürün kabulü, merge, deploy, OTA ve fiziksel doğrulama ayrı aşamalardır.
