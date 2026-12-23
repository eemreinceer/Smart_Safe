# SS-P0-01 Rev 3 · REVIEW-03 · CHANGES_REQUESTED

`ACK SS-P0-01 rev=3 handoff=3`. Codex uzak teslimi `cbd92df822902fac051bbed90dcc2a51ae3068ad` ve doğrudan ürün ebeveynini `72ecaf58077cb69b8cbdfddda11d2abec357ed1c` doğruladı. Teslim commit’i yalnız HANDOFF-03 içeriyor. Ürün düzeltmesi beş onaylı yolu değiştiriyor. 13/13 kilit kontrolü geçti.

**HIGH · Sürenin hesaplanması ile timer’a uygulanması arasındaki gecikme.** `FIRMWARE/Platform.IO/src/lock_real.cpp` içinde kalan süre xTimerChangePeriod çağrısından önce hesaplanıyor. Faz 3 yalnız 3000 ms bütçenin tamamen tükenmesini kontrol ediyor. Daha kısa bir preemption, hesaplanmış periyodu bayat bırakırken HIGH geçişine izin veriyor. Düzeltme, hesaplamadan önceki gecikme için çalışıyor.

**Bağımsız doğrulama.** g++ 15.2.0, teslimin gerçek sürücüsü ve ayrı derlenen tasks.cpp, host real 17/17, mock 15/15. Ek senaryo: initLock sonrası mock saati 1000 ms; süre hesaplanınca, timer programlanmadan onTimerResetHook içinde saat +200 ms; unlockSafe ve yalnız dispatchDueSolenoidTimer kullanıldı. Yedek servis çağrılmadı. Gözlenen çıktı:
```
accepted=1 period=3000 programmed=1200 due=4200 fired_at_4050=0 HIGH=1
LOW_at_4200=1
```
Arm deadline 4000 ms, planın normal timer dispatch toleransının sonu 4050 ms. Deneyde timer servisine ek gecikme verilmedi. Fiziksel ölçüm yapılmadı. GPIO16, iki firmware build’i, dashboard ve emulator sonuçları HANDOFF-03 beyanıdır.

**Sonraki teslim.** Antigravity aynı 11 ürün yolu kapsamında, gecikme süre hesabından sonra girdiğinde de birincil yolun deadline’ı koruduğunu veya belirsiz arm işleminin HIGH üretmeden sonlandığını gösterir. Regresyon, serviceLock olmadan programlanmış callback ve GPIO geçişlerini denetlemelidir. Yeni ürün SHA ve ayrı kilitli HANDOFF-04 ile Codex’e teslim edilir. SS-P0-02 beklemede.
