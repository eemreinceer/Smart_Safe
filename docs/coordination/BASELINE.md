# SmartSafe · 22 Aralık 2026 inceleme tabanı

Bu kayıt sürümlere bağlıdır. Çalışan cihaza hangi firmware’in yüklü olduğunu göstermez.

## Git envanteri

- `git worktree list` ve her dizinde `git status --short --branch --untracked-files=all` ile beş worktree incelendi. İnceleme başında staged veya tracked değişiklik yoktu. Eski OpenCode COORD-3 checkout’unda yalnız `docs/coordination/tasks/COORD-3-ONBOARDING/HANDOFF-01.md` untracked. Dosya korunuyor. Main, koordinasyon ve iki COORD-4 checkout’u temizdi.
- `git ls-remote --heads origin` ve `git rev-parse main origin/main` aynı [0ed79c3](https://github.com/eemreinceer/Smart_Safe/commit/0ed79c3a017e7aa07ad87e3607a6dac63b3e724d) değerini verdi. `git ls-tree -r --name-only main` içinde ajan kayıtları yok. Bu sürümde [lock_real.cpp](https://github.com/eemreinceer/Smart_Safe/blob/0ed79c3a017e7aa07ad87e3607a6dac63b3e724d/FIRMWARE/Platform.IO/src/lock_real.cpp#L20-L46) süreli servis kullanıyor.
- Geliştirme tabanı `faa3d4b77ac543bbb4b9f40960de7757ce1c194c` main’in 16 commit ilerisinde. `git diff --stat main faa3d4b` 73 dosya gösteriyor. `codex/schematic-cleanup` ucundaki `9e1a3ce` bunun üzerine yalnız eski ACK ekliyor. COORD-4 `a83aa94` ile ürün ve CI farkı yok. Hiçbirini main’e topluca merge etme.
- `git stash show --include-untracked --name-status cd3d020` 22 M ve 25 A gösterdi. Yerel korunan stash `cd3d020441461cf6e29a9d09d912e895785031c9`, ilk parent `9e1a3ce`, untracked ağacı üçüncü parent `14f9ffd`. WIP içinde kilit sürücüsü, testler, Firebase, görevler, provisioning, panel ve eski handoff’lar birlikte bulunuyor. Bu snapshot paylaşılan ürün sürümü veya onaylı teslim değildir.

## Teknik kanıt ve riskler

Aşağıdaki kaynak bağlantıları koordinasyon dalındaki değişmemiş ürün dosyalarına gider. Satırlar `faa3d4b` içindir.

| Sıra | Gözlem ve etkisi | Sonraki doğrulama |
|---|---|---|
| Acil · CRITICAL | [Sürücü](../../FIRMWARE/Platform.IO/src/lock_real.cpp#L20-L47) HIGH verir, serviceLock boş. [Panel](../../FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js#L776-L804) ve [güvenlik kararı](../../FIRMWARE/Platform.IO/src/security_manager.cpp#L415-L461) aç/kapat niyetini ayırmıyor. | [P0 revizyonu](tasks/SS-P0-01/DECISION.md). Yazılım süresi, fiziksel yük ve sürüm geçişi ayrı kabul edilir. |
| Yakın · HIGH | [REST](../../FIRMWARE/Platform.IO/src/firebase.cpp#L252-L387) ve disconnect aynı restMutex’i kullanıyor. Çoklu manuel çıkışlar, 12 s lock bekleme ve [audit/cloud görevleri](../../FIRMWARE/Platform.IO/src/tasks.cpp#L290-L330) için stres kanıtı eksik. Kesin mutex kaçağı veya WDT reset’i saptanmadı. | Hata, düşük heap, auth yenileme, yeniden bağlanma, ikinci istek ve boş/dolu audit kuyruğunu ölç. Stash’te RestLock var. |
| Yakın · HIGH | [Öğrenme kuralları](../../FIRMWARE/WEB/akilli-kasa-dashboard/database.rules.json#L96-L116) requestId kontrol ediyor. [Yerel koruma](../../FIRMWARE/Platform.IO/src/security_manager.cpp#L325-L351) RF oturumunu izliyor. | Önceki sonuç, yeni claim, gecikmiş önceki yazma, alan boşalmadan OWNER ve ardından normal okuma regresyonu. Eski kaydın bugün yeni sonucu engellediği kanıtlanmadı. |
| Yakın · MEDIUM | [Firmware CI](../../.github/workflows/firmware-ci.yml) push kapsamı main ve codex/schematic-cleanup ile sınırlı. [Main workflow](https://github.com/eemreinceer/Smart_Safe/blob/0ed79c3a017e7aa07ad87e3607a6dac63b3e724d/.github/workflows/firmware-ci.yml) eski RFID-only kontrolünü içeriyor. | Ürün PR’ında doğru SHA, admin/expiry regresyonları ve host testlerini doğrula. Yeni mükerrer workflow açma. |
| Daha sonra | [README](../../README.md) süreli açma anlatıyor. Geliştirme tabanı ile uyumsuz. | Güvenli davranış kesinleşince ürün belgeleri, alarm süresi ve komut/fiziksel durum ayrımını eşleştir. |

## Test kaydı

- **PASS** · `faa3d4b` ürün ağacında `node tests/dashboard-state.test.cjs` ve izole demo RTDB emulator üzerinde `remote-unlock-rules.test.cjs`, `cards-rules.test.cjs`. Node 24, Java 25, Firebase CLI 16.0.1, loopback 19011. Üretime yazılmadı.
- **PASS** · [GitHub Firmware CI](https://github.com/eemreinceer/Smart_Safe/actions/runs/51053507345) geçmiş `faa3d4b` çalışmasında esp32cam, esp32cam-hardware, repository-security-check ve firebase-unlock-rules başarılı. Yerel WIP bu çalışmaya dahil değildi.
- **PASS** · Yalnız yerel `cd3d020` ve üçüncü parent’ından seçilen kaynak ve mock’larla izole `g++ -std=c++17 -Wall -Wextra -DSIMULATION_MODE=0 -Ihost_tests/mocks -Iinclude host_tests/test_lock_real.cpp` testi geçti. Ek `-DBOARD_HAS_PSRAM -DLOCK_SENSE_PIN=16` derlemesi beklenen config.h:173 hatasıyla reddedildi. Tam WIP kabulü verilmedi.
- **NOT RUN** · Yeni yerel PlatformIO build, tam WIP entegrasyonu, CodeQL ve yük altında gecikme ölçümü. **HARDWARE UNVERIFIED** · GPIO süresi, gerçek solenoid, okuyucu, canlı heartbeat ve yüklü firmware bu incelemede ölçülmedi.
