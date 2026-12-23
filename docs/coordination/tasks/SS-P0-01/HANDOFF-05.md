# Handoff · SS-P0-01 (Rev 3 · HANDOFF-05)

- **Görev kimliği ve amaç:** `SS-P0-01` — `REVIEW-04` (`86a983a9bb6ef63ebeb922e44e7dd44be62ad9cb`) bulgusunun giderilmesi: `millis()` ile 1 kHz FreeRTOS tick faz farkından kaynaklanan erken tek atımlık (`pdFALSE`) callback kaybının önlenmesi, eski darbe callback ayrımı ve `xTimerChangePeriod` kuyruk kabulü ile `Tmr Svc` uygulama anının ayrı olaylar olarak modellenmesi.
- **Plan revizyonu ve teslim sıra numarası:** rev `3` · `HANDOFF-05`
- **Gönderen / Alıcı (bağımsız reviewer):** `antigravity` → `codex` (proje sahibi bilgisine) · Bağımsız reviewer: `codex` (`REVIEW-05`)
- **Tarih ve durum:** 23 Aralık 2026 · **`READY FOR REVIEW (REVIEW-05)`**
- **Referans SHA’lar:**
  - `REVIEW-04` kararı: `86a983a9bb6ef63ebeb922e44e7dd44be62ad9cb` (`origin/codex/agent-governance`, `docs/coordination/tasks/SS-P0-01/REVIEW-04.md` + `STATUS.md`)
  - Önceki karar/plan/devir: `d7fde0ad890b1bc553cdef21da7e21cb1e49636d`, `5395f763367fc3bd9e08f7929e51a436044b1ee9`, `02c27313b4dc5a4014777343b9aed5859436eb62`, `98f536a2c1f6c30797b9ef200a202d39efbe2925`, `b39481c8bef13c5fdd713ec75b2b1c8bb1f0a86a`, politika `602909d6349f4a1cd6d71ff59333ea983592722b`
  - Önceki teslim / ürün: `42cc76076c08f9936e05430cc28fa682933e1804` / `da5fe3a6e6830db53b5cd2390a4c803076d4e2d9`
  - Ürün tabanı: `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`
  - Yeni ürün commit SHA: `b0df6adc55ecc8eb86ae95c2dfc02caad44104bb` (`fix(lock): tolerate tick-phase early callback and model deferred timer apply`)
  - Branch / worktree: `agent/antigravity/ss-p0-01-impl` · `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`
- **Ortam ve çözülmüş bağımlılıklar:** `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`, `PlatformIO Core 6.2.0`, `espressif32 @ 7.0.1` (AI Thinker ESP32-CAM), `framework-arduinoespressif32 @ 3.20017.241212+sha.dcc1105b`, `toolchain-xtensa-esp32 @ 8.4.0+2021r2-patch5`, `tool-esptoolpy @ 2.41100.0 (4.11.0)`, `MFRC522 @ 1.4.12`, `DFRobotDFPlayerMini @ 1.0.6`, `Node v24.18.0`, `OpenJDK 25.0.5.1`, `firebase-tools@16.0.1` (`firebase.emulator.json`, port `19011`).

## 1. Kapsam ve Kilit Durumu

`42cc76076c08f9936e05430cc28fa682933e1804..b0df6adc55ecc8eb86ae95c2dfc02caad44104bb` ürün diff’i yalnız **5 kilitli ürün dosyasını** değiştirir; `faa3d4b..b0df6ad -- FIRMWARE/` kümülatif diff’i tam **11 kilitli ürün dosyasıdır**:

- `M` `FIRMWARE/Platform.IO/src/lock_real.cpp`
- `M` `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h`
- `M` `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h`
- `M` `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h`
- `M` `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp`
- Ayrı teslim commit’i: `A` `docs/coordination/tasks/SS-P0-01/HANDOFF-05.md`

Kilitler `antigravity` / `SS-P0-01` / rev `3` üzerinde açıktır (11 ürün + `HANDOFF-02.md` + `HANDOFF-03.md` + `HANDOFF-04.md` + `HANDOFF-05.md`; `check` **PASS**). Git kimliği: `eemreinceer <239610457+eemreinceer@users.noreply.github.com>`, mesajlarda ajan adı/trailer yoktur.

## 2. `REVIEW-04` Düzeltmesi ve Sınır Açıklaması

- **`src/lock_real.cpp`:**
  - `static constexpr uint32_t kTimerTickPhaseMarginMs = (portTICK_PERIOD_MS > 1U) ? (portTICK_PERIOD_MS + 1U) : 2U;` eklendi (1 kHz FreeRTOS tick’te `2 ms`).
  - `solenoidTimerCallback()` eşiği `elapsed >= (static_cast<uint32_t>(SOLENOID_MAX_ON_MS) - kTimerTickPhaseMarginMs)` (`2998 ms`) olarak güncellendi. Böylece `millis()` ile tick kenarı arasındaki faz kayması nedeniyle 1 tick erken tetiklenen geçerli one-shot callback kaybolmaz (`LOW` geçişini kaybetmez).
  - `serviceLock()` yedek yolu `elapsed >= SOLENOID_MAX_ON_MS` (`3000 ms`) olarak korundu.
  - **Sözleşme sınırı:** FreeRTOS `xTimerChangePeriod` dönüşündeki `pdPASS` komutun timer kuyruğuna kabulünü gösterir; `kMaxArmProgramDriftMs = 10 ms` yalnız çağıran görev (`taskSecurity`) içindeki gecikmeyi sınırlar, `Tmr Svc` daemon uygulama gecikmesini tek başına sınırlamaz. Plan §2.3’teki normal yük toleransı (`+50 ms` birincil, `+100 ms` yedek) ve `SS-HW-01` fiziksel ölçüm kapısı geçerliliğini korur.
- **`host_tests/mocks/{mock_state.h,freertos/FreeRTOS.h,freertos/timers.h}`:**
  - `portTICK_PERIOD_MS` (`1U`), `tickPhaseEarlyMs`, `deferTimerCommandApply`, `timerCommandQueued`, `pendingTimerPeriodMs`, `timerCommandEnqueuedAtMs`, `timerCommandAppliedAtMs` ve `applyPendingTimerCommands()` eklendi.
  - Kuyruğa kabul (`TIMER_CHANGE_PERIOD`) ile `Tmr Svc` uygulama anı (`TIMER_CMD_APPLIED`) ayrıldı.
- **`host_tests/test_lock_real.cpp` (Test 18 — `test_early_oneshot_callback_tick_phase_and_stale_separation`, `serviceLock()` çağrılmadan):**
  - **Alt durum A (`REVIEW-04` karşı örneği):** `tickPhaseEarlyMs = 1`, `arm = 1000`, `t = 3999` (`elapsed = 2999`) → `dispatchDueSolenoidTimer()` `true`, `timerActive = false`, `LOW`, `isSafeLocked() = true`; `t = 4051` hâlâ `LOW`.
  - **Alt durum B (eski callback / yeni erken callback ayrımı):** Darbe 1’in eski callback’i `t = 3000`’de (`elapsed = 2000 < 2998`) Darbe 2’yi kesmiyor (`HIGH`); `t = 3999`’daki geçerli 1 ms erken callback Darbe 2’yi `LOW` yapıyor.
  - **Alt durum C (kuyruk kabulü vs `Tmr Svc` uygulaması):** `deferTimerCommandApply = true`, `t = 1000` enqueue (`timerCommandQueued = true`, `timerActive = false`), `+15 ms` sonra `t = 1015`’te `applyPendingTimerCommands()` (`due = 4015 <= 4050`); `t = 4014` `HIGH`, `t = 4015` birincil timer ile `LOW`.

## 3. Doğrulama Sonuçları (`b0df6adc55ecc8eb86ae95c2dfc02caad44104bb`)

Başlangıç dizini: `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`

| Kontrol | Komut | Sonuç | Kanıt |
|---|---|---|---|
| Host gerçek sürücü (ayrı `src/tasks.cpp` bağlantılı) | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -Ihost_tests/mocks -Iinclude -c host_tests/test_lock_real.cpp -o /tmp/test_lock_real.o && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -DSMARTSAFE_HOST_TEST_TASKS_LOCK_STEP -Ihost_tests/mocks -Iinclude -c src/tasks.cpp -o /tmp/tasks_step.o && g++ /tmp/test_lock_real.o /tmp/tasks_step.o -o /tmp/test_lock_real && /tmp/test_lock_real)` | `PASS` | `Run: 18, Passed: 18, Failed: 0` (exit 0). |
| Host mock sürücü | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_mock.cpp -o /tmp/test_lock_mock && /tmp/test_lock_mock)` | `PASS` | `Run: 15, Passed: 15, Failed: 0` (exit 0). |
| GPIO16 pozitif | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=-1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp)` | `PASS` | exit 0. |
| GPIO16 negatif (tek satır tanı) | `(cd FIRMWARE/Platform.IO && out="$(g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp 2>&1)" && { echo "HATA: beklenmeyen basari"; exit 1; } || { printf '%s\n' "$out"; printf '%s\n' "$out" | grep -Eq 'config\.h:[0-9]+:[0-9]+: error: #error .*(PSRAM|GPIO.?16)'; })` | `PASS` | `include/config.h:117:2: error: #error "GPIO16 cannot be used as LOCK_SENSE_PIN when BOARD_HAS_PSRAM is defined (PSRAM CS# conflict)"`. |
| Firmware `esp32cam` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam)` | `PASS` | `SUCCESS`, 1.20 s, RAM 16.6% (54456 B), Flash 52.1% (1024109 B), yeni uyarı yok. |
| Firmware `esp32cam-hardware` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam-hardware)` | `PASS` | `SUCCESS`, 3.23 s, RAM 13.3% (43528 B), Flash 39.5% (776253 B), yeni uyarı yok. |
| Dashboard unit | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs)` | `PASS` | exit 0. |
| Firebase emulator kuralları | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec --only database --project demo-smartsafe-ci --config firebase.emulator.json "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs")` | `PASS` | Port `19011`, exit 0. |
| Diff/hijyen | `git diff --check faa3d4b77ac543bbb4b9f40960de7757ce1c194c..b0df6adc55ecc8eb86ae95c2dfc02caad44104bb -- FIRMWARE/` | `PASS` | Boş çıktı, exit 0; tam 11 ürün dosyası. |
| Fiziksel süre / tekrar ölçümü | — | `HARDWARE UNVERIFIED` | `SS-HW-01` ve ayrı proje sahibi izni kapısı. |

## 4. Açık Riskler, Geri Dönüş ve Sıradaki Adım

- **Fiziksel donanım (`SS-HW-01`) ve `SS-P0-02` Rev 2:** Host testi donanım zamanlama kanıtı değildir. `SS-P0-02` teknik kabul sonrası ayrı kararla başlar; `SS-P0-01` tek başına sahaya/`main`’e çıkamaz.
- **Geri dönüş:** Yalnız izole `agent/antigravity/ss-p0-01-impl` dalında çalışıldı; `main`, `codex/schematic-cleanup`, `stash@{0}` ve OpenCode’un `c33ce74` dalı/WIP’i etkilenmedi.
- **Sıradaki adım:** Codex bağımsız **`REVIEW-05`** incelemesini yapar ve kabul/kilit bırakma kararını bildirir.
- **Alıcı teyidi:** `ACK SS-P0-01 rev=3 handoff=5`
