# HANDOFF-01 · SS-P0-01 Rev 3

**Agent:** opencode
**Branch:** agent/opencode/ss-p0-01
**Product Commit:** 95102bd37666175733d4d37534c2a0ce6c865a85
**Base Commit:** faa3d4b77ac543bbb4b9f40960de7757ce1c194c
**Date:** 2026-12-23

---

## 1. Kapsam (11 Dosya — Kilit Aracı Onayı)

| # | Dosya | Durum |
|---|-------|-------|
| 1 | `FIRMWARE/Platform.IO/include/config.h` | Modified |
| 2 | `FIRMWARE/Platform.IO/include/lock.h` | Modified |
| 3 | `FIRMWARE/Platform.IO/src/lock_real.cpp` | Modified |
| 4 | `FIRMWARE/Platform.IO/src/lock_mock.cpp` | Modified |
| 5 | `FIRMWARE/Platform.IO/src/tasks.cpp` | Modified |
| 6 | `FIRMWARE/Platform.IO/host_tests/test_lock_real.cpp` | Added |
| 7 | `FIRMWARE/Platform.IO/host_tests/test_lock_mock.cpp` | Added |
| 8 | `FIRMWARE/Platform.IO/host_tests/mocks/mock_state.h` | Added |
| 9 | `FIRMWARE/Platform.IO/host_tests/mocks/Arduino.h` | Added |
| 10 | `FIRMWARE/Platform.IO/host_tests/mocks/freertos/FreeRTOS.h` | Added |
| 11 | `FIRMWARE/Platform.IO/host_tests/mocks/freertos/timers.h` | Added |

**Kilit aracı doğrulaması:** `PASS` (11 dosya, `python3 scripts/agent_lock.py check --agent opencode --task SS-P0-01 --revision 3`)

---

## 2. Uygulanan Değişiklikler

### config.h
- `SOLENOID_MAX_ON_MS = 3000` eklendi (bağımsız solenoid süre sınırı)
- `LOCK_SENSE_PIN` varsayılan `-1` (devre dışı)
- `LOCK_SENSE_ENABLED` varsayılan `0`
- `LOCK_SENSE_ACTIVE_LOW` varsayılan `1`
- GPIO16 / PSRAM CS# koruması: `#if !SIMULATION_MODE && defined(BOARD_HAS_PSRAM) && (LOCK_SENSE_PIN == 16) #error ...`

### lock.h
- Yeni API: `serviceLock()`, `getLockTransitionSeq()`, `getLockPhysicalState()`, `isLockSensorAvailable()`
- `LockPhysicalState` enum: `Unknown`, `Locked`, `Unlocked`, `Jammed`
- `LockState` enum: `Locked`, `Unlocked`, `Error`

### lock_real.cpp (Gerçek Sürücü)
- **Pulse Ownership:** `s_pulseGen` ve `s_arming` ile atomik pulse kimliği
- **Cancel Priority:** `lockSafe()` ve `inhibitUnlocks()` pulse'ı iptal eder (fail-closed)
- **s_timerOpMutex:** Sadece timer create/reset/stop için; `solenoidTimerCallback` ve `serviceLock()` **asla** almaz
- **3-Faz unlockSafe():**
  1. Spinlock altında `s_arming=true`, `myGen=++s_pulseGen`
  2. Mutex altında timer reset (spinlock dışı)
  3. Spinlock altında commit/iptal: `inhibitNow || !armingStill || !genMatch || budgetExhausted` → fail-closed
- **Fail-Closed:** Her mutex/timer hatasında `RELAY_PIN=LOW`, `s_arming=false`, `s_isLocked=true`
- **Sıralama:** `digitalWrite(RELAY_PIN, LOW)` herhangi bir log/network/notify'dan **önce**
- **serviceLock():** 3s süre dolduğunda geçiş yapar, `s_transitionSeq++` döndürür
- **getLockTransitionSeq():** Spinlock altında okur

### lock_mock.cpp (Simülasyon Eşdeğeri)
- Gerçek sürücüyle birebir durum makinesi eşleşmesi
- `serviceLock()` 3s deadline zorlar, `transitioned` bool döndürür
- `getLockTransitionSeq()`, `isLockSensorAvailable()`, `getLockPhysicalState()` stub'lar

### tasks.cpp
- `taskSystemServiceLockStep(bool&, uint32_t&)` **tek kaynak** (firmware + host test)
- Koşullu derleme: `#ifndef SMARTSAFE_HOST_TEST_TASKS_LOCK_STEP` firmware kodu, `#else` host test stub'ları
- Geçiş algılama: `seq != reportedSeq || locked != reportedLocked`
- `taskSystem()` döngüsü başlangıçta `reportedLocked = isSafeLocked()`, `reportedSeq = getLockTransitionSeq()` ile başlar

---

## 3. Test Sonuçları

### Host Real Driver Tests (SIMULATION_MODE=0) — 16/16 PASS
```
test_timer_create_failure           PASS
test_timer_reset_failure            PASS
test_timer_stop_failure_early_locksafe PASS
test_old_timer_stop_race            PASS
test_arm_cancel_during_locksafe     PASS
test_arm_delay                      PASS
test_early_locksafe_new_pulse       PASS
test_millis_wraparound              PASS
test_rearm_during_high              PASS
test_alarm_locksafe_priority        PASS
test_timer_delay_tasksystem         PASS
test_ordering_low_before_log        PASS
test_two_service_calls_transition   PASS
test_sensor_unavailable             PASS
test_mutex_create_failure           PASS
test_mutex_take_failure             PASS
```

### Host Mock Driver Tests (SIMULATION_MODE=1) — 15/15 PASS
```
test_basic_cycle                    PASS
test_inhibit_unlocks                PASS
test_double_unlock_fails            PASS
test_arm_cancel_by_locksafe         PASS
test_arm_cancel_by_inhibit          PASS
test_deadline_enforcement           PASS
test_no_deadline_extension          PASS
test_millis_wraparound              PASS
test_early_locksafe_new_pulse       PASS
test_alarm_path                     PASS
test_transition_sequence            PASS
test_sensor_unavailable             PASS
test_mutex_failure_simulation       PASS
test_service_lock_returns_transition PASS
test_equivalence_check              PASS
```

### Firmware Builds
- `pio run -e esp32cam` — **SUCCESS** (RAM 16.6%, Flash 52.1%)
- `pio run -e esp32cam-hardware` — **SUCCESS** (RAM 13.3%, Flash 39.5%)

### GPIO16 / PSRAM CS# Derleme Kontrolü
- Pozitif (LOCK_SENSE_PIN!=16 veya PSRAM yok): **PASS** (build başarılı)
- Negatif (BOARD_HAS_PSRAM=1, LOCK_SENSE_PIN=16): **#error** tetiklenir (doğrulandı: `g++ -E -DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16 -DSIMULATION_MODE=0 -Iinclude config.h` → `#error "GPIO16 cannot be used..."`)

### Dashboard Regresyon Testleri (Firebase Emulator port 19011)
- `dashboard-state.test.cjs` — **PASS**
- `cards-rules.test.cjs` — **PASS**
- `remote-unlock-rules.test.cjs` — **PASS**

---

## 4. Mimarî Kararlar ve Uygulama Detayları

### Pulse Ownership / Cancel Priority
- Her `unlockSafe()` çağrısı `s_pulseGen` artırır → `myGen`
- `lockSafe()` ve `inhibitUnlocks()` spinlock altında `s_arming=false`, `s_pulseGen++` → eski pulse iptal
- Timer callback spinlock altında `s_pulseGen` kontrol **etmez** (sadece süre dolduğunda kilitler)
- Bu tasarım: "son çağıran kazanır" + "acil kilitleme her zaman öncelikli"

### Mutex / Timer Kullanımı
| Fonksiyon | s_lockMux (spinlock) | s_timerOpMutex |
|-----------|---------------------|----------------|
| unlockSafe() Faz 1 | ✓ (arm başlat) | — |
| unlockSafe() Faz 2 | — | ✓ (timer reset) |
| unlockSafe() Faz 3 | ✓ (commit/iptal) | ✓ (give) |
| lockSafe() | ✓ (GPIO LOW, state) | try-take (non-block) |
| solenoidTimerCallback | ✓ (süre kontrol) | — |
| serviceLock() | ✓ (süre kontrol) | — |
| getLockTransitionSeq() | ✓ (okuma) | — |

### Fail-Closed Yollar
1. `xSemaphoreCreateMutex() == NULL` → `initLock()` erken dönüş, kilitli kalır
2. `xTimerCreate() == NULL` → mutex silinir, kilitli kalır
3. `xTimerReset() != pdPASS` → mutex give, arm iptal, kilitli kalır
4. `xSemaphoreTake(mutex, 5ms) != pdTRUE` → arm iptal, kilitli kalır
5. `lockSafe()` her zaman GPIO LOW **önce**, sonra state

### RELAY_PIN LOW Sıralama
```cpp
// lockSafe() - ilk işlem GPIO
portENTER_CRITICAL(&s_lockMux);
digitalWrite(RELAY_PIN, LOW);  // HİÇBİR MUTEX BEKLEMEZ
// ... state güncelleme ...
portEXIT_CRITICAL(&s_lockMux);
```
Log/notify (`Serial.println`) **spinlock dışında** ve GPIO LOW'dan **sonra**.

---

## 5. Geri Dönüş (Rollback) Talimatı

```bash
# main'e entegre EDİLMEDİ — sadece feature branch'te
git checkout main
git branch -D agent/opencode/ss-p0-01
# Gerekirse: git push origin --delete agent/opencode/ss-p0-01
```

---

## 6. Bağımlılıklar ve Bloklar

| ID | Açıklama | Durum |
|----|----------|-------|
| SS-P0-02 Rev 2 | Option B entegrasyonu (dashboard/uygulama katmanı) | **Açık — SS-P0-01 tek başına ship EDİLEMEZ** |
| SS-HW-01 | Donanım revizyonu (GPIO16/PSRAM CS# fiziksel doğrulama) | **Açık** |

---

## 7. İmza

**Agent:** opencode
**Commit SHA:** 95102bd37666175733d4d37534c2a0ce6c865a85
**Kilit Doğrulama:** PASS (11/11 dosya)
**Tüm Testler:** PASS (31/31 host + 2/2 firmware build + 3/3 dashboard regresyon)
**GPIO16 #error:** DOĞRULANDI
**Rollback:** Hazır

> Bu handoff, Antigravity incelemesi ve Codex teknik kabulünden sonra main entegrasyonu için hazırdır. SS-P0-02 Rev 2 ve SS-HW-01 kapatılmadan merge YAPILMAZ.