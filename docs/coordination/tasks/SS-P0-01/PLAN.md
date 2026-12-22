# Görev planı

- **Görev kimliği ve plan revizyonu:** `SS-P0-01` — rev `1`
- **Durum:** `IN_REVIEW`
- **Gönderen, Antigravity sorumlusu ve önerilen uygulama ajanı:**
  - Gönderen: `antigravity`
  - Antigravity sorumlusu: `antigravity`
  - Önerilen uygulama ajanı: `opencode` (ön koşul: Codex’in `opencode` ACK değerlendirmesi ve yazılı `DECISION.md` onayı)
- **Kaynak branch ve HEAD, başlangıç diff’i, atanan ajanın branch’i, worktree yolu ve uzak ref:**
  - Koordinasyon kaynağı: `codex/agent-governance` @ `f3709431c824661f8a1d4d45e4c238591e463719`
  - Kod başlangıcı: `codex/schematic-cleanup` @ `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` (ortak daldaki `9e1a3cea9be6da0fc1f656b3a46b960780141159` ve `stash@{0}` içindeki önceki yerel diff korunur; hiçbirine dokunulmaz)
  - Plan branch / worktree / uzak ref: `agent/antigravity/ss-p0-01`, `/home/pipe/Desktop/Smart_Safe-antigravity`, `origin/agent/antigravity/ss-p0-01`
  - Atanacak uygulama branch / worktree / uzak ref: `agent/opencode/ss-p0-01`, `/home/pipe/Desktop/Smart_Safe-opencode-p0-01`, `origin/agent/opencode/ss-p0-01` (yeni ve izole worktree; `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` üzerinden açılacaktır)

## `opencode` COORD-3 teyit ön inceleme kaydı

- **Branch / uzak ref:** `agent/opencode/coord-3-onboarding` (`origin/agent/opencode/coord-3-onboarding`)
- **Tam commit SHA:** `9799a019116e7e5ffa21a8c5aeac4b8062aaa390` (parent: `002e03460e2a36ad42639032ea049125f61a9abf`)
- **Kapsam ve kilit:** Yalnızca `docs/coordination/acks/opencode.md` eklendi; gizli veri/gerçek UID bulunmuyor; kilit aktif (`opencode` / `COORD-3-ONBOARDING` / rev `1`).
- **Ön inceleme uyarıları (Codex kararına sunulanlar):**
  1. `opencode` ayrı yeni worktree açmak yerine ortak `/home/pipe/Desktop/Smart_Safe` dizinini kullandı ve önceki 22 dosyalık yerel diff’i `stash@{0}: On codex/schematic-cleanup: opencode local files before branch switch` olarak stash’ledi. Antigravity bu stash’e, `opencode` branch’ine ve ortak dizine dokunmadı.
  2. Teyit metni `f370943` içinde istenen *yazılı plan onayı, dosya kilidi ve repo hijyeni* kabulünü ayrı ayrı yazmak yerine tek genel cümlede topluyor; okunan dosya listesinde `docs/coordination/acks/README.md`, `docs/coordination/tasks/README.md` ve `scripts/agent_lock.py` eksik ve dosya sonunda yeni satır yok.
  3. `SS-P0-01` onaylandığında `opencode` mutlaka yeni ve izole `/home/pipe/Desktop/Smart_Safe-opencode-p0-01` worktree’sinde (`agent/opencode/ss-p0-01`) görevlendirilecektir; ortak `/home/pipe/Desktop/Smart_Safe` dizini ve `stash@{0}` kullanılmayacaktır.

## Sorun, önerilen değişiklik ve etkilenen katman

- **Etkilenen katmanlar:** `Low-level control`, `Sensing / perception`, `Safety / audit`.
- **Sorun:**
  1. `unlockSafe()` solenoid çıkışını süre sınırı olmadan HIGH tutabiliyor; timer oluşturma/kurma arızaları kontrol edilmiyor ve aktif darbe sırasında tekrarlı açma başlangıç zamanını uzatabiliyordu.
  2. Önceki yerel denemede `LOCK_SENSE_PIN = 16` varsayılanı AI Thinker ESP32-CAM (`-DBOARD_HAS_PSRAM`) PSRAM CS# piniyle çakışıyor, `serviceLock()` içindeki `OUTPUT` pin `digitalRead(RELAY_PIN)` kilidi hemen kapatıyor ve spinlock içinde `notifyCloudUrgent()` çağrısı FreeRTOS panic riski oluşturuyordu.
- **Önerilen değişiklik:**
  1. İlk HIGH geçişine bağlı, aynı aktif pencerede uzatılamayan yazılım üst sınırı uygula (`SOLENOID_MAX_ON_MS = 3000`; bu değer donanımda doğrulanmış sürekli solenoid çalışma sınıfı olarak etiketlenmez).
  2. `xTimerCreate()` ve `xTimerReset(..., pdMS_TO_TICKS(5))` arızalarında fail-closed davran: çıkışı LOW tut ve `unlockSafe()` `false` dönsün.
  3. `serviceLock()` ile bağımsız periyodik kapanmayı `millis()` wraparound’a dayanıklı unsigned farkla uygula; `lockSafe()` ve `inhibitUnlocks()` içinde spinlock dışında `xTimerStop()` çağır. Timer callback kısa ve non-blocking kalsın (`Serial.println` yok, spinlock içinde `notifyCloudUrgent()` yok, `OUTPUT` pin üzerinde `digitalRead(RELAY_PIN)` yok).
  4. `LOCK_SENSE_PIN = -1`, `LOCK_SENSE_ENABLED = 0` varsayılanını getir ve `#if defined(BOARD_HAS_PSRAM) && LOCK_SENSE_PIN == 16` için `#error` ekle. Sensör kapalıyken `status` içinde `lock_sensor_available: false`, `lock_physically_closed: null`, `lock_state_match: null` yayınla; komut edilen durumu fiziksel durum yerine geçirme.
  5. `taskSystem` içinde `serviceLock()` sonucunu ve `reportedLocked` geçişini izleyip kapanma bildirimini spinlock dışında `notifyCloudUrgent()` ile gönder.

## Kilitlenecek repo-relative dosyalar ve sahipleri

Plan aşamasında yalnızca `docs/coordination/tasks/SS-P0-01/PLAN.md` kilitlidir (`antigravity` / `SS-P0-01` / rev `1`). Aşağıdaki uygulama dosyaları yalnızca Codex’in `APPROVED` kararından sonra `opencode` / `SS-P0-01` / rev `1` adına tek komutta kilitlenecektir:

| Dosya | Planlanan sahip | Kapsam notu |
|---|---|---|
| `FIRMWARE/Platform.IO/include/config.h` | `opencode` | `SOLENOID_MAX_ON_MS`, `LOCK_SENSE_PIN=-1`, `LOCK_SENSE_ENABLED=0`, GPIO16 `#error` |
| `FIRMWARE/Platform.IO/include/lock.h` | `opencode` | `bool serviceLock()`, `isLockSensorAvailable()`, `isLockPhysicallyClosed()` |
| `FIRMWARE/Platform.IO/src/lock_real.cpp` | `opencode` | Fail-closed timer, wraparound-safe `serviceLock()`, spinlock dışı `xTimerStop()`, opt-in sensör |
| `FIRMWARE/Platform.IO/src/lock_mock.cpp` | `opencode` | Gerçek sürücüyle eşdeğer deadline, no-extend, `serviceLock()`, `isLockSensorAvailable()==false` |
| `FIRMWARE/Platform.IO/src/tasks.cpp` | `opencode` | Yalnız `taskSystem` içinde `serviceLock()` ve `reportedLocked` bildirimi |
| `FIRMWARE/Platform.IO/src/firebase.cpp` | `opencode` | Yalnız `updateDeviceStatus` sensör alanları (`lock_sensor_available`, `lock_physically_closed`, `lock_state_match`) |
| `FIRMWARE/WEB/akilli-kasa-dashboard/database.rules.json` | `opencode` | Yalnız `status` altındaki üç sensör alanının doğrulaması |
| `FIRMWARE/WEB/akilli-kasa-dashboard/tests/remote-unlock-rules.test.cjs` | `opencode` | Sensör `null`/`false`, boolean `true`/`false` ve geçersiz tip `401` regresyonları |
| `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp` | `opencode` | Sahte saat/GPIO/timer host regresyonları |
| `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h` | `opencode` | Host test mock durumu |
| `FIRMWARE/Platform.IO/host_tests/mocks/Arduino.h` | `opencode` | Host test Arduino mock’u |
| `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h` | `opencode` | Host test FreeRTOS tip mock’u |
| `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h` | `opencode` | Host test timer oluşturma/reset/stop/callback mock’u |

## Bağımlılıklar ve çakışan dosyalar

- **Ön koşullar:** Codex’in `opencode` COORD-3 ACK değerlendirmesi ve `SS-P0-01` rev `1` için `DECISION.md` (`APPROVED`).
- **`SS-P0-02` (ayrı planlanacak — uzaktan açma/kapatma uyumluluğu):** `firebase.cpp`, `database.rules.json`, `remote-unlock-rules.test.cjs` dosyaları ortaktır. `SS-P0-01` kabul edilip kilitleri bırakıldıktan sonra devredilecektir.
- **`SS-P1-01` (Firebase tek mutex/WDT):** `firebase.cpp` ve `tasks.cpp` dosyaları ortaktır; sıralı yürütülecektir.
- **`SS-P1-02` (learn race):** `database.rules.json` ortaktır; sıralı yürütülecektir.

## Korunacak sözleşmeler ve kapsam dışı eylemler

- **Korunacak:** Admin uzaktan açma, komut tazeliği, tek seferlik ETag claim, OWNER kartı, öğrenme kilidi, kart alanı boşalmadan yeniden açmama, emulator portu `19011`, mevcut `.github/workflows/firmware-ci.yml`.
- **Kapsam dışı:** `SS-P0-02` komut protokolü değişikliği (`/unlock` toggle ayrımı), canlı Firebase deploy, OTA, `main` commit/push, fiziksel enerjilendirme veya solenoid yük testi, `stash@{0}` veya `codex/schematic-cleanup` geçmişine müdahale, yeni npm bağımlılığı/lockfile veya mükerrer CI workflow.

## Kabul senaryoları, test komutları ve gerekli cihaz ölçümleri

1. **Host regresyon (`FIRMWARE/Platform.IO`):**
   - `g++ -std=c++17 -Wall -Wextra -DSIMULATION_MODE=0 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp -o /tmp/test_lock_real && /tmp/test_lock_real`
   - Kapsanan senaryolar: `initLock()` GPIO16’ya dokunmaz; `xTimerCreate()` ve `xTimerReset()` arızası fail-closed (çıkış LOW, `false`); aktif HIGH pencerede ikinci `unlockSafe()` reddedilir ve deadline uzamaz; `millis()` wraparound; erken `lockSafe()` + eski timer callback yeni darbeyi kesmez; OTA `inhibitUnlocks()` çıkışı LOW tutar ve sonraki açmayı reddeder.
   - Negatif derleme kontrolü: `-DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16` ile derlemenin `#error` vererek durduğu doğrulanır.
   - `lock_mock.cpp` eşdeğerliği ve ağ/kamera/audit/kuyruk baskısından bağımsız kapanma doğrulanır.
2. **Firmware build (`FIRMWARE/Platform.IO`):**
   - `pio run -e esp32cam && pio run -e esp32cam-hardware`
   - Provisioned `esp32cam-production` build’i yalnızca yerelde preflight olarak raporlanır; imaj veya `secrets.h` Git/artifact içine konmaz.
3. **Dashboard ve RTDB emulator (`FIRMWARE/WEB/akilli-kasa-dashboard`, port `19011`):**
   - `node tests/dashboard-state.test.cjs`
   - `npx --yes --package firebase-tools@16.0.1 firebase emulators:exec --only database --project demo-smartsafe-ci --config firebase.emulator.json "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs"`
   - Yeni assertion’lar: sensör yokken `lock_sensor_available: false, lock_physically_closed: null, lock_state_match: null` (`200`); sensör varken boolean değerler (`200`); geçersiz tipler (`401`).
4. **Fiziksel ölçüm sınırı (ayrı kabul kapısı):**
   - `SOLENOID_MAX_ON_MS = 3000` yalnızca yazılım üst sınırıdır. Gerçek yük testinden önce solenoid devreden ayrılmış halde MOSFET gate/çıkış HIGH süresi ölçülecek, solenoid datasheet sürekli/darbe çalışma sınıfı ve `docs/PHYSICAL_BRINGUP_CHECKLIST.md` koşulları ayrıca doğrulanacaktır.

## Geri dönüş yolu ve açık kararlar

- **Geri dönüş:** `agent/opencode/ss-p0-01` branch’i `codex/schematic-cleanup`’tan ayrı olduğundan tek branch/commit geri alımıyla etkisizleştirilir; canlı sistem etkisi yoktur.
- **Açık kararlar:**
  1. `opencode` ACK (`9799a019116e7e5ffa21a8c5aeac4b8062aaa390`) kabul edilecek mi, yoksa ayrı yeni worktree’de yenilenecek mi?
  2. `stash@{0}` içinde korunan önceki 22 dosyalık yerel diff nasıl tasfiye/devredilecek?
  3. `SS-P0-02` için ayrı plan (`IN_REVIEW`) `SS-P0-01` sonrası mı, yoksa eşzamanlı taslak olarak mı açılsın?
  4. `3 s` yazılım üst sınırı donanım datasheet’iyle ne zaman doğrulanacak (`SS-HW-01`)?

## Baş mühendis karar kaydı

Karar Codex tarafından ayrı `docs/coordination/tasks/SS-P0-01/DECISION.md` dosyasına yazılır. Yazılı `APPROVED` kararı ve dosya kilitleri tamamlanmadan uygulama başlatılmaz.
