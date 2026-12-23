# Handoff · SS-P0-01 (Rev 3 · HANDOFF-03)

- **Görev kimliği ve amaç:** `SS-P0-01` — `REVIEW-02` (`5395f763367fc3bd9e08f7929e51a436044b1ee9`) bulgusunun giderilmesi: birincil timer’ın arm-to-program gecikmesini deadline’a eklemeden kalan bütçeyle (`armStartMs + SOLENOID_MAX_ON_MS`) programlanması ve yedek `serviceLock()` olmadan doğrudan birincil timer dispatch’iyle doğrulanması.
- **Plan revizyonu ve teslim sıra numarası:** rev `3` · `HANDOFF-03`
- **Gönderen / Alıcı (bağımsız reviewer):** `antigravity` → `codex` (proje sahibi bilgisine) · Bağımsız reviewer: `codex` (`REVIEW-03`)
- **Tarih ve durum:** 23 Aralık 2026 · **`READY FOR REVIEW (REVIEW-03)`**
- **Referans SHA’lar:**
  - `REVIEW-02` kararı: `5395f763367fc3bd9e08f7929e51a436044b1ee9` (`origin/codex/agent-governance`, `docs/coordination/tasks/SS-P0-01/REVIEW-02.md` + `STATUS.md`)
  - Önceki devir/onay/plan: `02c27313b4dc5a4014777343b9aed5859436eb62`, `98f536a2c1f6c30797b9ef200a202d39efbe2925`, `b39481c8bef13c5fdd713ec75b2b1c8bb1f0a86a`, politika `602909d6349f4a1cd6d71ff59333ea983592722b`
  - Önceki teslim / ürün: `505debdbb11626a64b02374ba10a4506ad3d3add` / `02e2ab8836b1f7814769504b67ef95c48d6c15b8`
  - Ürün tabanı: `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`
  - Yeni ürün commit SHA: `72ecaf58077cb69b8cbdfddda11d2abec357ed1c` (`fix(lock): program primary timer from remaining arm deadline`)
  - Branch / worktree: `agent/antigravity/ss-p0-01-impl` · `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`
- **Ortam ve çözülmüş bağımlılıklar:** `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`, `PlatformIO Core 6.2.0`, `espressif32 @ 7.0.1` (AI Thinker ESP32-CAM), `framework-arduinoespressif32 @ 3.20017.241212+sha.dcc1105b`, `toolchain-xtensa-esp32 @ 8.4.0+2021r2-patch5`, `tool-esptoolpy @ 2.41100.0 (4.11.0)`, `MFRC522 @ 1.4.12`, `DFRobotDFPlayerMini @ 1.0.6`, `Node v24.18.0`, `OpenJDK 25.0.5.1`, `firebase-tools@16.0.1` (`firebase.emulator.json`, port `19011`).

## 1. Kapsam ve Kilit Durumu

`505debdbb11626a64b02374ba10a4506ad3d3add..72ecaf58077cb69b8cbdfddda11d2abec357ed1c` ürün düzeltme diff’i yalnız **5 kilitli ürün dosyasını** değiştirir; `faa3d4b..72ecaf5 -- FIRMWARE/` kümülatif diff’i tam **11 kilitli ürün dosyasıdır**:

- `M` `FIRMWARE/Platform.IO/src/lock_real.cpp`
- `M` `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h`
- `M` `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h`
- `M` `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h`
- `M` `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp`
- Ayrı teslim commit’i: `A` `docs/coordination/tasks/SS-P0-01/HANDOFF-03.md`

Kilitler `antigravity` / `SS-P0-01` / rev `3` üzerinde açıktır (11 ürün + `HANDOFF-02.md` + `HANDOFF-03.md`; `check` **PASS**). Git kimliği: `eemreinceer <239610457+eemreinceer@users.noreply.github.com>`, mesajlarda ajan adı/trailer yoktur.

## 2. `REVIEW-02` Düzeltmesi

- **`src/lock_real.cpp` (`unlockSafe()` Faz 2):** `s_solenoidTimer == NULL` kontrolü korundu; sabit 3000 ms `xTimerReset(...)` yerine programlama anında `elapsedBeforeProgram = static_cast<uint32_t>(millis() - armStartMs)` hesaplandı:
  - `elapsedBeforeProgram >= SOLENOID_MAX_ON_MS` → `xTimerChangePeriod` çağrılmadan fail-closed (`s_arming=false`, `RELAY_PIN=LOW`, `s_isLocked=true`, mutex bırakılır, `return false`).
  - `remainingMs = SOLENOID_MAX_ON_MS - elapsedBeforeProgram`, `remainingTicks = pdMS_TO_TICKS(remainingMs)`.
  - `remainingTicks == 0 || xTimerChangePeriod(s_solenoidTimer, remainingTicks, pdMS_TO_TICKS(5)) != pdPASS` → fail-closed (`HIGH` üretilmeden dönüş).
  - Sonraki gecikmesiz darbelerde `remainingMs = 3000` olduğu için tam 3000 ms periyodu otomatik geri yüklenir; Faz 3 `budgetExhausted` koruması `xTimerChangePeriod` sırasındaki gecikmeye karşı ek güvence olarak kalır.
- **`host_tests/mocks/{mock_state.h,freertos/FreeRTOS.h,freertos/timers.h}`:** `TickType_t`, `xTimerChangePeriod` (spinlock/NULL/0-periyot assert, `timerProgrammedAtMs`, `timerDueAtMs`, `timerProgramCount`, `failTimerChangePeriod`) ve `dispatchDueSolenoidTimer()` (yedek `serviceLock()` çağırmadan birincil timer dispatch’i) eklendi.
- **`host_tests/test_lock_real.cpp`:**
  - Test 2: `xTimerChangePeriod` hatası (`failTimerChangePeriod=true`) → fail-closed.
  - Test 3: Eski callback/yeni darbe ayrımı ve `t=3999` / `t=4000` anlarında doğrudan `dispatchDueSolenoidTimer()` doğrulaması (`serviceLock()` çağrılmadan).
  - Test 6: Alt durum A (program öncesi `+200 ms` → `programmedAt=1200`, `period=2800`, `due=4000`, `t=3999` `HIGH`, `t=4000` birincil timer `LOW`), Alt durum B (program öncesi `+3000 ms` → `timerProgramCount=0`, sıfır `HIGH`), Alt durum C (`xTimerChangePeriod` sırasında `+3000 ms` → Faz 3 fail-closed, `timerStopCount=1`, sıfır `HIGH`), Alt durum D (sonraki gecikmesiz darbe → `period=3000`, `due=8000`, birincil timer `LOW`).

## 3. Doğrulama Sonuçları (`72ecaf58077cb69b8cbdfddda11d2abec357ed1c`)

Başlangıç dizini: `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`

| Kontrol | Komut | Sonuç | Kanıt |
|---|---|---|---|
| Host gerçek sürücü (ayrı `src/tasks.cpp` bağlantılı) | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -Ihost_tests/mocks -Iinclude -c host_tests/test_lock_real.cpp -o /tmp/test_lock_real.o && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -DSMARTSAFE_HOST_TEST_TASKS_LOCK_STEP -Ihost_tests/mocks -Iinclude -c src/tasks.cpp -o /tmp/tasks_step.o && g++ /tmp/test_lock_real.o /tmp/tasks_step.o -o /tmp/test_lock_real && /tmp/test_lock_real)` | `PASS` | `Run: 17, Passed: 17, Failed: 0` (exit 0). |
| Host mock sürücü | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_mock.cpp -o /tmp/test_lock_mock && /tmp/test_lock_mock)` | `PASS` | `Run: 15, Passed: 15, Failed: 0` (exit 0). |
| GPIO16 pozitif | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=-1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp)` | `PASS` | exit 0. |
| GPIO16 negatif (tek satır tanı) | `(cd FIRMWARE/Platform.IO && out="$(g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp 2>&1)" && { echo "HATA: beklenmeyen basari"; exit 1; } || { printf '%s\n' "$out"; printf '%s\n' "$out" | grep -Eq 'config\.h:[0-9]+:[0-9]+: error: #error .*(PSRAM|GPIO.?16)'; })` | `PASS` | `include/config.h:117:2: error: #error "GPIO16 cannot be used as LOCK_SENSE_PIN when BOARD_HAS_PSRAM is defined (PSRAM CS# conflict)"`. |
| Firmware `esp32cam` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam)` | `PASS` | `SUCCESS`, 1.25 s, RAM 16.6% (54456 B), Flash 52.1% (1024109 B), yeni uyarı yok. |
| Firmware `esp32cam-hardware` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam-hardware)` | `PASS` | `SUCCESS`, 3.38 s, RAM 13.3% (43528 B), Flash 39.5% (776233 B), yeni uyarı yok. |
| Dashboard unit | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs)` | `PASS` | exit 0. |
| Firebase emulator kuralları | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec --only database --project demo-smartsafe-ci --config firebase.emulator.json "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs")` | `PASS` | Port `19011`, exit 0. |
| Diff/hijyen | `git diff --check faa3d4b77ac543bbb4b9f40960de7757ce1c194c..72ecaf58077cb69b8cbdfddda11d2abec357ed1c -- FIRMWARE/` | `PASS` | Boş çıktı, exit 0; tam 11 ürün dosyası. |
| Fiziksel süre / tekrar ölçümü | — | `HARDWARE UNVERIFIED` | `SS-HW-01` ve ayrı proje sahibi izni kapısı. |

## 4. Açık Riskler, Geri Dönüş ve Sıradaki Adım

- **Fiziksel donanım (`SS-HW-01`) ve `SS-P0-02` Rev 2:** Host testi donanım zamanlama kanıtı değildir. `SS-P0-02` teknik kabul sonrası ayrı kararla başlar; `SS-P0-01` tek başına sahaya/`main`’e çıkamaz.
- **Geri dönüş:** Yalnız izole `agent/antigravity/ss-p0-01-impl` dalında çalışıldı; `main`, `codex/schematic-cleanup`, `stash@{0}` ve OpenCode’un `c33ce74` dalı/WIP’i etkilenmedi.
- **Sıradaki adım:** Codex bağımsız **`REVIEW-03`** incelemesini yapar ve kilit bırakma/devir kararını bildirir.
- **Alıcı teyidi:** `ACK SS-P0-01 rev=3 handoff=3`
