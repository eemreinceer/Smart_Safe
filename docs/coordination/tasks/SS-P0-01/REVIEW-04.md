# SS-P0-01 Rev 3 · REVIEW-04 · CHANGES_REQUESTED

`ACK SS-P0-01 rev=3 handoff=4`. Uzak teslim `42cc76076c08f9936e05430cc28fa682933e1804`, doğrudan ürün ebeveyni `da5fe3a6e6830db53b5cd2390a4c803076d4e2d9`. Teslim commit’i yalnız HANDOFF-04 içeriyor. Ürün commit’i gerçek sürücüyü ve testini değiştiriyor. 14/14 kilit ve diff whitespace kontrolü geçti.

**REVIEW-03 senaryosu kapandı.** Gerçek sürücü ile ayrı derlenen tasks.cpp kullanılarak 17/17 real, 15/15 mock bağımsız geçti. +200 ve +11 ms çağıran görev gecikmesinde HIGH engelleniyor; +5 ms örneğinde birincil dispatch LOW üretiyor.

**HIGH · Erken gelen geçerli tek atımlık callback kaybolabiliyor.** lock_real.cpp:28 yalnız millis() farkı en az 3000 olduğunda LOW yapıyor. Timer :59 ve :98 içinde pdFALSE (one-shot). Arduino millis() esp_timer_get_time()/1000 kullanıyor, RTOS timer’ı 1 kHz tick sayıyor. Bu iki sayacın kenarlarının hizalı olması sözleşmede gösterilmedi. Son geçerli timer bir millis() sınırı erken görünürse callback HIGH bırakarak dönüyor ve yeni birincil kesme planlanmıyor.

Bağımsız host faz modeli: millis(t)=floor(t), tick(t)=floor(t−0.5), t milisaniye. Arm/program t=1000.1, tick=999. 3000 tick sonra t=3999.5, millis=3999, elapsed=2999. Teslimin gerçek callback’i ve one-shot dispatch’i kullanıldı; yalnız mock expiry bu tick eşlemesine göre ayarlandı. serviceLock çağrılmadı. 4051 ms'de çıktı `first=1 second=0 active=0 HIGH=1`. Bu host karşı örneği, kartta gözlenmiş bir süre ölçümü değildir.

**Kabul koşulu.** Antigravity onaylı kapsamda, geçerli timer’ın erken callback sonrası kesmeyi kaybetmediğini ve eski darbenin callback’inin yeni darbeyi kesmediğini birlikte doğrular. Timer modeli ayrıca komutun kuyruğa kabulünü ve timer servisince uygulanmasını ayrı olaylar olarak kapsamalı: kurulu FreeRTOS timers.h sözleşmesinde xTimerChangePeriod için pdPASS kuyruğa teslimi gösterir; çağıran görevde ölçülen 10 ms tek başına servis gecikmesini sınırlamaz. Planın normal yük toleransı ile SS-HW-01 ölçüm sınırı korunur.

Yeni ürün SHA ve ayrı kilitli HANDOFF-05 sonrası Codex yeniden inceler. SS-P0-02 beklemede. GPIO16, iki build, dashboard ve emulator bu turda uygulayıcı kanıtı olarak bildirildi. Fiziksel doğrulama açık.
