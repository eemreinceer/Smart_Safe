# Görev planı · SS-P0-01 (Rev 2)

- **Görev kimliği ve amaç:** `SS-P0-01` — Bağımsız solenoid süre sınırı (`SOLENOID_MAX_ON_MS`), fail-closed timer davranışı, geçiş sırası/bildirim güvenliği ve GPIO16/PSRAM CS# koruması.
- **Öncelik ve revizyon:** `P0` — rev `2`
- **Önceki plan SHA’sı ve değişen maddeler:** Rev 1 SHA `55ff87e99a18c6842e46403ec035349f22ef88e2` (`CHANGES_REQUESTED`, Codex `DECISION.md` @ `2a79c60ea9b5d394cc48628577d1e367fa1f252a`). Rev 2 değişiklikleri:
  1. `COORD-5` protokolü (`2a79c60ea9b5d394cc48628577d1e367fa1f252a`) ve `eemreinceer` Git kimliği kurallarına uyum.
  2. `cd3d020441461cf6e29a9d09d912e895785031c9` stash envanterindeki **22 M + 25 A** dosyanın tamamı için salt okunur koru/uyarla/ertele/taşıma tablosu.
  3. Zaman kaynağı, primary timer + `taskSystem` yedek yolu, dispatch gecikme/ölçüm toleransı, spinlock dışı sıralama, `getLockTransitionSeq()` ile iki servis çağrısı arası geçiş yakalama ve donanımsal kesme gereksinimi.
  4. Gerçek (`test_lock_real.cpp`) ve mock (`test_lock_mock.cpp`) sürücülere ayrı test komutları ve genişletilmiş hata/gecikme/wraparound senaryoları.
  5. Sensör telemetrisinin (`firebase.cpp`, `database.rules.json`, `remote-unlock-rules.test.cjs`) bu paketten ayrılıp `SS-HW-01` / ayrı takip işine ertelenmesi (ortak dosya çakışmasını sıfırlamak için).
  6. `SS-P0-02` sözleşmesiyle birlikte çıkış kapısının bağlanması.
- **Protokol SHA’sı:** `2a79c60ea9b5d394cc48628577d1e367fa1f252a` (`origin/codex/agent-governance`, `COORD-5`)
- **Ürün taban SHA’sı ve ilgili proje sahibi kararları:** `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` (`codex/schematic-cleanup`). Proje sahibinin 22 Aralık 2026 çoklu ajan kararı geçerlidir. Fiziksel çıkış ölçümü ve yük testi için ayrı proje sahibi izni gerekir.
- **Durum:** `IN_REVIEW`
- **Gönderen, Antigravity sorumlusu (bağımsız reviewer) ve önerilen uygulama ajanı:**
  - Gönderen: `antigravity`
  - Antigravity sorumlusu ve bağımsız reviewer: `antigravity`
  - Önerilen uygulama ajanı: `opencode`
- **Kaynak branch/HEAD, başlangıç diff’i, atanan ajanın branch/worktree/uzak ref’i:**
  - Plan branch / worktree / uzak ref: `agent/antigravity/ss-p0-01`, `/home/pipe/Desktop/Smart_Safe-antigravity-p0-01`, `origin/agent/antigravity/ss-p0-01`
  - Uygulama tabanı: temiz `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` (eski `9e1a3ce` ve `stash@{0}` kullanılmaz; `git stash apply/pop/drop` yasaktır)
  - Atanacak uygulama branch / worktree / uzak ref: `agent/opencode/ss-p0-01`, `/home/pipe/Desktop/Smart_Safe-opencode-p0-01`, `origin/agent/opencode/ss-p0-01`
  - Kilit aracı notu: Ürün tabanında `scripts/agent_lock.py` bulunmadığından `opencode`, ürün worktree kökünden `/home/pipe/Desktop/Smart_Safe-governance/scripts/agent_lock.py` mutlak yolunu kullanır; script ürün branch’ine kopyalanmaz.

## 1. `cd3d020` (22 M + 25 A) Salt Okunur Envanteri ve Sahiplik Tablosu

Referans stash `cd3d020441461cf6e29a9d09d912e895785031c9` (parent `9e1a3ce`, untracked tree `14f9ffd`) salt okunur incelendi. **Hiçbir stash uygulanmayacak, silinmeyecek veya taşınmayacaktır.** `SS-P0-01` için yalnız ilgili seçici fikir/düzeltmeler `git show` ile referans alınarak temiz `faa3d4b` tabanında yeniden uygulanır.

### 1.1 Değişen İzlenen Dosyalar (22 M)

| # | Dosya | Önceki durum / kaynak | `SS-P0-01` kararı | Gerekçe / devir |
|---|---|---|---|---|
| 1 | `FIRMWARE/Platform.IO/include/config.h` | Önceki yerel WIP (`SOLENOID_MAX_ON_MS`, `LOCK_SENSE_*`, `DF_RX`) | **UYARLA** | Yalnız `SOLENOID_MAX_ON_MS`, `LOCK_SENSE_PIN=-1`, `LOCK_SENSE_ENABLED=0`, `LOCK_SENSE_ACTIVE_LOW=1`, GPIO16 `#error` alınır; `DF_RX` değişikliği bu pakete alınmaz (`SS-P1-04`/ayrı iş). |
| 2 | `FIRMWARE/Platform.IO/include/lock.h` | Önceki yerel WIP (`bool serviceLock()`, sensör API) | **UYARLA** | `bool serviceLock()`, `uint32_t getLockTransitionSeq()`, `enum class LockPhysicalState { Unknown, Closed, Open }`, `isLockSensorAvailable()`, `getLockPhysicalState()` sözleşmesi eklenir. |
| 3 | `FIRMWARE/Platform.IO/src/lock_real.cpp` | Önceki yerel WIP (timer + `serviceLock` + `xTimerStop`) | **UYARLA** | `faa3d4b` satır 20–47’de otomatik kesme yok. Stash’teki temiz çekirdek (`deenergize()`, `xTimerReset` 5 tick, spinlock dışı `xTimerStop`, `OUTPUT` pin üzerinde `digitalRead` yok) `s_transitionSeq++` ve iptal hatası kontrolüyle uyarlanır. |
| 4 | `FIRMWARE/Platform.IO/src/lock_mock.cpp` | Önceki yerel WIP (deadline + `serviceLock`) | **UYARLA** | Gerçek sürücüyle eşdeğer deadline, no-extend, `s_transitionSeq++`, `inhibitUnlocks()` ve `LockPhysicalState::Unknown` eklenir. |
| 5 | `FIRMWARE/Platform.IO/src/tasks.cpp` | Önceki yerel WIP (`taskSystem`, `taskCloud`, `taskAudit`, `taskWifi`) | **UYARLA (kısmi)** | Yalnız `taskSystem` içindeki `serviceLock()` + `reportedLocked`/`reportedSeq` geçiş bildirimi alınır. `taskCloud`, `taskAudit`, `taskWifi` değişiklikleri `SS-P1-01`/`SS-P1-04` için ertelenir. |
| 6 | `FIRMWARE/Platform.IO/include/security_manager.h` | Önceki yerel WIP (`bool securityProcessAudit()`) | **ERTELE** | `SS-P1-01` (audit/cloud bildirimi). |
| 7 | `FIRMWARE/Platform.IO/src/security_manager.cpp` | Önceki yerel WIP (`getCurrentTimestamp`, `s_auditInFlight`, `bool securityProcessAudit()`) | **ERTELE** | `SS-P0-02` (remote komut niyeti) ve `SS-P1-01`/`SS-P1-04`. |
| 8 | `FIRMWARE/Platform.IO/include/systemstate.h` | Önceki yerel WIP (`STATE_SCAN` kaldırılması) | **ERTELE** | Ürün temizliği; `SS-P0-01` kapsamı dışı. |
| 9 | `FIRMWARE/Platform.IO/src/systemstate.cpp` | Önceki yerel WIP (`STATE_SCAN` kaldırılması) | **ERTELE** | Ürün temizliği; `SS-P0-01` kapsamı dışı. |
| 10 | `FIRMWARE/Platform.IO/include/wifi_manager.h` | Önceki yerel WIP (async NTP API) | **ERTELE** | `SS-P1-04`. |
| 11 | `FIRMWARE/Platform.IO/src/wifi_manager.cpp` | Önceki yerel WIP (async NTP, reconnect, wraparound) | **ERTELE** | `SS-P1-04`. |
| 12 | `FIRMWARE/Platform.IO/src/alarm_real.cpp` | Önceki yerel WIP (opsiyonel `DF_RX`) | **ERTELE** | `SS-P0-01` kapsamı dışı (`M8`). |
| 13 | `FIRMWARE/Platform.IO/src/camera_real.cpp` | Önceki yerel WIP (PSRAM 40 KB heap eşiği) | **ERTELE** | `SS-P0-01` kapsamı dışı (`M4`). |
| 14 | `FIRMWARE/Platform.IO/src/cards.cpp` | Önceki yerel WIP (`ownerProvisioned()`) | **ERTELE** | `SS-P1-04`. |
| 15 | `FIRMWARE/Platform.IO/src/firebase.cpp` | Önceki yerel WIP (`RestLock`, sensör telemetrisi, `ntpIsSynced`) | **ERTELE** | `SS-P0-02` / `SS-P1-01` / `SS-P1-04` ve sensör telemetrisi için ayrı takip (`SS-HW-01`). `SS-P0-01`’de dokunulmaz. |
| 16 | `FIRMWARE/Platform.IO/src/main.cpp` | Önceki yerel WIP (`ownerProvisioned()` uyarısı) | **ERTELE** | `SS-P1-04`. |
| 17 | `FIRMWARE/Platform.IO/src/ota.cpp` | Önceki yerel WIP (`otaProvisioned()`) | **ERTELE** | `SS-P1-04`. |
| 18 | `FIRMWARE/Platform.IO/wokwi_test.sh` | Önceki yerel WIP (`chmod +x`) | **ERTELE** | `SS-P1-03` (CI). |
| 19 | `FIRMWARE/WEB/akilli-kasa-dashboard/database.rules.json` | Önceki yerel WIP (sensör alanları + `learned` yarışı) | **ERTELE** | Sensör telemetrisi `SS-HW-01`’e, `learned` `SS-P1-02`’ye, `/control/lock` `SS-P0-02`’ye aittir. |
| 20 | `FIRMWARE/WEB/akilli-kasa-dashboard/tests/cards-rules.test.cjs` | Önceki yerel WIP (dinamik port + learn yarışı) | **ERTELE** | `SS-P1-02`. |
| 21 | `FIRMWARE/WEB/akilli-kasa-dashboard/tests/remote-unlock-rules.test.cjs` | Önceki yerel WIP (dinamik port + sensör testleri) | **ERTELE** | `SS-P0-02` / `SS-HW-01` (mevcut `faa3d4b` testi port `19011` ile korunur). |
| 22 | `FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js` | Önceki yerel WIP (`learnedRef.remove()` kaldırma) | **ERTELE** | `SS-P0-02` / `SS-P1-02`. |

### 1.2 Eklenen İzlenmeyen Dosyalar (25 A)

| # | Dosya | Önceki durum / kaynak | `SS-P0-01` kararı | Gerekçe / devir |
|---|---|---|---|---|
| 1 | `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h` | Önceki yerel WIP | **UYARLA** | `g_inCriticalSection`, timer stop failure (`g_failTimerStop`), queue/log/notify sırası event kaydı eklenir. |
| 2 | `FIRMWARE/Platform.IO/host_tests/mocks/Arduino.h` | Önceki yerel WIP | **UYARLA** | `digitalWrite` / `Serial` çağrı sırası kaydı ve spinlock içinde `Serial`/wait yasağı assert’i eklenir. |
| 3 | `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h` | Önceki yerel WIP | **KORU/UYARLA** | Host derleme için minimum tip/makro mock’u. |
| 4 | `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h` | Önceki yerel WIP | **UYARLA** | `g_failTimerStop`, `xTimerStop` çağrı sayacı ve gecikmiş/eski callback simülasyonu eklenir. |
| 5 | `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp` | Önceki yerel WIP | **UYARLA** | Karar dosyasındaki tüm gerçek sürücü senaryoları eklenir. |
| 6 | `FIRMWARE/Platform.IO/host_tests/mocks/WiFi.h` | Önceki yerel WIP | **ERTELE** | `SS-P1-04` (`test_wifi_ntp.cpp` için). |
| 7 | `FIRMWARE/Platform.IO/host_tests/mocks/esp_sntp.h` | Önceki yerel WIP | **ERTELE** | `SS-P1-04`. |
| 8 | `FIRMWARE/Platform.IO/host_tests/mocks/esp_task_wdt.h` | Önceki yerel WIP | **ERTELE** | `SS-P1-04`. |
| 9 | `FIRMWARE/Platform.IO/host_tests/test_wifi_ntp.cpp` | Önceki yerel WIP | **ERTELE** | `SS-P1-04`. |
| 10 | `FIRMWARE/Platform.IO/host_tests/test_provisioning.cpp` | Önceki yerel WIP | **ERTELE** | `SS-P1-04`. |
| 11 | `FIRMWARE/Platform.IO/include/provisioning.h` | Önceki yerel WIP | **ERTELE** | `SS-P1-04`. |
| 12 | `FIRMWARE/Platform.IO/src/provisioning.cpp` | Önceki yerel WIP | **ERTELE** | `SS-P1-04`. |
| 13 | `HANDOFF_IMPLEMENTATION_PLAN.md` | Önceki yerel belge (eski port `9000` taslağı) | **TAŞIMA** | Ürün dışı / geçersiz eski taslak; stash’te korunur. |
| 14 | `HANDOFF_SECURITY_AUDIT.md` | Önceki yerel belge | **TAŞIMA** | Ürün dışı; stash’te korunur. |
| 15 | `HANDOFF_SECURITY_AUDIT_VERIFIED.md` | Önceki yerel belge | **TAŞIMA** | Ürün dışı; stash’te korunur. |
| 16 | `HANDOFF_SECURITY_REVIEW_FOLLOWUP.md` | Önceki yerel belge | **TAŞIMA** | Ürün dışı; stash’te korunur. |
| 17 | `AGENTS.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası (`codex/agent-governance` tek kaynak); ürün branch’ine girmez. |
| 18 | `docs/coordination/ANTIGRAVITY_HANDOFF.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 19 | `docs/coordination/ARCHITECTURE.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 20 | `docs/coordination/PROTOCOL.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 21 | `docs/coordination/STATUS.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 22 | `docs/coordination/tasks/README.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 23 | `docs/coordination/templates/HANDOFF.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 24 | `docs/coordination/templates/PLAN.md` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon dosyası. |
| 25 | `scripts/agent_lock.py` | Eski COORD-2 taslağı | **TAŞIMA** | Koordinasyon aracı; mutlak yoldan çalıştırılır. |

**Sahibin devir notu:** `cd3d020` önceki durdurulmuş `opencode`/yerel çalışma snapshot’ıdır; aktif yazıcı süreç bulunmamaktadır ve `stash@{0}` proje sahibinin yeni kararına kadar dokunulmadan saklanır.

## 2. Çıkış Süresi Mimarisi, Tolerans ve Fiziksel Sınır

- **Taban durumu:** `faa3d4b` `FIRMWARE/Platform.IO/src/lock_real.cpp:20-47` içinde `unlockSafe()` çıkışı `HIGH` yaptıktan sonra otomatik kesme yoktur; `serviceLock()` boştur.
- **Yazılım hedefi:** `SOLENOID_MAX_ON_MS = 3000` (ms). Bu değer yalnızca **yazılım üst hedefidir**; gerçek solenoid bobininin izin verilen darbe süresi/soğuma oranı henüz datasheet ve fiziksel ölçümle doğrulanmamıştır (`SS-HW-01`).
- **Zaman kaynağı:** 32-bit monotonik `millis()` (unsigned çıkarma `static_cast<uint32_t>(millis()) - s_energizedAtMs >= SOLENOID_MAX_ON_MS`, `49.7` gün wraparound güvenli).
- **Kesme katmanları ve öncelik:**
  1. Birincil yol: FreeRTOS one-shot timer (`xTimerCreate("solenoid", pdMS_TO_TICKS(SOLENOID_MAX_ON_MS) + 1, pdFALSE, nullptr, solenoidTimerCallback)`). Timer callback yalnız `serviceLock()` çağırır; `Serial.println`, ağ, bekleme veya `notifyCloudUrgent()` içermez.
  2. İkincil yedek yol: `taskSystem` (50 ms periyot) içinden `serviceLock()` çağrısı. `taskSecurity` kuyruğu, kamera, audit veya Firebase tıkalı olsa bile `taskSystem` bağımsız çalışır.
  3. **Sıralama zorunluluğu:** `deenergize()` (`digitalWrite(RELAY_PIN, LOW)`, `s_isLocked = true`, `++s_transitionSeq`) spinlock (`s_lockMux`) altında ilk işlem olarak tamamlanır. `xTimerStop()`, `Serial` logu ve `notifyCloudUrgent()` her zaman spinlock **dışında** ve `LOW` geçişinden **sonra** yürür.
  4. **İki servis çağrısı arası geçiş yakalama:** `taskSystem`, hem `isSafeLocked()` hem `getLockTransitionSeq()` değerlerini saklar; `seq != reportedSeq || locked != reportedLocked` koşulu true ise (iki 50 ms adımı arasında darbe bitip yeniden açılmış olsa bile) `notifyCloudUrgent()` tetiklenir.
- **Dispatch gecikmesi ve ölçüm toleransı:**
  - Normal birincil yol (timer): `3000 ms .. 3050 ms` (hedef `<= +50 ms`).
  - Timer gecikmesi / `Tmr Svc` meşguliyetinde yedek yol (`taskSystem` 50 ms): `3000 ms .. 3100 ms` (hedef `<= +100 ms`).
  - `xTimerCreate()` veya `xTimerReset(..., pdMS_TO_TICKS(5))` başarısızsa çıkış hiç `HIGH` yapılmaz (`0 ms`, fail-closed).
  - `xTimerStop()` (erken kilitleme/iptal) başarısızsa çıkış yine `LOW`’dur; gecikmiş eski timer callback’i yeni bir darbenin `s_energizedAtMs` süresini kontrol ettiği için yeni darbeyi kısaltamaz.
- **Fiziksel garanti sınırı ve donanım seçeneği (`SS-HW-01`):**
  - Timer ve `taskSystem` aynı ESP32 MCU üzerinde koşar; MCU kilitlenmesi, brownout veya MOSFET kısa devresi durumunda yazılım tek başına garantili fiziksel kesme sağlayamaz.
  - Solenoid datasheet’inde sürekli çalışma (%100 ED) doğrulanmazsa, izin verilen darbe süresi + tekrar/soğuma oranı ve gerekirse bağımsız donanımsal kesme (harici monostabil / donanımsal watchdog / termal sigorta) seçeneği proje sahibinin kararına sunulacaktır.

## 3. Sensör Telemetrisi Kapsam Kararı

`LOCK_SENSE_PIN = -1` ve `LOCK_SENSE_ENABLED = 0` varsayılanıyla donanımda sürgü sensörü yoktur. `firebase.cpp`, `database.rules.json` ve `remote-unlock-rules.test.cjs` üzerinde sensör telemetrisi değişikliği bu paketten **ertelenmiştir** (`SS-HW-01` / ayrı takip işi). Gerekçe:
- `SS-P0-01`’i yalnızca aktüatör güvenliği + GPIO16/PSRAM korumasına daraltır.
- `firebase.cpp`, `database.rules.json` ve `remote-unlock-rules.test.cjs` dosyalarında `SS-P0-02`, `SS-P1-01` ve `SS-P1-02` ile çakışmayı sıfırlar.
- Yerel API sensör yokken `isLockSensorAvailable() == false` ve `getLockPhysicalState() == LockPhysicalState::Unknown` döner; komut edilen `isSafeLocked()` değeri fiziksel konum yerine kullanılmaz.

## 4. Kilitlenecek Repo-Relative Dosyalar ve Sahipler

Plan aşamasında yalnızca `docs/coordination/tasks/SS-P0-01/PLAN.md` kilitlidir (`antigravity` / `SS-P0-01` / rev `2`). Codex’in `APPROVED` kararından sonra aşağıdaki **11 dosya** `opencode` / `SS-P0-01` / rev `2` adına tek komutta kilitlenir:

| Dosya | Sahip | Kapsam |
|---|---|---|
| `FIRMWARE/Platform.IO/include/config.h` | `opencode` | `SOLENOID_MAX_ON_MS=3000`, `LOCK_SENSE_PIN=-1`, `LOCK_SENSE_ENABLED=0`, `LOCK_SENSE_ACTIVE_LOW=1`, GPIO16 `#error` |
| `FIRMWARE/Platform.IO/include/lock.h` | `opencode` | `bool serviceLock()`, `uint32_t getLockTransitionSeq()`, `LockPhysicalState`, `isLockSensorAvailable()`, `getLockPhysicalState()` |
| `FIRMWARE/Platform.IO/src/lock_real.cpp` | `opencode` | Fail-closed timer, wraparound-safe `serviceLock()`, `s_transitionSeq`, spinlock dışı `xTimerStop()`, opt-in sensör |
| `FIRMWARE/Platform.IO/src/lock_mock.cpp` | `opencode` | Gerçek sürücüyle eşdeğer deadline, no-extend, `s_transitionSeq`, `inhibitUnlocks()`, `Unknown` sensör durumu |
| `FIRMWARE/Platform.IO/src/tasks.cpp` | `opencode` | Yalnız `taskSystem` içinde `serviceLock()`, `reportedLocked` ve `reportedSeq` ile `notifyCloudUrgent()` |
| `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp` | `opencode` | Gerçek sürücü host regresyonları |
| `FIRMWARE/Platform.IO/host_tests/test_lock_mock.cpp` | `opencode` | Mock sürücü eşdeğerlik host regresyonları |
| `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h` | `opencode` | Saat, GPIO, spinlock, timer hata ve olay sırası mock durumu |
| `FIRMWARE/Platform.IO/host_tests/mocks/Arduino.h` | `opencode` | Arduino mock’u + spinlock dışı `Serial`/wait assert |
| `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h` | `opencode` | FreeRTOS tip/makro mock’u |
| `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h` | `opencode` | Timer create/reset/stop hata ve gecikmeli callback mock’u |

## 5. Bağımlılıklar, Korunan Dosyalar ve Çakışmalar

- **Ortak dosya:** Yalnız `FIRMWARE/Platform.IO/src/tasks.cpp` (`SS-P0-02` ve `SS-P1-01` ile). `SS-P0-01` kabul edilip kilitler Codex kararıyla kapatılmadan `tasks.cpp` devredilmez.
- **Birlikte çıkış kapısı (`DECISION.md` Madde 4):** `SS-P0-01` ve `SS-P0-02` sözleşmeleri birlikte doğrulanmadan `SS-P0-01` tek başına sahaya veya `main`’e çıkarılmaz.
- **Korunan dosyalar ve arayüzler (bu görevde değiştirilmez):** `firebase.cpp`, `security_manager.cpp`, `database.rules.json`, `web/script.js`, `tests/remote-unlock-rules.test.cjs`, `tests/cards-rules.test.cjs`, `.github/workflows/firmware-ci.yml`, `AGENTS.md`, `docs/coordination/*`, `scripts/agent_lock.py`, `stash@{0}`.
- **İzinli eylemler:** Onay sonrası `agent/opencode/ss-p0-01` üzerinde yalnız yukarıdaki 11 dosya için düzenleme, test, commit ve push (`eemreinceer` kimliğiyle).
- **Yasak eylemler:** `git stash apply/pop/drop`, `main` commit/push, canlı Firebase deploy, OTA, fiziksel enerjilendirme/yük testi, kapsam dışı refactor, yeni bağımlılık/lockfile, commit mesajında ajan adı/trailer.

## 6. Kabul Kriterleri, Test Komutları ve Teslimat Formatı

### 6.1 Host Regresyonları (Ayrı Gerçek ve Mock Komutları)
Çalışma dizini: `FIRMWARE/Platform.IO`

```bash
# 1) Gerçek sürücü host testi
g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=0 \
  -Ihost_tests/mocks -Iinclude \
  host_tests/test_lock_real.cpp -o /tmp/test_lock_real && /tmp/test_lock_real

# 2) Mock sürücü host testi
g++ -std=c++17 -Wall -Wextra -Werror -DSIMULATION_MODE=1 \
  -Ihost_tests/mocks -Iinclude \
  host_tests/test_lock_mock.cpp -o /tmp/test_lock_mock && /tmp/test_lock_mock

# 3) GPIO16/PSRAM negatif derleme testi (FAIL / #error beklenir)
! g++ -std=c++17 -fsyntax-only -DSIMULATION_MODE=0 -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 \
  -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp
```

Zorunlu senaryolar:
1. `xTimerCreate()` başarısız → `unlockSafe()` `false`, `RELAY_PIN` `LOW`, `isSafeLocked() == true`.
2. `xTimerReset()` başarısız → `unlockSafe()` `false`, `RELAY_PIN` `LOW`, `isSafeLocked() == true`.
3. `xTimerStop()` (iptal) başarısız → erken `lockSafe()` çıkışı `LOW` tutar; yeni açma sonrasında geciken eski callback yeni darbeyi kesmez.
4. Erken `lockSafe()` + yeni darbe → ilk darbe anında `LOW`, ikinci darbe tam `3000 ms` sürer.
5. `millis()` wraparound (`0xFFFFFA00u` → `0x000005B8u`) → tam `3000 ms` sonunda `LOW`.
6. Aktif `HIGH` pencerede yeniden açma (`unlockSafe()` @ +1000 ms) → `false`, deadline uzamaz.
7. Arm sırasında OTA `inhibitUnlocks()` → çıkış `LOW`, sonraki `unlockSafe()` `false`.
8. Alarm yolu (`lockSafe()`) → çıkış `LOW`, timer durdurma çağrısı spinlock dışında.
9. Timer gecikmesi + dolu güvenlik/audit kuyruğu → timer callback gelmese bile `serviceLock()` (`taskSystem` yedek yolu) çıkışı `LOW` yapar.
10. Sıralama & spinlock kuralı → `RELAY_PIN LOW` geçişi her log/ağ/bildirim olayından önce; spinlock içinde bekleme, `Serial`, `xTimerStop` veya `notifyCloudUrgent()` yok.
11. İki servis çağrısı arası geçiş → `getLockTransitionSeq()` artışı kapanıp yeniden açılma geçişini yakalar.
12. GPIO16 negatif derleme (`#error`) ve sensörsüz durumda `isLockSensorAvailable() == false`, `getLockPhysicalState() == LockPhysicalState::Unknown` (komut `isSafeLocked() == false` iken dahi fiziksel açık iddiası oluşmaz).

### 6.2 Firmware Build ve Mevcut Regresyonlar
```bash
cd FIRMWARE/Platform.IO && pio run -e esp32cam && pio run -e esp32cam-hardware
cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs
cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec \
  --only database --project demo-smartsafe-ci --config firebase.emulator.json \
  "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs"
```

### 6.3 Fiziksel Ölçüm Kapısı (`HARDWARE UNVERIFIED`)
Solenoid ayrılmış halde MOSFET gate/çıkış `HIGH` süresi ölçümü, bobin datasheet çalışma sınıfı/tekrar oranı doğrulaması ve `docs/PHYSICAL_BRINGUP_CHECKLIST.md` tamamlanmadan gerçek yük testi yapılmaz.

### 6.4 Bağımsız İnceleme ve Teslimat Formatı
- `opencode`, teslimini `agent/opencode/ss-p0-01` üzerinde ayrı ürün commit’i ve `docs/coordination/tasks/SS-P0-01/HANDOFF-01.md` raporu ile yapar (`PASS`/`FAIL`/`NOT RUN`/`BLOCKED`/`HARDWARE UNVERIFIED`).
- `antigravity`, gerçek `faa3d4b..ürün SHA` diff’ini inceler, host + PlatformIO + emulator testlerini bağımsız tekrarlar ve `REVIEW-01.md` içinde `APPROVED` / `CHANGES REQUESTED` / `BLOCKED` kararını Codex’e sunar.

## 7. Geri Dönüş Yolu ve Açık Kararlar

- **Geri dönüş:** İzole `agent/opencode/ss-p0-01` branch’i ayrıdır; `codex/schematic-cleanup`, `main` ve `stash@{0}` etkilenmez.
- **Açık kararlar:**
  1. `SS-P0-02` sözleşmesi (`control/lock` ekleme vs erken uzaktan kapatmayı kaldırma) proje sahibi/Codex onayı.
  2. `SS-HW-01`: Gerçek solenoid datasheet’i, izin verilen darbe/soğuma süresi ve bağımsız donanımsal kesme ihtiyacı.
  3. `stash@{0}` (`cd3d020`) içindeki kalan işlerin (`SS-P1-01..04`) hangi sırayla temiz tabana taşınacağı.

## Baş mühendis karar kaydı

Karar Codex tarafından `docs/coordination/tasks/SS-P0-01/DECISION.md` içinde güncellenir. Yazılı `APPROVED` kararı ve tüm 11 dosyanın kilidi alınmadan uygulama başlatılmaz.
