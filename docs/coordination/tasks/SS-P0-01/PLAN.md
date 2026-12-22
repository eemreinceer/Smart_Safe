# Görev planı · SS-P0-01 (Rev 3)

- **Görev kimliği ve amaç:** `SS-P0-01` — Bağımsız solenoid süre sınırı (`SOLENOID_MAX_ON_MS`), pulse sahipliği/iptal önceliği, fail-closed timer ve GPIO16/PSRAM CS# koruması.
- **Öncelik ve revizyon:** `P0` — rev `3`
- **Önceki plan SHA’sı:** `41563f6d65564ba293c9984b420b18fd1f2a4ee4` (Rev 2, `CHANGES_REQUESTED` — `bd6a26a4f1ec5796998423c968289f5514f5e3f6` ve başlangıç kararı `897d6d55e5f65a54fd705a9e1ac469b3c4a79712`).
- **Rev 3 değişiklik özeti:**
  1. `faa3d4b` çağrı yerleriyle pulse sahipliği, `s_pulseGen` + `s_arming` + non-blocking `s_timerOpMutex` iptal önceliği ve olanaksız/engellenen sıralamalar (§2.1–§2.2).
  2. $t_{\text{arm}}$ / $t_{\text{HIGH}}$ / $t_{\text{LOW}}$ ayrımı, arm gecikmesinde güvenli kısalma, `tasks.cpp:356–395` iş kalemleri, iki yol gecikirse davranış, `LOCK_OPEN_WARN_AFTER_MS` (60 s) sınırı ve fiziksel ölçüm kapısı (§2.3).
  3. GPIO16 pozitif+negatif tanı testi, tüm komutlarda açık başlangıç dizini, `taskSystemServiceLockStep` bağlantı testi, eski `xTimerStop` yarışı ve arm sırasında kapatma senaryoları (§6).
  4. `SS-P0-02` Rev 2 (Seçenek B, yeni kontrol yok, kapalı karma geçiş) ile ortak kabul ve `tasks.cpp` ortaklığının yalnız `SS-P1-01` ile kalması (§1, §5, §7).
  5. `5be5f6d` `STATUS.md`’de belirtilen OpenCode salt okunur test matrisi notu (§6.4).
- **Protokol SHA’sı:** `2a79c60ea9b5d394cc48628577d1e367fa1f252a` · **Güncel karar/yönetim SHA’sı:** `5be5f6d410ecc7a237ac653e4803bce01ea7a4c6` (`origin/codex/agent-governance`).
- **Ürün taban SHA’sı:** `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` (`codex/schematic-cleanup`).
- **Durum:** `IN_REVIEW` (plan revizyonu; ürün dosyalarına yazma izni yoktur).
- **Sorumlular:** Plan/bağımsız reviewer: `antigravity` · Önerilen uygulayıcı (onay sonrası): `opencode`.
- **Dallar / worktree:** Plan `agent/antigravity/ss-p0-01` (`/home/pipe/Desktop/Smart_Safe-antigravity-p0-01`); uygulama (onay sonrası) `agent/opencode/ss-p0-01` (`/home/pipe/Desktop/Smart_Safe-opencode-p0-01`, temiz `faa3d4b` tabanı, `stash@{0}` uygulanmaz).
- **Kilit aracı notu:** Ürün worktree kökünden `/home/pipe/Desktop/Smart_Safe-governance/scripts/agent_lock.py` mutlak yolu kullanılır; script ürün branch’ine kopyalanmaz.

## 1. `cd3d020` (22 M + 25 A) Salt Okunur Envanteri

Referans stash `cd3d020441461cf6e29a9d09d912e895785031c9` (parent `9e1a3ce`, untracked `14f9ffd`) salt okunur incelendi; `git stash apply/pop/drop` yasaktır.

### 1.1 İzlenen Dosyalar (22 M)

| # | Dosya | Önceki durum / kaynak | `SS-P0-01` kararı | Gerekçe / devir |
|---|---|---|---|---|
| 1 | `FIRMWARE/Platform.IO/include/config.h` | Önceki WIP (`SOLENOID_MAX_ON_MS`, `LOCK_SENSE_*`, `DF_RX`) | **UYARLA** | Yalnız `SOLENOID_MAX_ON_MS`, `LOCK_SENSE_PIN=-1`, `LOCK_SENSE_ENABLED=0`, `LOCK_SENSE_ACTIVE_LOW=1`, GPIO16 `#error` alınır; `DF_RX` ertelenir. |
| 2 | `FIRMWARE/Platform.IO/include/lock.h` | Önceki WIP (`serviceLock`, sensör API) | **UYARLA** | `bool serviceLock()`, `uint32_t getLockTransitionSeq()`, `LockPhysicalState`, `isLockSensorAvailable()`, `getLockPhysicalState()`. |
| 3 | `FIRMWARE/Platform.IO/src/lock_real.cpp` | Önceki WIP (timer + `serviceLock`) | **UYARLA** | §2.2’deki `s_pulseGen`, `s_arming`, non-blocking `s_timerOpMutex` ve `s_transitionSeq` ile yeniden uygulanır. |
| 4 | `FIRMWARE/Platform.IO/src/lock_mock.cpp` | Önceki WIP (deadline + `serviceLock`) | **UYARLA** | Gerçek sürücüyle eşdeğer deadline, iptal önceliği, no-extend, `s_transitionSeq`, `inhibitUnlocks()` ve `Unknown` sensör. |
| 5 | `FIRMWARE/Platform.IO/src/tasks.cpp` | Önceki WIP (`taskSystem`, `taskCloud`, `taskAudit`, `taskWifi`) | **UYARLA (kısmi)** | Yalnız `taskSystem` içinde `taskSystemServiceLockStep(...)` bağlantısı; diğer task değişiklikleri `SS-P1-01`/`SS-P1-04`’e ertelenir. |
| 6 | `FIRMWARE/Platform.IO/include/security_manager.h` | Önceki WIP (`securityProcessAudit`) | **ERTELE** | `SS-P1-01`. |
| 7 | `FIRMWARE/Platform.IO/src/security_manager.cpp` | Önceki WIP | **ERTELE** | `SS-P0-02` (Seçenek B) ve `SS-P1-01`/`SS-P1-04`. |
| 8 | `FIRMWARE/Platform.IO/include/systemstate.h` | Önceki WIP (`STATE_SCAN`) | **ERTELE** | Ürün temizliği; kapsam dışı. |
| 9 | `FIRMWARE/Platform.IO/src/systemstate.cpp` | Önceki WIP (`STATE_SCAN`) | **ERTELE** | Ürün temizliği; kapsam dışı. |
| 10 | `FIRMWARE/Platform.IO/include/wifi_manager.h` | Önceki WIP (async NTP) | **ERTELE** | `SS-P1-04`. |
| 11 | `FIRMWARE/Platform.IO/src/wifi_manager.cpp` | Önceki WIP (async NTP) | **ERTELE** | `SS-P1-04`. |
| 12 | `FIRMWARE/Platform.IO/src/alarm_real.cpp` | Önceki WIP (`DF_RX`) | **ERTELE** | Kapsam dışı. |
| 13 | `FIRMWARE/Platform.IO/src/camera_real.cpp` | Önceki WIP (PSRAM heap) | **ERTELE** | Kapsam dışı. |
| 14 | `FIRMWARE/Platform.IO/src/cards.cpp` | Önceki WIP (`ownerProvisioned`) | **ERTELE** | `SS-P1-04`. |
| 15 | `FIRMWARE/Platform.IO/src/firebase.cpp` | Önceki WIP (`RestLock`, sensör telemetrisi) | **ERTELE** | `SS-P1-01`/`SS-P1-04`/`SS-HW-01` (`SS-P0-02` Seçenek B’de dokunulmaz). |
| 16 | `FIRMWARE/Platform.IO/src/main.cpp` | Önceki WIP (`ownerProvisioned`) | **ERTELE** | `SS-P1-04`. |
| 17 | `FIRMWARE/Platform.IO/src/ota.cpp` | Önceki WIP (`otaProvisioned`) | **ERTELE** | `SS-P1-04`. |
| 18 | `FIRMWARE/Platform.IO/wokwi_test.sh` | Önceki WIP (`chmod +x`) | **ERTELE** | `SS-P1-03` (CI). |
| 19 | `FIRMWARE/WEB/akilli-kasa-dashboard/database.rules.json` | Önceki WIP (sensör + `learned`) | **ERTELE** | `SS-HW-01` / `SS-P1-02` (`SS-P0-02` Seçenek B’de dokunulmaz). |
| 20 | `FIRMWARE/WEB/akilli-kasa-dashboard/tests/cards-rules.test.cjs` | Önceki WIP (port + learn yarışı) | **ERTELE** | `SS-P1-02`. |
| 21 | `FIRMWARE/WEB/akilli-kasa-dashboard/tests/remote-unlock-rules.test.cjs` | Önceki WIP (port + sensör) | **ERTELE** | `SS-HW-01` (mevcut `faa3d4b` testi port `19011` ile korunur). |
| 22 | `FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js` | Önceki WIP (`learnedRef.remove`) | **ERTELE** | `SS-P0-02` (Seçenek B) / `SS-P1-02`. |

### 1.2 İzlenmeyen Dosyalar (25 A)

| # | Dosya | Önceki durum / kaynak | `SS-P0-01` kararı | Gerekçe / devir |
|---|---|---|---|---|
| 1 | `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h` | Önceki WIP | **UYARLA** | `g_inCriticalSection`, `g_failTimerStop`, mutex try-take, olay sırası kaydı. |
| 2 | `FIRMWARE/Platform.IO/host_tests/mocks/Arduino.h` | Önceki WIP | **UYARLA** | `digitalWrite`/`Serial` sırası, spinlock dışı çağrı assert’i. |
| 3 | `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h` | Önceki WIP | **KORU/UYARLA** | Minimum tip/makro/mutex mock’u. |
| 4 | `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h` | Önceki WIP | **UYARLA** | `g_failTimerStop`, `xTimerStop` sayacı ve eski callback simülasyonu. |
| 5 | `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp` | Önceki WIP | **UYARLA** | §6.1’deki gerçek sürücü ve `taskSystemServiceLockStep` senaryoları. |
| 6–12 | `mocks/{WiFi,esp_sntp,esp_task_wdt}.h`, `test_{wifi_ntp,provisioning}.cpp`, `{include,src}/provisioning.{h,cpp}` | Önceki WIP | **ERTELE** | `SS-P1-04`. |
| 13–25 | `HANDOFF_*.md` (4), `AGENTS.md`, `docs/coordination/*` (7), `scripts/agent_lock.py` | Eski yerel belgeler | **TAŞIMA** | Ürün dışı / koordinasyon dosyaları; stash’te korunur. |

## 2. Pulse Sahipliği, Eşzamanlılık, Deadline ve Ölçüm Kapısı

### 2.1 Tabandaki (`faa3d4b`) Çağrı Yerleri ve Yürütme Bağlamları

| API | Çağrı yerleri (`faa3d4b`) | Yürütme bağlamı |
|---|---|---|
| `initLock()` | `main.cpp:58` | `setup()` (tek iş parçacığı, task’lar başlamadan önce). |
| `unlockSafe()` | `security_manager.cpp:435` (**tek çağırıcı**) | `taskSecurity` (Core 1, Priority 2). |
| `lockSafe()` | `main.cpp:104`, `tasks.cpp:419`; `security_manager.cpp:295,318,359,407,460`; `ota.cpp:51` (`tasks.cpp:124`); `ota.cpp:110,116,153` (`tasks.cpp:337`); `lock_real.cpp:62` / `lock_mock.cpp:61` (`inhibitUnlocks()` içinden) | `setup`/init hatası; `taskSecurity` (Core 1, P2); `taskCloud` (Core 0, P1); `taskOTA` (Core 0, P1). |
| `inhibitUnlocks()` | `tasks.cpp:234`, `ota.cpp:40` (`tasks.cpp:240`); `ota.cpp:86,90` | `taskCloud` (Core 0, P1); `taskOTA` (Core 0, P1). |
| `serviceLock()` | `tasks.cpp:378`; yeni `solenoidTimerCallback` | `taskSystem` (Core 0, P1); `Tmr Svc`. |
| `isSafeLocked()` | `firebase.cpp:477`, `tasks.cpp:148`; `tasks.cpp:377,379`, `security_manager.cpp:191`; `security_manager.cpp:208,405,430` | `taskCloud`, `taskSystem`, `taskSecurity`. |

### 2.2 Pulse Sahipliği, İptal Önceliği ve Olanaksız Sıralamalar

- **Spinlock (`s_lockMux`) altında korunan durum:** `s_isLocked`, `s_unlockInhibited`, `s_arming`, `s_pulseGen` (monotonik 32-bit nesil sayacı), `s_transitionSeq`, `s_energizedAtMs`.
- **Timer işlem mutex’i (`s_timerOpMutex`, `xSemaphoreCreateMutex()`):** Yalnız `unlockSafe()` (spinlock dışında, create/reset/iptal temizliği) ve `lockSafe()` (spinlock dışında, **non-blocking `xSemaphoreTake(..., 0)` try-take**) kullanır. **`solenoidTimerCallback` ve `serviceLock()` `s_timerOpMutex` ASLA almaz.**
- **`unlockSafe()` 3 fazlı arm/commit:**
  1. *Faz 1 (`s_lockMux`):* `s_unlockInhibited || !s_isLocked || s_arming` ise `return false`. Aksi halde `s_arming = true; myGen = ++s_pulseGen;` (GPIO hâlâ `LOW`).
  2. *Faz 2 (`s_timerOpMutex`, spinlock dışı):* `armStartMs = millis()`; timer yoksa oluştur, `xTimerReset(s_timer, pdMS_TO_TICKS(5))` çağır. Hata varsa spinlock altında `s_arming = false; digitalWrite(RELAY_PIN, LOW); s_isLocked = true;` → mutex bırak → `return false`.
  3. *Faz 3 (`s_lockMux`):* `s_unlockInhibited || !s_arming || s_pulseGen != myGen` ise **iptal kazanır (fail-closed)**: `s_arming = false; digitalWrite(RELAY_PIN, LOW); s_isLocked = true;` → spinlock çık → mutex eldeyken yalnız `s_pulseGen == myGen` ise `xTimerStop(s_timer, 0)` temizle → mutex bırak → `return false`. Ayrıca `static_cast<uint32_t>(millis() - armStartMs) >= SOLENOID_MAX_ON_MS` ise bütçe tükendi (fail-closed, aynı temizlikle `return false`). Aksi halde `s_energizedAtMs = armStartMs; s_arming = false; s_isLocked = false; ++s_transitionSeq; digitalWrite(RELAY_PIN, HIGH);` → spinlock çık → mutex bırak → logla → `return true`.
- **`lockSafe()` (her bağlamdan):**
  1. *Spinlock (`s_lockMux`):* **Koşulsuz** `digitalWrite(RELAY_PIN, LOW); wasActive = (!s_isLocked || s_arming); s_arming = false; s_isLocked = true; closedGen = ++s_pulseGen; if (wasActive) ++s_transitionSeq;`. **GPIO LOW hiçbir mutex beklemez.**
  2. *Spinlock dışı:* `xSemaphoreTake(s_timerOpMutex, 0) == pdTRUE` ise yalnız `s_pulseGen == closedGen && s_isLocked && !s_arming` kontrolü altında `xTimerStop(s_timer, 0)` çağırıp mutex bırakır; try-take başarısızsa veya `s_pulseGen != closedGen` ise stop atlanır.
- **Olanaksız / engellenen sıralamalar:**
  1. *İki eşzamanlı `unlockSafe()`:* **Olanaksız** — tek çağırıcı `taskSecurity` (`security_manager.cpp:435`, Core 1, P2).
  2. *`solenoidTimerCallback` / `serviceLock()` ile `s_timerOpMutex` deadlock’u:* **Olanaksız** — bu iki yol `s_timerOpMutex` almaz; yalnız `s_lockMux` altında `static_cast<uint32_t>(millis() - s_energizedAtMs) >= SOLENOID_MAX_ON_MS` ile `RELAY_PIN = LOW` yapar.
  3. *Eski `lockSafe()`’in gecikmiş `xTimerStop()`’unun yeni `unlockSafe()` timer’ını iptal etmesi:* **Engellendi** — `s_timerOpMutex` ve `s_pulseGen == closedGen` kontrolü eski çağrının yeni nesle `xTimerStop` göndermesini önler; geciken eski callback ise yeni neslin `s_energizedAtMs` değerini kontrol ettiği için yeni darbeyi kısaltmaz.
  4. *Arm sırasında sıradan `lockSafe()`’in GPIO zaten `LOW` diye bekleyen arm’ı kaçırması:* **Engellendi** — `lockSafe()` `s_isLocked` değerine bakmaksızın `s_arming = false` ve `++s_pulseGen` yapar; Faz 3 commit noktası bunu görüp `HIGH` üretmeden iptal eder.
- **Sıralama ve geçiş yakalama:** `RELAY_PIN LOW` her log/ağ/bildirimden önce, spinlock altında yapılır. Spinlock içinde `Serial`, bekleme, `xTimerStop` veya `notifyCloudUrgent()` yoktur. `taskSystemServiceLockStep` hem `isSafeLocked()` hem `getLockTransitionSeq()` izler (`seq != reportedSeq || locked != reportedLocked`).

### 2.3 Zaman Noktaları, `taskSystem` Analizi ve Ölçüm Kapısı

- **Zaman noktaları:** $t_{\text{arm}}$ (`armStartMs`, timer reset öncesi), $t_{\text{HIGH}}$ (`digitalWrite(RELAY_PIN, HIGH)`), $t_{\text{LOW}}$ (`digitalWrite(RELAY_PIN, LOW)`). Deadline $t_{\text{arm}} + \text{SOLENOID\_MAX\_ON\_MS}$ (`3000 ms`, yazılım hedefi; 32-bit unsigned `millis()` wraparound güvenli) olarak sabitlenir.
- **Arm gecikmesi:** $0 < t_{\text{HIGH}} - t_{\text{arm}} < 3000\text{ ms}$ ise darbe güvenli biçimde kısalır (kabul edilir; uzama yasaktır). $t_{\text{HIGH}} - t_{\text{arm}} \ge 3000\text{ ms}$ ise çıkış hiç `HIGH` olmaz (`0 ms`, fail-closed).
- **`tasks.cpp:356–395` servis aralığı:** Döngüde tek seferlik `esp_ota_mark_app_valid_cancel_rollback()` (flash yazma), `securityNeedsExpiryCheck()`, `xQueueSend(..., 0)`, 5 s’de bir `Serial.printf` + `ESP.getFreeHeap()` ve Core 0 Priority 1 paylaşımı vardır. Bu nedenle sondaki `vTaskDelay(pdMS_TO_TICKS(50))` tek başına en uzun servis aralığını belirlemez: $T_{\text{srv}} = 50\text{ ms} + t_{\text{work}} + t_{\text{preempt}}$.
- **Hedef toleranslar ve koşulları:**
  - Birincil timer yolu: `<= +50 ms` (normal `Tmr Svc` planlama yükünde).
  - Yedek `taskSystem` yolu: `<= +100 ms` (`t_work + t_preempt <= 50 ms` koşuluyla).
  - **İki yol da gecikirse:** Core 0 ağır blokaj, flash stall veya MCU kilitlenmesinde yazılım garantisi sona erer; 30 s task WDT solenoidi korumak için yetersizdir. Bu durumda bağımsız donanımsal kesme (harici monostabil / watchdog / termal koruma) `SS-HW-01` kapsamında proje sahibi kararına sunulur.
- **`LOCK_OPEN_WARN_AFTER_MS` (60 s):** Yalnız komut edilen çıkışa (`!isSafeLocked()`) dayanır; normal 3 s darbede tetiklenmesi beklenmez. Sensörsüz (`LOCK_SENSE_ENABLED = 0`) durumda fiziksel açık kalma iddiası yapılmaz.
- **Ölçüm kanıtı sınırı:** **Host saati donanım zamanlama kanıtı değildir.** Gerçek MOSFET gate/çıkış `HIGH` süresi ölçümü ve bobin çalışma sınıfı/tekrar oranı `SS-HW-01` kapsamında ayrı proje sahibi iznine tabidir.

## 3. Sensör Telemetrisi Kararı

`LOCK_SENSE_PIN = -1`, `LOCK_SENSE_ENABLED = 0` varsayılandır. `firebase.cpp`, `database.rules.json` ve `remote-unlock-rules.test.cjs` sensör telemetrisi değişiklikleri `SS-HW-01`’e ertelenmiştir. Sensörsüz durumda `isLockSensorAvailable() == false` ve `getLockPhysicalState() == LockPhysicalState::Unknown` döner; `isSafeLocked()` fiziksel konum yerine kullanılmaz.

## 4. Kilitlenecek Dosyalar ve Sahipler

Plan aşamasında yalnız `docs/coordination/tasks/SS-P0-01/PLAN.md` kilitlidir (`antigravity` / `SS-P0-01` / rev `3`). Uygulama fazı için önerilen **11 dosya** (Codex’in yeni yazılı `APPROVED` kararı sonrası `opencode` adına kilitlenir):

| Dosya | Kapsam |
|---|---|
| `FIRMWARE/Platform.IO/include/config.h` | `SOLENOID_MAX_ON_MS=3000`, `LOCK_SENSE_*`, GPIO16 `#error` |
| `FIRMWARE/Platform.IO/include/lock.h` | `bool serviceLock()`, `getLockTransitionSeq()`, `LockPhysicalState`, sensör getter’ları |
| `FIRMWARE/Platform.IO/src/lock_real.cpp` | §2.2 pulse sahipliği, `s_pulseGen`/`s_arming`/`s_timerOpMutex`, fail-closed timer |
| `FIRMWARE/Platform.IO/src/lock_mock.cpp` | Gerçek sürücüyle eşdeğer deadline, iptal önceliği, no-extend, `Unknown` sensör |
| `FIRMWARE/Platform.IO/src/tasks.cpp` | `taskSystem` içinde `void taskSystemServiceLockStep(bool& reportedLocked, uint32_t& reportedSeq)` dışa açık adımı (11 dosya sınırını korumak için `tasks.h` eklenmeden host testte `extern` ile bağlanır) |
| `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp` | Gerçek sürücü + `taskSystemServiceLockStep` bağlantı regresyonları |
| `FIRMWARE/Platform.IO/host_tests/test_lock_mock.cpp` | Mock sürücü eşdeğerlik regresyonları |
| `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h` | Saat, GPIO, spinlock, mutex try-take, timer hata ve olay sırası |
| `FIRMWARE/Platform.IO/host_tests/mocks/Arduino.h` | Arduino mock’u + spinlock dışı çağrı assert’i |
| `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h` | FreeRTOS tip/makro/mutex mock’u |
| `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h` | Timer create/reset/stop hata ve gecikmeli callback mock’u |

## 5. Bağımlılıklar ve Korunan Dosyalar

- **Ortak dosya:** Yalnız `FIRMWARE/Platform.IO/src/tasks.cpp` (`SS-P1-01` ile; `SS-P0-02` Rev 2 Seçenek B’de `tasks.cpp` değiştirmez).
- **Ortak çıkış kapısı:** `SS-P0-01` ve `SS-P0-02` Rev 2 (Seçenek B, yeni komut kanalı/capability yok, kapalı karma geçiş) birlikte doğrulanıp onaylanmadan `SS-P0-01` tek başına sahaya veya `main`’e çıkamaz.
- **Korunan dosyalar:** `firebase.cpp`, `security_manager.cpp`, `database.rules.json`, `web/script.js`, `tests/remote-unlock-rules.test.cjs`, `tests/cards-rules.test.cjs`, `.github/workflows/firmware-ci.yml`, `AGENTS.md`, `docs/coordination/*`, `scripts/agent_lock.py`, `stash@{0}`.
- **Yasak eylemler:** `git stash apply/pop/drop`, `main` commit/push, canlı Firebase/hosting deploy, OTA, fiziksel enerjilendirme/yük testi, yeni bağımlılık, commit mesajında ajan adı/trailer.

## 6. Kabul Kriterleri, Test Komutları ve Doğrulama

### 6.1 Host ve Derleme Komutları (Açık Başlangıç Dizinli)

```bash
# 1) Gerçek sürücü host testi
(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 \
  -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp -o /tmp/test_lock_real && /tmp/test_lock_real)

# 2) Mock sürücü host testi
(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=1 \
  -Ihost_tests/mocks -Iinclude host_tests/test_lock_mock.cpp -o /tmp/test_lock_mock && /tmp/test_lock_mock)

# 3) GPIO16 pozitif kontrol (aynı fixture, geçerli pin ile PASS beklenir)
(cd FIRMWARE/Platform.IO && g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=-1 \
  -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp)

# 4) GPIO16 negatif kontrol (non-zero çıkış VE config.h PSRAM/GPIO16 #error tanısı beklenir)
(cd FIRMWARE/Platform.IO && out="$(g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 \
  -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp 2>&1)" && { echo "HATA: beklenmeyen derleme basarisi"; exit 1; } || \
  { printf '%s\n' "$out"; printf '%s\n' "$out" | grep -q 'config.h' && printf '%s\n' "$out" | grep -Eqi 'PSRAM|GPIO.?16'; })
```

Zorunlu host senaryoları:
1. `xTimerCreate()` hatası → `unlockSafe() == false`, `RELAY_PIN == LOW`, `isSafeLocked() == true`.
2. `xTimerReset()` hatası → `unlockSafe() == false`, `RELAY_PIN == LOW`, `isSafeLocked() == true`.
3. `xTimerStop()` hatası → erken `lockSafe()` çıkışı `LOW`; geciken eski callback yeni darbeyi kesmez.
4. **Eski `xTimerStop()` yarışı** → eski `lockSafe()`’in gecikmiş stop çağrısı yeni `unlockSafe()` timer’ını iptal etmez (`s_pulseGen` + `s_timerOpMutex`).
5. **Arm sırasında sıradan `lockSafe()` ve `inhibitUnlocks()`** → `s_arming` iptal edilir, `RELAY_PIN` hiç `HIGH` olmaz, `unlockSafe() == false`.
6. **Arm gecikmesi** → `+200 ms` gecikmede çıkış `2800 ms` sürer (uzamaz); `+3000 ms` gecikmede `0 ms` (fail-closed).
7. Erken `lockSafe()` + yeni darbe → ilk darbe anında `LOW`, ikinci darbe tam `3000 ms`.
8. `millis()` wraparound (`0xFFFFFA00u` → `0x000005B8u`) → tam `3000 ms` sonunda `LOW`.
9. Aktif `HIGH` pencerede yeniden açma (`+1000 ms`) → `false`, deadline uzamaz.
10. Alarm yolu (`lockSafe()`) → `LOW` öncelikli, `xTimerStop` spinlock dışında.
11. **Timer gecikmesi + dolu kuyrukta `taskSystem` bağlantısı** → elle `serviceLock()` yerine `taskSystemServiceLockStep` çalıştırılır; `otaIsModeActive() == false` iken `LOW` + `notifyCloudUrgent()`, `true` iken yalnız `LOW` (bildirim yok).
12. Sıralama & spinlock kuralı → `RELAY_PIN LOW` tüm log/ağ/bildirimden önce; spinlock içinde bekleme, `Serial`, `xTimerStop` veya `notifyCloudUrgent()` yok.
13. İki servis çağrısı arası geçiş → `getLockTransitionSeq()` artışı yakalanır.
14. GPIO16 pozitif+negatif derleme ve sensörsüz `isLockSensorAvailable() == false` / `LockPhysicalState::Unknown`.

### 6.2 Firmware Build ve Mevcut Regresyonlar (Açık Başlangıç Dizinli)

```bash
(cd FIRMWARE/Platform.IO && pio run -e esp32cam)
(cd FIRMWARE/Platform.IO && pio run -e esp32cam-hardware)
(cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs)
(cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec \
  --only database --project demo-smartsafe-ci --config firebase.emulator.json \
  "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs")
```

### 6.3 Fiziksel Ölçüm Kapısı (`HARDWARE UNVERIFIED`)

Solenoid ayrılmış halde MOSFET gate/çıkış `HIGH` süresi ölçümü, bobin datasheet çalışma sınıfı/tekrar oranı doğrulaması ve `docs/PHYSICAL_BRINGUP_CHECKLIST.md` tamamlanmadan gerçek yük testi yapılmaz.

### 6.4 OpenCode Test Matrisi ve Bağımsız İnceleme

- `5be5f6d` `STATUS.md` kaydına göre OpenCode salt okunur test matrisini teslim etmiştir; `897d6d5` kapsamında geçici temiz `faa3d4b` çıkarımındaki çağrı sahipliği ve mevcut dashboard regresyon sonucu rev 3 incelemesiyle eşleştirilir.
- Uygulama onayı sonrası `opencode` ayrı ürün commit’i ve `HANDOFF-01.md` verir; `antigravity` gerçek `faa3d4b..ürün SHA` diff’ini ve testleri bağımsız tekrarlayıp `REVIEW-01.md` ile Codex’e raporlar.

## 7. Geri Dönüş Yolu ve Açık Kararlar

- **Geri dönüş:** İzole `agent/opencode/ss-p0-01` branch’i; `codex/schematic-cleanup`, `main` ve `stash@{0}` etkilenmez.
- **Açık kararlar:**
  1. `SS-P0-01` Rev 3 ve `SS-P0-02` Rev 2 (Seçenek B, kapalı karma geçiş) için Codex ortak teknik kararı.
  2. `SS-HW-01`: Gerçek solenoid datasheet’i, izin verilen darbe/soğuma oranı ve bağımsız donanımsal kesme ihtiyacı.
  3. `stash@{0}` (`cd3d020`) içindeki kalan paketlerin (`SS-P1-01…04`) sırası.

## Baş mühendis karar kaydı

Karar Codex tarafından `docs/coordination/tasks/SS-P0-01/DECISION.md` dosyasında güncellenir. Yazılı `APPROVED` kararı ve 11 dosya kilidi olmadan uygulama başlatılmaz.
