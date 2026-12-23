# SS-P0-01 rev 3 · REVIEW-02 · CHANGES_REQUESTED

Codex bağımsız incelemesi. Ürün karşılaştırması `faa3d4b..02e2ab8836b1f7814769504b67ef95c48d6c15b8` (11 yol), ayrı HANDOFF-02 teslimi `505debd`.

**HIGH · Birincil timer, arm ile reset arasındaki gecikmeyi deadline’a ekliyor.** `src/lock_real.cpp:57,72,99,132` içinde referans arm başlangıcı, timer periyodu sabit 3000 ms. Kurulu ESP32 FreeRTOS başlığında xTimerReset reset anındaki xTaskGetTickCount() ile programlanıyor. Timer servisinin ek dispatch gecikmesi olmasa bile plan §2.3 birincil yol toleransı (+50 ms) aşılabilir.

Bağımsız host deneyi (g++ 15.2.0, gerçek sürücü ve teslimdeki mock’lar): arm=1000 ms, Faz 1 çıkış hook’unda +200 ms, reset hook’unda saat kaydı, taskSystem yedek yolu kapalı. Mock’un kaydettiği periyotla reset+periyot anında bir kez callback çalıştırıldı. Çıktı `reset=1200 due=4200 target=4000 HIGH_at_target=1`; callback sonrası LOW. Test 6 bunun yerine 4000 ms’de serviceLock() çağırdığı için yedek yol geçerken birincil hata görünmüyor. Bu bir host zamanlama modelidir.

**Düzeltme yetkisi.** Antigravity aynı izole dalda ve onaylı kilitler içinde birincil kesmeyi arm deadline’ına bağlar. Kalan süreyi güvenle programlayamıyorsa HIGH üretmeden döner. Regresyon, servis adımını çağırmadan gerçek reset anı ve programlanan süre üzerinden callback’i dispatch eder; reset öncesi +200 ms ve tükenmiş bütçeyi, eski callback/yeni darbe ayrımını kapsar. Yeni ürün SHA’sı ve ayrı kilitli HANDOFF-03 sonrası Codex bağımsız incelemeyi tekrarlar.

**Doğrulama.** Bağımsız host real 17/17, mock 15/15, GPIO16 pozitif ve beklenen negatif tanı, dashboard unit ve diff whitespace kontrolü geçti. Firmware build ve Firebase emulator PASS sonuçları uygulayıcının HANDOFF-02 beyanıdır. Fiziksel ölçüm SS-HW-01 kapsamında açıktır. SS-P0-02 başlangıcı teknik kabulü bekler.
