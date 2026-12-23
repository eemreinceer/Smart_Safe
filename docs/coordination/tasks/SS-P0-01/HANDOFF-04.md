# Handoff · SS-P0-01 (Rev 3 · HANDOFF-04)

- **Görev kimliği ve amaç:** `SS-P0-01` — `REVIEW-03` (`d7fde0ad890b1bc553cdef21da7e21cb1e49636d`) bulgusunun giderilmesi: kalan süre hesabı ile `xTimerChangePeriod(...)` arasındaki gecikme/preemption (`programDriftMs > 10 ms`) için fail-closed koruma ve yedek `serviceLock()` olmadan doğrudan birincil timer dispatch regresyonları.
- **Plan revizyonu ve teslim sıra numarası:** rev `3` · `HANDOFF-04`
- **Gönderen / Alıcı (bağımsız reviewer):** `antigravity` → `codex` (proje sahibi bilgisine) · Bağımsız reviewer: `codex` (`REVIEW-04`)
- **Tarih ve durum:** 23 Aralık 2026 · **`READY FOR REVIEW (REVIEW-04)`**
- **Referans SHA’lar:**
  - `REVIEW-03` kararı: `d7fde0ad890b1bc553cdef21da7e21cb1e49636d` (`origin/codex/agent-governance`, `docs/coordination/tasks/SS-P0-01/REVIEW-03.md` + `STATUS.md`)
  - Önceki karar/plan/devir: `5395f763367fc3bd9e08f7929e51a436044b1ee9`, `02c27313b4dc5a4014777343b9aed5859436eb62`, `98f536a2c1f6c30797b9ef200a202d39efbe2925`, `b39481c8bef13c5fdd713ec75b2b1c8bb1f0a86a`, politika `602909d6349f4a1cd6d71ff59333ea983592722b`
  - Önceki teslim / ürün: `cbd92df822902fac051bbed90dcc2a51ae3068ad` / `72ecaf58077cb69b8cbdfddda11d2abec357ed1c`
  - Ürün tabanı: `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`
  - Yeni ürün commit SHA: `da5fe3a6e6830db53b5cd2390a4c803076d4e2d9` (`fix(lock): fail closed on post-calculation timer programming drift`)
  - Branch / worktree: `agent/antigravity/ss-p0-01-impl` · `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`
- **Ortam ve çözülmüş bağımlılıklar:** `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`, `PlatformIO Core 6.2.0`, `espressif32 @ 7.0.1` (AI Thinker ESP32-CAM), `framework-arduinoespressif32 @ 3.20017.241212+sha.dcc1105b`, `toolchain-xtensa-esp32 @ 8.4.0+2021r2-patch5`, `tool-esptoolpy @ 2.41100.0 (4.11.0)`, `MFRC522 @ 1.4.12`, `DFRobotDFPlayerMini @ 1.0.6`, `Node v24.18.0`, `OpenJDK 25.0.5.1`, `firebase-tools@16.0.1` (`firebase.emulator.json`, port `19011`).

## 1. Kapsam ve Kilit Durumu

`cbd92df822902fac051bbed90dcc2a51ae3068ad..da5fe3a6e6830db53b5cd2390a4c803076d4e2d9` ürün düzeltme diff’i yalnız **2 kilitli ürün dosyasını** değiştirir; `faa3d4b..da5fe3a -- FIRMWARE/` kümülatif diff’i tam **11 kilitli ürün dosyasıdır**:

- `M` `FIRMWARE/Platform.IO/src/lock_real.cpp`
- `M` `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp`
- Ayrı teslim commit’i: `A` `docs/coordination/tasks/SS-P0-01/HANDOFF-04.md`

Kilitler `antigravity` / `SS-P0-01` / rev `3` üzerinde açıktır (11 ürün + `HANDOFF-02.md` + `HANDOFF-03.md` + `HANDOFF-04.md`; `check` **PASS**). Git kimliği: `eemreinceer <239610457+eemreinceer@users.noreply.github.com>`, mesajlarda ajan adı/trailer yoktur.

## 2. `REVIEW-03` Düzeltmesi

- **`src/lock_real.cpp`:**
  - `static constexpr uint32_t kMaxArmProgramDriftMs = 10U;` eklendi (plan §2.3 `+50 ms` normal birincil yol toleransının belirgin biçimde altında).
  - `unlockSafe()` Faz 2’de `beforeProgramMs = millis()` yakalanıp `elapsedBeforeProgram = static_cast<uint32_t>(beforeProgramMs - armStartMs)` hesaplandı.
  - `unlockSafe()` Faz 3 spinlock içinde `nowMs = millis()`, `armElapsed = static_cast<uint32_t>(nowMs - armStartMs)`, `programDriftMs = static_cast<uint32_t>(nowMs - beforeProgramMs)`, `programDrifted = (programDriftMs > kMaxArmProgramDriftMs)` eklendi.
  - Hesaplama ile `xTimerChangePeriod` tamamlanması arasına `> 10 ms` gecikme/preemption girerse Faz 3 **fail-closed** iptal eder (`s_arming=false`, `RELAY_PIN=LOW`, `s_isLocked=true`, `genMatch && s_solenoidTimer != NULL` ise `xTimerStop`, mutex bırakılır, `return false` — sıfır `HIGH`).
  - Sınır içi akışta (`programDriftMs <= 10 ms`) birincil timer’ın en kötü durum bitişi `armStartMs + 3000 + 10 ms` (`<= armStartMs + 3010 ms`, `+50 ms` tolerans sınırının içinde) kalır.
- **`host_tests/test_lock_real.cpp` (`serviceLock()` çağrılmadan, yalnız `dispatchDueSolenoidTimer()`):**
  - Alt durum E (`REVIEW-03` tam senaryosu: `arm=1000`, `onTimerResetHook` içinde `+200 ms`) → `unlockSafe() == false`, sıfır `HIGH`, `lastRelayValue == LOW`, `isSafeLocked() == true`, `timerStopCount == 1`, `mutexHeld == false`.
  - Alt durum F (drift sınırı üstü: `onTimerResetHook` içinde `+11 ms`) → `unlockSafe() == false`, sıfır `HIGH`, `timerStopCount == 1`, `mutexHeld == false`.
  - Alt durum G (drift sınırı içi: `onTimerResetHook` içinde `+5 ms`) → `unlockSafe() == true`, `GPIO_HIGH` at `1005`, `timerDueAtMs == 4005` (`<= 4050`), `t=4004` `HIGH`, `t=4005` birincil timer ile `LOW`.

## 3. Doğrulama Sonuçları (`da5fe3a6e6830db53b5cd2390a4c803076d4e2d9`)

Başlangıç dizini: `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`

| Kontrol | Komut | Sonuç | Kanıt |
|---|---|---|---|
| Host gerçek sürücü (ayrı `src/tasks.cpp` bağlantılı) | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -Ihost_tests/mocks -Iinclude -c host_tests/test_lock_real.cpp -o /tmp/test_lock_real.o && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -DSMARTSAFE_HOST_TEST_TASKS_LOCK_STEP -Ihost_tests/mocks -Iinclude -c src/tasks.cpp -o /tmp/tasks_step.o && g++ /tmp/test_lock_real.o /tmp/tasks_step.o -o /tmp/test_lock_real && /tmp/test_lock_real)` | `PASS` | `Run: 17, Passed: 17, Failed: 0` (exit 0). |
| Host mock sürücü | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_mock.cpp -o /tmp/test_lock_mock && /tmp/test_lock_mock)` | `PASS` | `Run: 15, Passed: 15, Failed: 0` (exit 0). |
| GPIO16 pozitif | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=-1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp)` | `PASS` | exit 0. |
| GPIO16 negatif (tek satır tanı) | `(cd FIRMWARE/Platform.IO && out="$(g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp 2>&1)" && { echo "HATA: beklenmeyen basari"; exit 1; } || { printf '%s\n' "$out"; printf '%s\n' "$out" | grep -Eq 'config\.h:[0-9]+:[0-9]+: error: #error .*(PSRAM|GPIO.?16)'; })` | `PASS` | `include/config.h:117:2: error: #error "GPIO16 cannot be used as LOCK_SENSE_PIN when BOARD_HAS_PSRAM is defined (PSRAM CS# conflict)"`. |
| Firmware `esp32cam` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam)` | `PASS` | `SUCCESS`, 1.20 s, RAM 16.6% (54456 B), Flash 52.1% (1024109 B), yeni uyarı yok. |
| Firmware `esp32cam-hardware` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam-hardware)` | `PASS` | `SUCCESS`, 3.22 s, RAM 13.3% (43528 B), Flash 39.5% (776249 B), yeni uyarı yok. |
| Dashboard unit | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs)` | `PASS` | exit 0. |
| Firebase emulator kuralları | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec --only database --project demo-smartsafe-ci --config firebase.emulator.json "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs")` | `PASS` | Port `19011`, exit 0. |
| Diff/hijyen | `git diff --check faa3d4b77ac543bbb4b9f40960de7757ce1c194c..da5fe3a6e6830db53b5cd2390a4c803076d4e2d9 -- FIRMWARE/` | `PASS` | Boş çıktı, exit 0; tam 11 ürün dosyası. |
| Fiziksel süre / tekrar ölçümü | — | `HARDWARE UNVERIFIED` | `SS-HW-01` ve ayrı proje sahibi izni kapısı. |

## 4. Açık Riskler, Geri Dönüş ve Sıradaki Adım

- **Fiziksel donanım (`SS-HW-01`) ve `SS-P0-02` Rev 2:** Host testi donanım zamanlama kanıtı değildir. `SS-P0-02` teknik kabul sonrası ayrı kararla başlar; `SS-P0-01` tek başına sahaya/`main`’e çıkamaz.
- **Geri dönüş:** Yalnız izole `agent/antigravity/ss-p0-01-impl` dalında çalışıldı; `main`, `codex/schematic-cleanup`, `stash@{0}` ve OpenCode’un `c33ce74` dalı/WIP’i etkilenmedi.
- **Sıradaki adım:** Codex bağımsız **`REVIEW-04`** incelemesini yapar ve kabul/kilit bırakma kararını bildirir.
- **Alıcı teyidi:** `ACK SS-P0-01 rev=3 handoff=4`
