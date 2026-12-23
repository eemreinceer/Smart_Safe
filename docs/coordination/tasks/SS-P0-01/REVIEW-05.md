# SS-P0-01 Rev 3 · REVIEW-05 · CHANGES_REQUESTED

`ACK SS-P0-01 rev=3 handoff=5`. Uzak teslim `bb073b7e6cf8ae36f9eb45fd7011608b659678c3` yalnız HANDOFF-05 içeriyor. Doğrudan ebeveyni ürün SHA `b0df6adc55ecc8eb86ae95c2dfc02caad44104bb`. Son düzeltme beş onaylı ürün yolunda. Toplam 11 ürün ve dört teslim kilidi doğrulandı.

**Kapanan bulgu.** REVIEW-04’ün 2999 ms’deki geçerli one-shot örneğinde gerçek callback LOW üretiyor. Kuyruğa kabul ve Tmr Svc apply test modelinde ayrı olaylar. Bağımsız g++ 15.2.0 derlemesinde tasks.cpp ayrı bağlandı; gerçek sürücü 18/18, mock 15/15 ve ürün diff whitespace kontrolü geçti. GPIO16, iki PlatformIO build’i, dashboard ve emulator PASS sonuçlarının kaynağı HANDOFF-05. Fiziksel doğrulama SS-HW-01 kapsamında açık.

**MEDIUM · Eski callback son 2 ms içinde yeni darbeyi kısaltıyor.** lock_real.cpp içindeki solenoidTimerCallback() tüm callback’lere aynı 2998 ms eşiğini uyguluyor. Test 18B eski callback’i yeni darbenin 2000. milisaniyesinde deniyor. Bağımsız sınır deneyi aynı eski callback enjeksiyonunu kullandı: ilk arm 0, başarısız timer stop ile kapama 500, yeni arm 1000, yeni geçerli timer vadesi 4000 ms. serviceLock çağrılmadı. Her alt durum temiz başladı.

| Eski callback anı | Yeni darbe yaşı | Çıkış |
|---|---:|---|
| 3997 ms | 2997 ms | HIGH |
| 3998 ms | 2998 ms | LOW |
| 3999 ms | 2999 ms | LOW |

Son iki satır plan §6.1’in eski callback’in yeni darbeyi kesmemesi koşulunu karşılamıyor. Host enjeksiyonu callback kararını gösterir; sahada görülme sıklığı veya fiziksel hasar hakkında kanıt değildir. Bulgunun etkisi darbenin erken sonlanmasıdır.

**Düzeltme yetkisi.** Antigravity mevcut kapsam ve kilitlerle devam eder. Faz payını geçerli timer’ın programlanmasında karşılayıp callback’in arm deadline eşiğini korumak bir seçenektir. Yeni teslimde geçerli erken-tick, eski callback sınırları, servis uygulama gecikmesi ve toplam +50 ms toleransı birlikte kontrol edilir. Ayrı kilitli HANDOFF-06 ve yeni ürün SHA sonrası Codex tekrar inceler. SS-P0-02 beklemede.
