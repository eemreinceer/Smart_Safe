# SCH-R7 firmware yükleme öncesi inceleme — 2026-11-03

Şema netlist'i, firmware'in bütün `src/` ve `include/` modülleri, PlatformIO
profilleri, dashboard JavaScript'i ve RTDB rules dosyası incelendi. Önceden
bulunan çalışma ağacı değişiklikleri korundu. Fiziksel kablolama ve elektriksel
ölçümler uzaktan doğrulanmadı. Commit, push ve firmware upload yapılmadı.

## Şema ile eşleşen pinler

| İşlev | ESP32-CAM | Karşı uç |
|---|---|---|
| Kilit, active HIGH | GPIO2 | R1 220 Ω → Q1 Gate; R2 10 kΩ → GND |
| RFID SS | GPIO15 | RC522 SDA/SS |
| RFID SCK | GPIO14 | RC522 SCK |
| RFID MISO | GPIO4 | RC522 MISO |
| RFID MOSI | GPIO13 | RC522 MOSI |
| RFID reset | GPIO kullanılmıyor | RC522 RST → 3V3 |
| Alarm UART TX | GPIO12 | R3 1 kΩ → DFPlayer RX |
| Programlama RX/TX | GPIO3 / GPIO1 | FTDI TX / RX, 3.3 V logic |

Kamera pinleri AI-Thinker mapping'i ile uyumlu; harici pinlerle çakışmıyor.
ESP32-CAM microSD yuvası bu tasarımda kullanılamaz. GPIO4 flash LED devresiyle
paylaşılır; SPI sinyalini yükleyebilir. GPIO12 reset anında HIGH olursa flash
besleme strap seçimini bozabilir; DFPlayer bağlıyken cold boot ölçülmelidir.
Bu iki özellik firmware pinlerini yeniden adlandırmakla ortadan kalkmaz.

## Düzeltilen bulgular

- Kilit çıkışı sensör/NVS/ağ başlatmalarından önce LOW yapılır. Reset öncesi ve
  bootloader aşamasında kapalı tutma görevi hâlâ fiziksel R2 pulldown'a aittir.
- Kilit komutu, süre ve state iki core arasında aynı critical section ile korunur.
  Üç saniyelik kapanma ayrı system task'ında sürer; ağ yanıtına bağlı değildir.
- Kamera config struct'ı sıfırlanır, grab mode açıkça seçilir; mutex allocation
  ve Base64 encode hataları kontrol edilir.
- RFID queue gönderimi sınırsız beklemez; iki saniyeden eski kart olayları
  açma isteği olarak kabul edilmez. RFID task'ı alarm/lockdown state'ini IDLE'a
  çeviremez. Alarm sırasında önceden kuyruğa alınan kart da açma yapamaz.
- Lockdown başlatılırken solenoid komutu kapatılır.
- DFPlayer komutları mutex ile korunur. Başlangıç ses seviyesi 10/30;
  alarm dosyası `/mp3/0001.mp3`. TX-only bağlantı modül/SD varlığını doğrulamaz.
- NTP beklemesi `getLocalTime` çağrısına açık timeout verilerek sınırlandı.
- REST bağlantı/TLS handshake timeout'ları açıkça belirlendi; uzun cloud
  iş grupları arasında watchdog beslenir. Offline sync her çağrıda bir kayıt işler.
- Offline NVS indeksleri mutex ile korunur; ağ isteği sırasında mutex tutulmaz.
- Database URL sonundaki slash normalize edilir.
- OTA hash'inin hex formatı kontrol edilir; OTA başlayınca reboot'a kadar kilit
  açma engellenir. OTA başarısız olursa normal kart erişimi için reboot gerekir.
- Simülasyon yerel gerçek secrets dosyasını kullanmaz. Wokwi test script'indeki
  okuyucu başlamadan FIFO writer açılmasına bağlı deadlock giderildi.

## Canlı Firebase testi

Yerel `secrets.h` değerleri rapora alınmadı; dosya Git tarafından ignore ediliyor.
Yapılandırılmış CA ile bilgisayardan HTTPS doğrulandı. Firebase giriş isteği
HTTP 200 döndürdü. Token claim'i `device_id=safe_001`; admin/operator claim'i yok.

| Salt-okunur işlem | Sonuç |
|---|---|
| `/safe_001/control/alarm` GET | HTTP 200 |
| `/safe_001/status` GET | HTTP 401 |
| `/safe_001/logs` shallow GET | HTTP 401 |

Bu erişim deseni repo rules dosyasındaki device rolüyle uyumlu. Deployed rules'un
tam eşitliği veya yazma izni kanıtlanmadı. Database'e kayıt yazılmadı ve alarm
komutu gönderilmedi. PC TLS başarısı ESP32 heap/saat/TLS çalışmasının kanıtı değil.

## Doğrulamalar

- SCH-R7 KiCad ERC: 0 hata, 0 uyarı; netlist export başarılı.
- `esp32cam-hardware` ve `esp32cam` PlatformIO build'leri başarılı.
- Host C++ harness: başlangıç LOW, 3 saniye pulse deadline, eski kart reddi,
  üç başarısız denemede lockdown, lockdown/alarm sırasında açmayı reddetme,
  süre sonu toparlanma ve OTA açma engeli geçti. Gerçek GPIO/FreeRTOS yerine
  stub kullanır; fiziksel zamanlama, iki-core stress ve millis rollover testi değildir.
- JavaScript syntax, shell syntax ve diff whitespace kontrolleri başarılı.
- Wokwi CLI/token yok: simülatörde entegrasyon testi çalıştırılmadı.
- Production provisioning tamamlanmadı: UID'ler boş, provisioning bayrağı 0,
  OTA hash'i şablon. Production build bu durumda reddedilmelidir.
  Negatif build testi yapıldı: UID ve provisioning static assertion'ları nedeniyle
  beklendiği gibi reddedildi. Hardware build flash 1,040,369 B (%52.9), statik RAM
  51,780 B (%15.8); bunlar runtime heap/stack tepe ölçümü değildir.

## Bu incelemede düzenlenen dosyalar

`FIRMWARE/Platform.IO/` altında:

- `include/config.h`, `include/events.h`, `include/lock.h`
- `src/main.cpp`, `src/tasks.cpp`, `src/security_manager.cpp`
- `src/lock_real.cpp`, `src/lock_mock.cpp`
- `src/camera_real.cpp`, `src/alarm_real.cpp`
- `src/firebase.cpp`, `src/offlinequeue.cpp`, `src/wifi_manager.cpp`, `src/ota.cpp`
- `wokwi_test.sh`

Ayrıca `PCB/PERFBOARD_WIRING_GUIDE.md` alarm dosyası açıklaması ve bu rapor eklendi.
Şema, yerel secrets ve diğer önceden değiştirilmiş dosyalar bu incelemede
yeniden yazılmadı. `tasks.cpp` inceleme başında zaten untracked durumdaydı.

## FTDI ile ilk test

1. ESP32-CAM'i ana devre beslemesinden ayır. FTDI **3.3 V logic** TX → U0R,
   RX → U0T, GND → GND. Kart beslemesi 5V pinine; FTDI'nin logic jumper'ının
   besleme çıkışını nasıl etkilediğini adaptör üzerinde doğrula. Yetersiz FTDI
   beslemesi kullanma; iki besleme çıkışını birbirine bağlama.
2. GPIO0 → GND, reset. Portu `pio device list` ile belirle.
3. Bu çalışma aşamasında gerçek donanım profili `esp32cam-hardware` kullanılır;
   varsayılan simülasyon profili `esp32cam` fiziksel devreye yüklenmez.

```bash
pio run -d /home/pipe/Smart_Safe/FIRMWARE/Platform.IO -e esp32cam-hardware -t upload --upload-port /dev/ttyUSB0
```

`/dev/ttyUSB0` örnektir; gerçek portla değiştir. Upload bitince gücü kes,
GPIO0-GND bağlantısını kaldır, normal boot yap. Monitor 115200 baud.

4. Önce bağımsız kartın kamera/Wi-Fi/Firebase boot log'unu incele. RC522 testi
   için besleme kapalıyken okuyucuyu bağla; solenoid bağlı olmasın. Kart okutunca
   `[RFID] ... UID:` satırından gerçek UID alınır. UID'ler boş olduğu sürece bütün
   kartlar reddedilir; üç denemede lockdown oluşması normaldir.
5. Gerçek UID yerel `secrets.h` içindeki `AUTHORIZED_UID_1` alanına yazılıp yeniden
   build/upload yapılır. UID 8/14/20 uppercase hex karakter olmalıdır.
6. ESP32 üzerindeki gerçek RTDB status/log yazması ve dashboard görüntülemesi bu
   aşamada gözlenir. Token/parola çıktıları paylaşılmaz.
7. Solenoid testi öncesi [physical checklist](PHYSICAL_BRINGUP_CHECKLIST.md)
   ölçümleri tamamlanır. Fiziksel sonuçlar henüz UNKNOWN.

## Kalan sınırlar

UID allowlist clone-resistant authentication değildir; kilit state'i fiziksel
konum geri bildirimi değildir. Cloud I/O security task'ını bekletebilir; bu sırada
eski kartlar güvenli biçimde reddedilir, fakat tepki süresi garantisi verilmez.
Offline kuyruk dolduğunda en eski kayıt düşürülür; teslim sonrası güç kaybı gibi
durumlarda aynı log tekrar gönderilebilir. NVS uzun dönem sayaç taşması ve her
flash yazmasının güç-kesinti dayanıklılığı bu incelemede yeniden tasarlanmadı.

Dashboard'da iki mevcut sınırlama da bulundu: offline/boş status geldiğinde
kilit görseli KİLİTLİ gösteriliyor; bu fiziksel kilit kanıtı kabul edilmemeli.
Ayrıca log listener bir query üzerinden kurulup logout'ta root ref üzerinden
kaldırılıyor; tekrar girişlerde listener temizliği ayrı browser testi gerektiriyor.
Dashboard davranışı bu firmware hazırlığı kapsamında değiştirilmedi.

Kaynaklar: [Espressif boot strap açıklaması](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/boot-mode-selection.html),
[AI-Thinker kart şeması](https://docs.ai-thinker.com/_media/esp32/docs/esp32_cam_sch.pdf),
[DFRobot API](https://wiki.dfrobot.com/dfr0299/docs/20905),
[Espressif camera driver](https://github.com/espressif/esp32-camera).
