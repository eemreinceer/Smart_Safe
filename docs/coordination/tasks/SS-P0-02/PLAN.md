# Görev planı · SS-P0-02 (Rev 1)

- **Görev kimliği ve amaç:** `SS-P0-02` — Uzaktan açma ve kapatma niyetini ayıran, geciken veya belirsiz kapatma isteğinin hiçbir sürüm kombinasyonunda kasa açmasına izin vermeyen sürüm uyumlu komut sözleşmesi.
- **Öncelik ve revizyon:** `P0` — rev `1`
- **Önceki plan SHA’sı ve değişen maddeler:** İlk plan revizyonu (`SS-P0-01` rev 1 `DECISION.md` @ `2a79c60ea9b5d394cc48628577d1e367fa1f252a` Madde 4 uyarınca oluşturuldu).
- **Protokol SHA’sı:** `2a79c60ea9b5d394cc48628577d1e367fa1f252a` (`origin/codex/agent-governance`, `COORD-5`)
- **Ürün taban SHA’sı ve ilgili proje sahibi kararları:** İnceleme tabanı `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` (`codex/schematic-cleanup`). Uygulama başlangıcı `SS-P0-01` kabul edilmiş ürün SHA’sına bağlanacaktır (ortak dosyalar nedeniyle seri çalışma). Büyük protokol/ürün davranışı kararı proje sahibine ve Codex’e tabidir.
- **Durum:** `IN_REVIEW` (sözleşme taslağı — uygulama izni yoktur)
- **Gönderen, Antigravity sorumlusu (bağımsız reviewer) ve önerilen uygulama ajanı:**
  - Gönderen: `antigravity`
  - Antigravity sorumlusu ve bağımsız reviewer: `antigravity`
  - Önerilen uygulama ajanı: `opencode`
- **Kaynak branch/HEAD, başlangıç diff’i, atanan ajanın branch/worktree/uzak ref’i:**
  - Plan branch / worktree / uzak ref: `agent/antigravity/ss-p0-02`, `/home/pipe/Desktop/Smart_Safe-antigravity-p0-02`, `origin/agent/antigravity/ss-p0-02`
  - Atanacak uygulama branch / worktree / uzak ref: `agent/opencode/ss-p0-02`, `/home/pipe/Desktop/Smart_Safe-opencode-p0-02`, `origin/agent/opencode/ss-p0-02` (`SS-P0-01` kabul edilmiş ürün SHA’sından açılır)

## 1. Sorun ve Sözleşme Tasarımı

### 1.1 Sorun
`faa3d4b` tabanında panel (`FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js:776-804`) ve firmware (`FIRMWARE/Platform.IO/src/security_manager.cpp:415-461`) tek `/safe_001/control/unlock` yolunu iki yönlü **toggle** olarak kullanıyor. `SS-P0-01` ile solenoid 3 s yazılım üst sınırında otomatik kapandığında, admin ör. 2.5. saniyede “Kasayı Kilitle” derse ve istek 3.2. saniyede ulaşırsa kasa çoktan kilitlenmiş olacağı için **kapatma isteği kasayı yeniden açar**.

### 1.2 Önerilen Komut Sözleşmesi (Seçenek A — Önerilen)
1. **`/safe_001/control/unlock` (yalnızca açma, idempotent):**
   - Kasa kilitliyse açar (`unlockSafe()`).
   - Kasa zaten açıksa **no-op** (yeni darbe veya süre uzatma yok).
   - Asla `lockSafe()` çağırmaz. Admin uzaktan açma korunur.
2. **`/safe_001/control/lock` (ayrı erken kapatma kanalı):**
   - `/control/unlock` ile aynı güvenlik kuralları: yalnız `auth.token.admin == true`, tamsayı epoch-ms, tazelik (`> now - 5000 && <= now + 1000`), tek seferlik negatif ETag claim (`newData.val() == 0 - data.val()`), cihaz claim penceresi `15 s`.
   - Kasa açıksa erken `lockSafe()` çağırır.
   - Kasa zaten kilitliyse güvenli **no-op** — **geciken veya belirsiz kapatma hiçbir zaman açma üretmez**.
3. **Yetenek ilanı (`status.remote_lock`):**
   - Yeni firmware `status` içinde `remote_lock: true` yayınlar; RTDB kuralı boolean olarak doğrular.
   - **Seçenek B (Alternatif — karar için):** 3 s otomatik kapanma modunda erken uzaktan kapatma butonunu tamamen kaldırmak ve yalnızca `/control/unlock` (unlock-only) bırakmak. Proje sahibi/Codex kararı `DECISION.md`’de kesinleştirilir.
4. **Açık unutma alarmı (`LOCK_OPEN_WARN_AFTER_MS = 60000UL`):**
   - 3 s otomatik kapanma varken yazılımsal 60 s açık kalma alarmı ulaşılamaz olur; fiziksel sensör (`SS-HW-01`) gelene kadar davranış doküman ve testte açıkça karar altına alınır (sessiz bırakılmaz).

## 2. Sürüm Uyumluluk Matrisi ve Zorunlu Rollout/Rollback Sırası

| Panel \ Firmware | Eski FW (`toggle`, `remote_lock` yok) | Yeni FW (`unlock-only` + `/lock`, `remote_lock: true`) |
|---|---|---|
| **Eski Panel** (`is_locked === false` iken `/unlock` yazar) | Mevcut davranış (bilinen risk; 3 s otomatik kilit yok). | **RİSKLİ — Rollout ile engellenir.** Eski panel kapatma için `/unlock` yazabileceğinden, **yeni FW yüklenmeden önce** yeni panel deploy edilir, eski istemci oturumları kapatılır ve 15 s komut penceresi boşaltılır. Yeni FW tek başına eski panelle birlikte sahaya sürülmez. |
| **Yeni Panel** (`unlock-only` + yetenek bayrağına bağlı `/lock`) | `is_locked === true` iken `/unlock` açma çalışır. `remote_lock !== true` olduğundan kapatma düğmesi **devre dışıdır**; `/unlock` asla kapatma amacıyla yazılmaz. | Tam ayrışık niyet: açma → `/unlock`, erken kapatma → `/lock` (varsa). Geciken kapatma asla açma üretmez. |

### Zorunlu Rollout Sırası
1. `database.rules.json` güncellemesi (`/control/lock` + `status.remote_lock` kuralları; geriye dönük uyumlu, eski FW’yi bozmaz).
2. Yeni panel deploy (kapatma niyetinin `/unlock`’a yazması anında biter; `remote_lock !== true` iken kapatma butonu pasiftir).
3. Eski tarayıcı/panel istemcilerinin yenilenmesi ve en az `15 s` komut tazelik penceresinin boşaltılması.
4. Yeni firmware (`SS-P0-01` + `SS-P0-02`) yüklemesi ve `status.remote_lock == true` doğrulaması.

**Rollback sırası:** Önce firmware geri alınırsa yeni panel `remote_lock !== true` göreceğinden kapatma butonunu otomatik gizler/pasifleştirir; `/unlock` açma güvenli biçimde çalışmaya devam eder. Panel geri alınacaksa önce yeni FW’nin 3 s otomatik kilit davranışı kapatılmalıdır.

## 3. Kilitlenecek Repo-Relative Dosyalar ve Seri Devir

Plan aşamasında yalnızca `docs/coordination/tasks/SS-P0-02/PLAN.md` kilitlidir (`antigravity` / `SS-P0-02` / rev `1`). Uygulama kilidi **`SS-P0-01` kabul edilip kilitler Codex kararıyla bırakıldıktan sonra** `opencode` / `SS-P0-02` / rev `1` adına alınır:

| Dosya | Sahip | Ortak dosya / bağımlılık |
|---|---|---|
| `FIRMWARE/Platform.IO/src/security_manager.cpp` | `opencode` | `EVENT_REMOTE_LOCK` ve idempotent `EVENT_REMOTE_UNLOCK` (`SS-P1-01` ile sıralı) |
| `FIRMWARE/Platform.IO/include/events.h` | `opencode` | `EVENT_REMOTE_LOCK` tanımı (gerekirse) |
| `FIRMWARE/Platform.IO/include/firebase.h` | `opencode` | `claimRemoteLock()` imzası (Seçenek A ise) |
| `FIRMWARE/Platform.IO/src/firebase.cpp` | `opencode` | `status.remote_lock: true` + `claimRemoteLock()` (`SS-P1-01` ile sıralı) |
| `FIRMWARE/Platform.IO/src/tasks.cpp` | `opencode` | `SS-P0-01` devri sonrası `taskCloud` `/lock` poll’u (`SS-P1-01` ile sıralı) |
| `FIRMWARE/WEB/akilli-kasa-dashboard/database.rules.json` | `opencode` | `/control/lock` ve `status.remote_lock` (`SS-P1-02` ile sıralı) |
| `FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js` | `opencode` | `/unlock` yalnız açma, `/lock` yalnız `remote_lock === true` iken (`SS-P1-02` ile sıralı) |
| `FIRMWARE/WEB/akilli-kasa-dashboard/tests/dashboard-state.test.cjs` | `opencode` | Eski/yeni FW bayrak davranışı ve stale status testleri |
| `FIRMWARE/WEB/akilli-kasa-dashboard/tests/remote-unlock-rules.test.cjs` | `opencode` | `/lock` yetkilendirme, tazelik, replay, tek claim ve `status.remote_lock` |
| `FIRMWARE/Platform.IO/host_tests/test_remote_intent.cpp` | `opencode` | İdempotent açma, geciken kapatma no-op, alarm/OTA/öğrenme koruması |
| `README.md` | `opencode` | Ürün davranışının (süreli darbe + ayrışık aç/kapat) eşitlenmesi |
| `SECURITY.md` | `opencode` | Güvenlik sınırları ve rollout uyumluluğunun güncellenmesi |

**Not:** `events.h`, `firebase.h`, `README.md`, `SECURITY.md` yalnızca Codex’in Seçenek A/B onayına göre kesinleşir.

## 4. Korunan Sözleşmeler ve Kapsam Dışı Eylemler

- **Korunacak:** Admin uzaktan açma, `owner` / `operator` / `device_id` rol ayrımı, `15 s` claim penceresi, ETag tek seferlik tüketim, OWNER kartı ve aynı RF oturumunda öğrenme sonrası yeniden açmama, `firmware-ci.yml` ve port `19011`.
- **Kapsam dışı:** `SS-P0-01` sürücü değişikliği, canlı Firebase deploy, panel hosting deploy, OTA, `main` commit/push, fiziksel test, `stash@{0}` kullanımı.

## 5. Kabul Senaryoları ve Test Komutları

1. **4 sürüm kombinasyonu** (eski/yeni panel × eski/yeni FW) — özellikle yeni panel + eski FW’de `/unlock` kapatma amacıyla yazılmaz; yeni FW + yeni panelde geciken kapatma açma üretmez.
2. **Eski bekleyen istek:** `now - 6000` (yazım reddi `401`), `now - 16000` (claim reddi `401`), `now + 5000` (gelecek zaman reddi `401`).
3. **Stale status / bilinmeyen `is_locked`:** `is_locked` boolean değilse veya cihaz çevrimdışı/heartbeat eskiyse açma ve kapatma butonları pasif.
4. **Tekrar (replay) ve tek claim ETag yarışı:** Aynı timestamp’li ikinci yazma ve eşzamanlı iki cihaz claim’inden yalnız biri `200`, diğeri `401`/red.
5. **Yetkisiz roller:** `operator`, `anonymous`, yanlış `device_id`, `admin: false`, `admin: "true"` → `/unlock` ve `/lock` için `401`.
6. **Alarm ve OTA inhibit:** `ALARM`, `LOCKDOWN`, `OTA_UPDATE` durumlarında uzaktan açma reddedilir; panel butonları pasif.
7. **OWNER öğrenme koruması:** Öğrenme modundayken remote açma/kapatma reddedilir; öğrenilen kart aynı RF oturumunda tekrar açma üretmez.
8. **Belirsiz/geciken kapatma:** Kasa 3.0 s’de otomatik kilitlendikten sonra 3.2 s’de gelen kapatma isteği güvenli no-op olur, **asla açma üretmez**.
9. **Admin uzaktan açma:** Kilitli kasada geçerli admin `/unlock` isteği kasayı açar; açık kasada gelen ikinci `/unlock` süreyi uzatmaz.

Test komutları:
```bash
# Host niyet/komut regresyonu (FIRMWARE/Platform.IO)
g++ -std=c++17 -Wall -Wextra -Werror -Ihost_tests/mocks -Iinclude host_tests/test_remote_intent.cpp -o /tmp/test_remote_intent && /tmp/test_remote_intent
# PlatformIO build (FIRMWARE/Platform.IO)
pio run -e esp32cam && pio run -e esp32cam-hardware
# Dashboard + RTDB emulator (FIRMWARE/WEB/akilli-kasa-dashboard, port 19011)
node tests/dashboard-state.test.cjs
npx --yes --package firebase-tools@16.0.1 firebase emulators:exec \
  --only database --project demo-smartsafe-ci --config firebase.emulator.json \
  "node tests/remote-unlock-rules.test.cjs && node tests/cards-rules.test.cjs"
```

## 6. Geri Dönüş Yolu ve Açık Kararlar

- **Geri dönüş:** Yukarıdaki rollback sırası; canlı rollout ve rollback ayrı proje sahibi/Codex onayı gerektirir.
- **Açık kararlar (Codex / Proje sahibi):**
  1. **Seçenek A** (ayrı `/safe_001/control/lock` kanalı + `status.remote_lock`) mı, yoksa **Seçenek B** (3 s darbe modunda erken uzaktan kapatmayı tamamen kaldırma) mı seçilecek?
  2. `LOCK_OPEN_WARN_AFTER_MS` (60 s açık unutma alarmı) 3 s darbe modunda fiziksel sensör (`SS-HW-01`) gelene kadar devre dışı mı bırakılacak, yoksa mevcut kod korunup belgede not mu düşülecek?
  3. Canlı rollout sırasında eski panel oturumlarının kapatılma ve 15 s bekleme doğrulamasını kim onaylayacak?

## Baş mühendis karar kaydı

Karar Codex tarafından `docs/coordination/tasks/SS-P0-02/DECISION.md` dosyasına yazılır. Yazılı `APPROVED` kararı ve `SS-P0-01` kilit devri tamamlanmadan uygulama başlatılmaz.
