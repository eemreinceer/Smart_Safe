# Görev planı · SS-P0-02 (Rev 2)

- **Görev kimliği ve amaç:** `SS-P0-02` — Seçenek B doğrultusunda mevcut admin uzaktan açma (`/safe_001/control/unlock`) yolunu koruyan, yeni uzaktan kontrol/capability/olay eklemeyen ve açıkken ikinci isteği no-op yapan sözleşme planı.
- **Öncelik ve revizyon:** `P0` — rev `2`
- **Önceki plan SHA’sı:** `42bbc6685471000e607d99661d50cf7f334ddca3` (Rev 1, `CHANGES_REQUESTED` — `SS-P0-02/DECISION.md` @ `10df538cc8cf70f57095e51e0212cabbbf371d6e` ve başlangıç kararı `897d6d55e5f65a54fd705a9e1ac469b3c4a79712`).
- **Rev 2 değişiklik özeti:**
  1. Seçenek A (`/control/lock`, `status.remote_lock`, `EVENT_REMOTE_LOCK`, `claimRemoteLock()`) ve ilgili RTDB/firebase/tasks değişiklikleri tamamen kaldırıldı.
  2. Proje sahibi kararı doğrultusunda **Seçenek B** benimsendi; dosya listesi 12 dosyadan **6 dosyaya** daraltıldı.
  3. Kapalı karma sürüm/rollback sınırı (`Eski Panel + Yeni FW` = **KAPALI**; salt 15 s bekleme/bakım/sekme yenileme kanıt değildir) ve `LOCK_OPEN_WARN_AFTER_MS` (60 s) kapsamı netleştirildi.
  4. Tüm test komutlarına açık başlangıç dizini eklendi.
- **Protokol SHA’sı:** `2a79c60ea9b5d394cc48628577d1e367fa1f252a` · **Güncel karar/yönetim SHA’sı:** `5be5f6d410ecc7a237ac653e4803bce01ea7a4c6` (`origin/codex/agent-governance`).
- **Ürün taban SHA’sı:** İnceleme tabanı `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` (`codex/schematic-cleanup`). Uygulama başlangıcı `SS-P0-01` kabul edilmiş ürün SHA’sına bağlanır.
- **Durum:** `IN_REVIEW` (plan revizyonu; ürün dosyalarına yazma izni yoktur).
- **Sorumlular:** Plan/bağımsız reviewer: `antigravity` · Önerilen uygulayıcı (onay sonrası): `opencode`.
- **Dallar / worktree:** Plan `agent/antigravity/ss-p0-02` (`/home/pipe/Desktop/Smart_Safe-antigravity-p0-02`); uygulama (onay sonrası) `agent/opencode/ss-p0-02` (`/home/pipe/Desktop/Smart_Safe-opencode-p0-02`).

## 1. Sorun ve Daraltılmış Sözleşme (Seçenek B)

### 1.1 Tabandaki Sorun (`faa3d4b`)
Panel (`FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js:646-655, 774-820`) düğme etiketini son `is_locked` durumuna göre seçiyor ve iki niyet için de `/safe_001/control/unlock` yoluna yalnızca zaman damgası yazıyor. Firmware (`FIRMWARE/Platform.IO/src/security_manager.cpp:415-475`) işleme anındaki `isSafeLocked()` durumuna göre toggle yapıyor. Bu nedenle yeni firmware eski panelin gönderdiği zaman damgasından kullanıcının niyetini ayırt edemez.

### 1.2 Sözleşme (Seçenek B — Mevcut Admin Açma Korunur)
1. **`/safe_001/control/unlock` (yalnız açma, idempotent):**
   - **Firmware (`security_manager.cpp`):** Kilitliyken (`isSafeLocked() == true`) geçerli admin açma isteğini **bir kez** işler (`unlockSafe()`). Açıkken (`isSafeLocked() == false`) gelen ikinci istek çıkışı **kapatmaz**, `unlockSafe()`’i tekrar çağırıp **darbeyi uzatmaz** ve `REMOTE:LOCK` auditi üretmez (güvenli no-op). Mevcut `wifiIsConnected()`, `remoteUnlockIsFresh()`, lockdown/alarm/OTA/learn/OWNER öğrenme korumaları aynen korunur.
   - **Panel (`web/script.js`):** Buton yalnız `lastStatusData?.is_locked === true` (ve çevrimiçi, admin, `remote_unlock === true`, `LOCKDOWN`/`ALARM`/`OTA_UPDATE` dışı, beklemede değil) iken aktiftir ve yalnız açıkça istenen açmayı gönderir. `"Kasayı Kilitle"` etiketi, modalı ve `is_locked === false` iken `/unlock` yazımı tamamen kaldırılır; tıklama işleyicisi savunmacı olarak `lastStatusData?.is_locked !== true` iken erken döner.
2. **Kapsam dışı (kesinlikle eklenmeyecekler):** Yeni `/control/lock` kanalı, `status.remote_lock` yetenek bayrağı, `EVENT_REMOTE_LOCK`, `claimRemoteLock()`, yeni RTDB kuralı/şema değişikliği veya yeni panel kapatma komutu.
3. **`SS-P0-01` darbe üst sınırı ve `LOCK_OPEN_WARN_AFTER_MS` (60 s):**
   - 60 s uyarısı (`security_manager.cpp:191-269`) yalnız **komut edilen çıkış durumuna (`!isSafeLocked()`)** dayanır.
   - `SS-P0-01`’in normal 3 s yazılım darbe üst sınırında tetiklenmesi beklenmez; yalnız yazılım kesmesinin başarısız/gecikmeli kaldığı anormal durumda tetiklenebilir.
   - Donanımda sürgü sensörü (`LOCK_SENSE_ENABLED = 0`) olmadığından komut edilen çıkıştan **fiziksel sürgü konumu çıkarılmaz** ve fiziksel açık kalma iddiası yapılmaz.

## 2. Sürüm Uyumluluk Matrisi ve Kapalı Karma Geçiş / Rollback Sınırı

| Panel \ Firmware | Eski FW (`toggle`, 3 s otomatik kesme yok) | Yeni FW (`SS-P0-01` + `SS-P0-02` Seçenek B, `unlock-only`) |
|---|---|---|
| **Eski Panel** (`is_locked === false` iken `/unlock` yazar) | Mevcut davranış (bilinen risk: toggle + otomatik kesme yok). | **KAPALI / YASAK.** Eski panel kapatma niyetiyle taze `/unlock` timestamp’i yazabilir; yeni FW niyeti ayırt edemez ve 3 s otomatik kapanma sonrası ulaşan istek kasayı istenmeden açabilir. |
| **Yeni Panel** (yalnız `is_locked === true` iken `/unlock` yazar) | **SINIRLI / RİSKLİ (yalnız rollback durumunda).** Açma çalışır; fakat eski FW’de 3 s otomatik kesme olmadığından uzaktan açılan kasa panelden kapatılamaz (yalnız yetkili RFID veya alarm kapatır). | **Hedef durum.** Açma yalnız kilitliyken 1 kez işlenir; açıkken ikinci `/unlock` no-op’tur; panel kapatma niyetiyle `/unlock` yazmaz. |

### Geçiş ve Rollback Sınırları
- **Eski yazıcı riski:** Açık kalan eski bir panel sekmesi **15 saniye bekleme süresi dolduktan sonra da** kapatma niyetiyle taze timestamp üretebilir. **Salt 15 s bekleme, bakım penceresi veya sekme yenileme tavsiyesi eski yazıcıların kullanım dışı kaldığını kanıtlamaz.**
- **Kapalı karma geçiş:** Eski yazıcıların tekrar komut üretemediği teknik olarak doğrulanamıyorsa `Eski Panel + Yeni FW` karma geçişi **kapalıdır**.
- **Ters sıra rollback = KAPALI / YASAK:** Paneli eski sürüme geri alıp yeni FW’yi çalışır bırakmak doğrudan `Eski Panel + Yeni FW` yasak eşleşmesini üretir. Canlı geçiş ve rollback ayrı proje sahibi ve Codex kararına tabidir.

## 3. Daraltılmış Dosya Listesi (6 Dosya)

Plan aşamasında yalnız `docs/coordination/tasks/SS-P0-02/PLAN.md` kilitlidir (`antigravity` / `SS-P0-02` / rev `2`). Uygulama fazı (`SS-P0-01` kabulü ve Codex yeni yazılı `APPROVED` kararı sonrası) için önerilen liste:

| Dosya | Kapsam / bağımlılık |
|---|---|
| `FIRMWARE/Platform.IO/src/security_manager.cpp` | Yalnız `EVENT_REMOTE_UNLOCK` açıkken no-op (kapatmaz/uzatmaz/audit üretmez); `SS-P1-01`/`SS-P1-04` ile sıralı |
| `FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js` | Yalnız `is_locked === true` iken açma gönderimi, toggle kapatma kaldırma; `SS-P1-02` ile sıralı |
| `FIRMWARE/WEB/akilli-kasa-dashboard/tests/dashboard-state.test.cjs` | Unlock-only davranışı, `is_locked === false` iken pasif ve 0 yazma, stale/offline/alarm/lockdown/OTA/rol regresyonları |
| `FIRMWARE/Platform.IO/host_tests/test_remote_intent.cpp` | Kilitliyken tek açma, açıkken no-op, bayat/gelecek istek, alarm/OTA/OWNER öğrenme ve eski panel niyet belirsizliği negatif kanıtı |
| `README.md` | Süreli darbe + yalnız uzaktan açma + komut edilen çıkış ≠ fiziksel konum |
| `SECURITY.md` | Güvenlik sınırları, kapalı karma geçiş/rollback kuralı ve 60 s uyarı kapsamı |

**Değiştirilmeyen dosyalar:** `events.h`, `firebase.h`, `firebase.cpp`, `tasks.cpp`, `database.rules.json`, `tests/remote-unlock-rules.test.cjs`. Mevcut RTDB kuralları ve emulator testleri değişmeden regresyon kapısı olarak çalıştırılır.

## 4. Korunan Sözleşmeler ve Kapsam Dışı Eylemler

- **Korunacak:** Admin uzaktan açma, mevcut RTDB kuralları (yetki, tazelik, 15 s tek tüketim ETag claim, `operator`/`anonymous` reddi), OWNER öğrenme koruması ve aynı RF oturumu, `firmware-ci.yml`, port `19011`.
- **Kapsam dışı:** Yeni kontrol/capability/olay/RTDB şeması, `SS-P0-01` sürücü değişikliği, canlı Firebase/hosting deploy, OTA, `main` commit/push, fiziksel test, `stash@{0}`.

## 5. Kabul Senaryoları ve Test Komutları

1. **Kilitliyken geçerli admin açma:** 1 kez işlenir (`unlockSafe()` 1 çağrı).
2. **Açıkken ikinci `/unlock`:** Çıkışı kapatmaz, `unlockSafe()`’i tekrar çağırmaz, darbeyi uzatmaz, `REMOTE:LOCK` auditi üretmez.
3. **Panel unlock-only:** `is_locked === false` iken buton pasiftir; zorla tetiklense bile `/safe_001/control/unlock` yazımı `0`’dır (gecikmiş kapatma niyeti oluşmaz).
4. **4 sürüm eşleşmesi & ters sıra rollback riski:** `Eski Panel + Yeni FW` belirsiz timestamp negatif kanıtı (yeni FW kapatma/açma niyetini ayıramaz) ve `Yeni Panel + Eski FW` sınırı doküman/test ile doğrulanır.
5. **Bayat / gelecek zaman damgası:** `now - 6000`, `now - 16000`, `now + 5000` reddedilir (`401`).
6. **Stale status / bilinmeyen `is_locked` / çevrimdışı:** Buton pasiftir.
7. **Replay ve ETag tek claim yarışı:** Aynı timestamp ikinci yazma ve eşzamanlı ikinci claim reddedilir.
8. **Yetkisiz roller:** `operator`, `anonymous`, yanlış `device_id`, `admin: false`, `admin: "true"` → `401`.
9. **Alarm/OTA/OWNER öğrenme ve 60 s uyarı:** `ALARM`, `LOCKDOWN`, `OTA_UPDATE` ve öğrenme modunda uzaktan açma reddedilir/pasiftir; normal 3 s darbede 60 s uyarısı tetiklenmez ve fiziksel sürgü konumu iddia edilmez.

Test komutları (açık başlangıç dizinli):
```bash
(cd FIRMWARE/Platform.IO && g++ -std=c++17 -Wall -Wextra -Werror -Ihost_tests/mocks -Iinclude \
  host_tests/test_remote_intent.cpp -o /tmp/test_remote_intent && /tmp/test_remote_intent)
(cd FIRMWARE/Platform.IO && pio run -e esp32cam)
(cd FIRMWARE/Platform.IO && pio run -e esp32cam-hardware)
(cd FIRMWARE/WEB/akilli-kasa-dashboard && node tests/dashboard-state.test.cjs)
(cd FIRMWARE/WEB/akilli-kasa-dashboard && npx --yes --package firebase-tools@16.0.1 firebase emulators:exec \
  --only database --project demo-smartsafe-ci --config firebase.emulator.json \
  "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs")
```

## 6. Geri Dönüş Yolu ve Ortak Çıkış Kapısı

- **Geri dönüş:** İzole `agent/opencode/ss-p0-02` branch’i; canlı geçiş ve rollback için §2 kuralları ile ayrı proje sahibi/Codex onayı zorunludur.
- **Ortak değerlendirme:** `SS-P0-01` Rev 3 ile birlikte Codex incelemesine sunulur; yazılı `APPROVED` kararları ve kilit devri olmadan uygulama başlatılmaz.

## Baş mühendis karar kaydı

Karar Codex tarafından `docs/coordination/tasks/SS-P0-02/DECISION.md` dosyasında güncellenir.
