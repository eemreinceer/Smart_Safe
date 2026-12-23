# Handoff · SS-P0-01 (Rev 3 · HANDOFF-06)

- **Görev kimliği ve amaç:** `SS-P0-01` — `REVIEW-05` (`b55646ca691ac6f928e0ce040df3a64b06a32ba7`) bulgusunun giderilmesi: `millis()`–tick faz payının `solenoidTimerCallback()` eşiğini düşürmek yerine programlama anında (`+1` tick) karşılanması ve callback’in tam `SOLENOID_MAX_ON_MS` (`3000 ms`) eşiğini koruması.
- **Plan revizyonu ve teslim sıra numarası:** rev `3` · `HANDOFF-06`
- **Gönderen / Alıcı (bağımsız reviewer):** `antigravity` → `codex` (proje sahibi bilgisine) · Bağımsız reviewer: `codex` (`REVIEW-06`)
- **Tarih ve durum:** 23 Aralık 2026 · **`READY FOR REVIEW (REVIEW-06)`**
- **Referans SHA’lar:**
  - `REVIEW-05` kararı: `b55646ca691ac6f928e0ce040df3a64b06a32ba7` (`origin/codex/agent-governance`, `docs/coordination/tasks/SS-P0-01/REVIEW-05.md` + `STATUS.md`)
  - Önceki karar/plan/devir: `86a983a9bb6ef63ebeb922e44e7dd44be62ad9cb`, `d7fde0ad890b1bc553cdef21da7e21cb1e49636d`, `5395f763367fc3bd9e08f7929e51a436044b1ee9`, `02c27313b4dc5a4014777343b9aed5859436eb62`, `98f536a2c1f6c30797b9ef200a202d39efbe2925`, `b39481c8bef13c5fdd713ec75b2b1c8bb1f0a86a`, politika `602909d6349f4a1cd6d71ff59333ea983592722b`
  - Önceki teslim / ürün: `bb073b7e6cf8ae36f9eb45fd7011608b659678c3` / `b0df6adc55ecc8eb86ae95c2dfc02caad44104bb`
  - Ürün tabanı: `faa3d4b77ac543bbb4b9f40960de7757ce1c194c`
  - Yeni ürün commit SHA: `ff7f5da6883a68cc26311fbb3670007b7da4d167` (`fix(lock): compensate tick phase at timer programming and preserve exact deadline`)
  - Branch / worktree: `agent/antigravity/ss-p0-01-impl` · `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`
- **Ortam ve çözülmüş bağımlılıklar:** `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`, `PlatformIO Core 6.2.0`, `espressif32 @ 7.0.1` (AI Thinker ESP32-CAM), `framework-arduinoespressif32 @ 3.20017.241212+sha.dcc1105b`, `toolchain-xtensa-esp32 @ 8.4.0+2021r2-patch5`, `tool-esptoolpy @ 2.41100.0 (4.11.0)`, `MFRC522 @ 1.4.12`, `DFRobotDFPlayerMini @ 1.0.6`, `Node v24.18.0`, `OpenJDK 25.0.5.1`, `firebase-tools@16.0.1` (`firebase.emulator.json`, port `19011`).

## 1. Kapsam ve Kilit Durumu

`bb073b7e6cf8ae36f9eb45fd7011608b659678c3..ff7f5da6883a68cc26311fbb3670007b7da4d167` ürün diff’i yalnız **2 kilitli ürün dosyasını** değiştirir; `faa3d4b..ff7f5da -- FIRMWARE/` kümülatif diff’i tam **11 kilitli ürün dosyasıdır**:

- `M` `FIRMWARE/Platform.IO/src/lock_real.cpp`
- `M` `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp`
- Ayrı teslim commit’i: `A` `docs/coordination/tasks/SS-P0-01/HANDOFF-06.md`

Kilitler `antigravity` / `SS-P0-01` / rev `3` üzerinde açıktır (11 ürün + `HANDOFF-02..06`; `check` **PASS**). Git kimliği: `eemreinceer <239610457+eemreinceer@users.noreply.github.com>`, mesajlarda ajan adı/trailer yoktur.

## 2. `REVIEW-05` Düzeltmesi

- **`src/lock_real.cpp`:**
  - `kTimerTickPhaseMarginMs` kaldırıldı; `static constexpr TickType_t kTimerTickPhaseMarginTicks = 1U;` eklendi.
  - `solenoidTimerCallback()` eşiği tam arm deadline’ına (`elapsed >= SOLENOID_MAX_ON_MS`, `3000 ms`) geri getirildi.
  - `unlockSafe()` Faz 2’de `remainingTicks == 0` kontrolü korunarak `xTimerChangePeriod(s_solenoidTimer, remainingTicks + kTimerTickPhaseMarginTicks, pdMS_TO_TICKS(5))` programlandı.
  - `tick(t) = floor(t - 0.5)` faz kaymasında `3001` tick `elapsed == 3000 ms` anında dolar (geçerli one-shot kaybolmaz); faz farkı `0` ise `elapsed == 3001 ms` (`+1 ms`, plan §2.3 `+50 ms` normal birincil toleransının içinde) kapanır.
- **`host_tests/test_lock_real.cpp` (`serviceLock()` çağrılmadan):**
  - Test 3 (`period=3001, due=4001`), Test 6A (`period=2801, due=4001`), Test 6D (`period=3001, due=8001`), Test 6G (`due=4006 <= 4050`) güncellendi.
  - **Test 18A (geçerli 1 tick erken faz):** `tickPhaseEarlyMs=1`, `arm=1000`, `period=3001`, `due=4000`; `t=3999` `HIGH`, `t=4000` (`elapsed=3000`) `LOW` (`timerActive=false`), `t=4051` hâlâ `LOW`.
  - **Test 18B (`REVIEW-05` eski callback sınır tablosu):** Darbe 1 (`arm=0`, `failTimerStop=true`, `lockSafe()` at `500`), Darbe 2 (`arm=1000`, `tickPhaseEarlyMs=1`, `due=4000`). `3000`, `3997`, `3998` ve `3999 ms` (yaş `2000`, `2997`, `2998`, `2999 ms`) anlarında enjekte edilen eski callback’lerin **tamamı** Darbe 2’yi `HIGH` bırakır; `t=4000`’deki geçerli birincil timer `LOW` yapar.
  - **Test 18C (kuyruk kabulü vs `Tmr Svc` apply + `+50 ms` tolerans):** `deferTimerCommandApply=true`, `t=1000` enqueue, `t=1015` apply → `due=4016 <= 4050`; `t=4015` `HIGH`, `t=4016` birincil timer `LOW`.

## 3. Doğrulama Sonuçları (`ff7f5da6883a68cc26311fbb3670007b7da4d167`)

Başlangıç dizini: `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01-impl`

| Kontrol | Komut | Sonuç | Kanıt |
|---|---|---|---|
| Host gerçek sürücü (ayrı `src/tasks.cpp` bağlantılı) | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -Ihost_tests/mocks -Iinclude -c host_tests/test_lock_real.cpp -o /tmp/test_lock_real.o && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 -DSMARTSAFE_HOST_TEST_TASKS_LOCK_STEP -Ihost_tests/mocks -Iinclude -c src/tasks.cpp -o /tmp/tasks_step.o && g++ /tmp/test_lock_real.o /tmp/tasks_step.o -o /tmp/test_lock_real && /tmp/test_lock_real)` | `PASS` | `Run: 18, Passed: 18, Failed: 0` (exit 0). |
| Host mock sürücü | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_mock.cpp -o /tmp/test_lock_mock && /tmp/test_lock_mock)` | `PASS` | `Run: 15, Passed: 15, Failed: 0` (exit 0). |
| GPIO16 pozitif | `(cd FIRMWARE/Platform.IO && g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=-1 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp)` | `PASS` | exit 0. |
| GPIO16 negatif (tek satır tanı) | `(cd FIRMWARE/Platform.IO && out="$(g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp 2>&1)" && { echo "HATA: beklenmeyen basari"; exit 1; } || { printf '%s\n' "$out"; printf '%s\n' "$out" | grep -Eq 'config\.h:[0-9]+:[0-9]+: error: #error .*(PSRAM|GPIO.?16)'; })` | `PASS` | `include/config.h:117:2: error: #error "GPIO16 cannot be used as LOCK_SENSE_PIN when BOARD_HAS_PSRAM is defined (PSRAM CS# conflict)"`. |
| Firmware `esp32cam` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam)` | `PASS` | `SUCCESS`, 1.35 s, RAM 16.6% (54456 B), Flash 52.1% (1024109 B), yeni uyarı yok. |
| Firmware `esp32cam-hardware` | `(cd FIRMWARE/Platform.IO && pio run -e esp32cam-hardware)` | `PASS` | `SUCCESS`, 3.62 s, RAM 13.3% (43528 B), Flash 39.5% (776253 B), yeni uyarı yok. |
| Dashboard unit | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs)` | `PASS` | exit 0. |
| Firebase emulator kuralları | `(cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec --only database --project demo-smartsafe-ci --config firebase.emulator.json "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs")` | `PASS` | Port `19011`, exit 0. |
| Diff/hijyen | `git diff --check faa3d4b77ac543bbb4b9f40960de7757ce1c194c..ff7f5da6883a68cc26311fbb3670007b7da4d167 -- FIRMWARE/` | `PASS` | Boş çıktı, exit 0; tam 11 ürün dosyası. |
| Fiziksel süre / tekrar ölçümü | — | `HARDWARE UNVERIFIED` | `SS-HW-01` ve ayrı proje sahibi izni kapısı. |

## 4. Açık Riskler, Geri Dönüş ve Sıradaki Adım

- **Fiziksel donanım (`SS-HW-01`) ve `SS-P0-02` Rev 2:** Host testi donanım zamanlama kanıtı değildir. `kMaxArmProgramDriftMs = 10 ms` çağıran görev gecikmesini sınırlar; `Tmr Svc` daemon gecikmesi plan §2.3 ve `SS-HW-01` kapsamında ayrı değerlendirilir. `SS-P0-02` teknik kabul sonrası ayrı kararla başlar.
- **Geri dönüş:** Yalnız izole `agent/antigravity/ss-p0-01-impl` dalında çalışıldı; `main`, `codex/schematic-cleanup`, `stash@{0}` ve OpenCode’un `c33ce74` dalı/WIP’i etkilenmedi.
- **Sıradaki adım:** Codex bağımsız **`REVIEW-06`** incelemesini yapar ve kabul/kilit bırakma kararını bildirir.
- **Alıcı teyidi:** `ACK SS-P0-01 rev=3 handoff=6`
