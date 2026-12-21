# SmartSafe Delikli Plaket Bağlantı ve Bring-up Rehberi

Bu rehber `akilli_guvenlik_kasasi.kicad_sch` revizyon `SCH-R7` içindir. Modül
klonlarında pin sırası değişebileceği için lehimden önce fiziksel modül üzerindeki
silkscreen yazılarıyla aşağıdaki pin adlarını karşılaştır.

İsteğe bağlı görsel yerleşim taslağı [`perfboard_placement_reference.png`](perfboard_placement_reference.png)
dosyasında bulunur. Taslak yaklaşık boyutludur, elektriksel bağlantıları göstermez
ve üretim PCB'si değildir; gerçek modülleri ve plaketi ölçerek yerleşimi uyarla.
Bağlantı kararlarında bu görsel yerine aşağıdaki tabloları ve SCH-R7 şemasını kullan.

ESP32-CAM ve DFPlayer için şemadaki J2/J3/J6/J7, fiziksel kartların işlevsel
pin sıralarını temsil eder. Delikli plakette bağlantıyı konektör numarasına göre
değil, modül üzerindeki `5V`, `3V3`, `GND`, `IO12`, `RX`, `SPK1` gibi pin
etiketlerine göre yap.

Bu ilk prototipte yeni malzeme eklenmez. Kullanılan küçük devre elemanları eski
repo şemasında zaten bulunan `1 x 470 µF`, `1 x 1N4007`, `1 x 1 kΩ`,
`1 x 220 Ω` ve `1 x 10 kΩ` parçalarıdır. Şemadaki connector sembolleri yeni
satın alınacak parçaları değil, mevcut jumper kabloların/lehimli kabloların
bağlantı noktalarını temsil eder.

> **Güvenlik kapısı:** Bu rehber mevcut parçalarla çizilmiş bir bağlantı
> planıdır; tek başına enerji verme izni değildir. Bu prototipte giriş sigortası
> ve ters polarite koruması bulunmadığı için `docs/PHYSICAL_BRINGUP_CHECKLIST.md`
> içindeki enerji verme öncesi koşullar henüz sağlanmış sayılmaz. Özellikle
> 12 V adaptörü veya solenoidi bağlamadan önce checklist'teki sigorta, erişilebilir
> güç kesme, akım sınırlama ve polarite doğrulama koşullarını karşıla. Bunlar
> karşılanamıyorsa devreye enerji verme ve solenoid testi yapma.

## 1. Montaj ilkeleri

- Modülleri mevcut jumper kablolar veya lehimli kablolarla bağla. Elinde uygun
  soket yoksa yeni soket satın alma zorunluluğu yoktur; fakat modül pinlerini
  aşırı ısıtmamaya dikkat et.
- Solenoid akım yolunu breadboard veya ince lehim köprülerinden geçirme.
  `+12V`, `SOL_LOW` ve solenoid GND dönüşünde kısa, en az
  `0.5 mm²` kablo kullan.
- Logic GND ile solenoid GND ortaktır; solenoid dönüşünü ESP32-CAM altından
  dolaştırma. Dönüşü doğrudan güç girişindeki star-ground noktasına götür.
- D1 1N4007 flyback diyodunu J9 solenoid terminaline fiziksel olarak yakın
  yerleştir. Solenoidi yalnız aç/kapa sür; PWM kullanma.
- Elektrolitik kapasitörlerin `+` ve `-` uçlarını enerji vermeden önce iki kez
  kontrol et.

## 2. Güç girişi

| Bağlantı | Açıklama |
|---|---|
| 12 V adaptör `+` → J1 pin 1 (`+12V`) | Pozitif giriş |
| 12 V adaptör `-` → J1 pin 2 (`GND`) | Ana star-ground noktası |
| J1 pin 1 (`+12V`) → LM2596 `IN+` | Buck giriş pozitifi |
| GND → LM2596 `IN-` | Buck giriş negatifi |
| LM2596 `OUT+` → `+5V` | Önce yüksüzken 5.00 V'a ayarlanır |
| LM2596 `OUT-` → GND | Ortak GND |

Bu revizyonda sigorta ve reverse-polarity koruması yoktur. 1N4007 bütün sistemin
seri giriş diyodu olarak kullanılmaz; 1 A rating'i sistem için yeterli güvenlik
payı bırakmaz. Polarized/keyed giriş terminali kullan, `+` ve `-` uçlarını açıkça
işaretle ve adaptör polaritesini bağlamadan önce multimetreyle doğrula. Adaptörün
short-circuit protection özelliği henüz doğrulanmamıştır.

### Mevcut 470 µF kondansatör

| Komponent | Bağlantı |
|---|---|
| C1 470 µF | `+` → LM2596 +5V çıkışı, `-` → GND |

## 3. ESP32-CAM ve RC522

### ESP32-CAM besleme

| ESP32-CAM pini | Bağlantı |
|---|---|
| `5V` | LM2596 +5V |
| `GND` pinleri | GND |
| `3V3` | RC522 3.3 V besleme hattı |

### RC522 SPI bağlantısı

| ESP32-CAM pini | RC522 pini |
|---|---|
| GPIO13 | MOSI |
| GPIO4 | MISO |
| GPIO14 | SCK |
| GPIO15 | SDA / SS |
| 3V3 | 3.3V |
| 3V3 | RST |
| GND | GND |
| Bağlantı yok | IRQ |

RC522 kesinlikle 5 V ile beslenmez. SPI kablolarını kısa tut.

## 4. DFPlayer Mini ve hoparlör

| Kaynak | Hedef |
|---|---|
| ESP32-CAM GPIO12 → R3 1 kΩ | DFPlayer `RX` |
| +5V | DFPlayer `VCC` |
| GND | DFPlayer iki `GND` pini |
| DFPlayer `SPK1` | Hoparlör terminali J8 pin 1 |
| DFPlayer `SPK2` | Hoparlör terminali J8 pin 2 |

`SPK1` ve `SPK2` diferansiyel çıkıştır; hoparlörün hiçbir ucunu GND'ye bağlama.
DFPlayer `TX` bu tasarımda kullanılmıyor.

Firmware alarm dosyasını `/mp3/0001.mp3` yolundan `playMp3Folder(1)` ile
çağırır. İlk test için `DF_ALARM_VOLUME=10` seçilmiştir. Tek yönlü UART
nedeniyle firmware, modülün veya SD kartın gerçekten hazır olduğunu doğrulayamaz;
ses çıkışı fiziksel olarak kontrol edilmelidir.

GPIO12, ESP32-CAM'in açılış strap pinidir. Kartın 3.3 V flash seçimi için reset
sırasında düşük kalması gerekir. DFPlayer `RX` hattının bu pini yüksek seviyeye
çekmediğini, modüller bağlıyken enerji vermeden önce doğrula; açılış başarısızsa
solenoid bağlantısını yapma.

## 5. Solenoid sürücüsü

| Bağlantı | Açıklama |
|---|---|
| +12V → J9 pin 1 | Solenoid pozitif ucu; J1 girişiyle aynı `+12V` ağı |
| J9 pin 2 → Q1 Drain | Solenoid negatif anahtarlama ucu (`SOL_LOW`) |
| Q1 Source → GND | Doğrudan star-ground dönüşü |
| ESP32-CAM GPIO2 → R1 220 Ω → Q1 Gate | Solenoid kontrol sinyali |
| Q1 Gate → R2 10 kΩ → GND | Açılışta MOSFET kapalı kalır |
| D1 1N4007 cathode/band → J9 pin 1 | Flyback diyodu bandlı uç |
| D1 1N4007 anode → J9 pin 2 | Flyback diyodu bandsız uç |

IRLZ44N düz yazılı yüzü sana bakarken bacaklar soldan sağa
`Gate - Drain - Source` şeklindedir. Tab metal kısmı da Drain'e bağlıdır.

16 Ω solenoidin ideal 12 V akımı `I = 12 / 16 = 0.75 A`, gücü yaklaşık
`P = 12 × 0.75 = 9 W` olur. Bu hesap bobinin oda sıcaklığındaki 16 Ω ölçümüne
dayanır; gerçek akımı bring-up sırasında ölç.

## 6. ESP32-CAM ilk programlama ve OTA

ESP32-CAM'i ana devreye bağlamadan veya lehimlemeden önce ilk firmware'i
devreden bağımsız olarak yükle:

| FTDI dönüştürücü | ESP32-CAM |
|---|---|
| GND | ESP32 GND |
| TX, 3.3 V logic | ESP32 GPIO3 `U0R` |
| RX, 3.3 V logic | ESP32 GPIO1 `U0T` |
| 5V | ESP32 `5V`; yalnız bu bağımsız programlama sırasında |
| GPIO0 → GND | Yalnız firmware yükleme sırasında |

Bu sırada ESP32-CAM ana devreye ve 12 V adaptör/LM2596 hattına bağlı olmayacak.
FTDI'nin TX/RX logic seviyesi 3.3 V olmalıdır. Yükleme bittikten sonra gücü kes,
`GPIO0-GND` bağlantısını kaldır ve ESP32-CAM'i ana devreye yerleştir. Ana devrede
`GPIO0`, `U0R/GPIO3` ve `U0T/GPIO1` pinleri boş bırakılır.

Sonraki firmware güncellemeleri OTA ile yapılır. Bunun çalışması için ilk
yüklenen hardware firmware'inde gerçek Wi-Fi bilgileri ve geçerli 32 karakterli
hex `OTA_PASSWORD_HASH` bulunmalıdır. Cihaz ağa bağlanıp normal firmware'i
çalıştırmadan OTA kullanılamaz. Firmware geçersiz/boş hash gördüğünde OTA'yı
fail-closed olarak başlatmaz. OTA hostname'i `smart-safe` olarak ayarlanmıştır.

## 7. İlk enerji verme sırası

1. ESP32-CAM'e devre dışında FTDI ile ilk hardware firmware'ini yükle; serial
   boot ve Wi-Fi/OTA başlangıcını doğrula. Sonra gücü kesip `GPIO0-GND`
   bağlantısını kaldır.
2. Tüm modülleri soketlerinden çıkar, adaptörü ayır.
3. Görsel olarak lehim köprüsü, ters diyot ve ters elektrolitik kontrolü yap.
4. Multimetre continuity/ohm modunda +12V-GND ve +5V-GND arasında kısa devre
   olmadığını doğrula. Kapasitörler nedeniyle ilk anda değişen değer görülebilir.
5. Yalnız J1 ve LM2596 bağlıyken enerji ver.
6. J1 çıkışında +12 V'u, LM2596 OUT+/OUT- arasında +5 V'u ölç. LM2596'yı
   tam 5.00 V'a ayarla.
7. Gücü kes; programlanmış ESP32-CAM'i tak. Yeniden enerji ver; cihazın ağa
   bağlandığını ve `smart-safe` OTA hedefinin erişilebilir olduğunu doğrula.
8. Gücü kes; RC522'yi tak ve kart okuma testini yap.
9. Gücü kes; DFPlayer'ı tak, düşük ses seviyesinde ses testini yap.
10. Solenoid bağlı değilken GPIO2 komutuyla Q1 Gate-to-GND gerilimini ölç.
   Solenoid yokken Q1 Drain düğümü floating olduğu için bu aşamada Drain ölçümü
   anlamlı değildir.
11. Solenoidi en son bağla. İlk testleri kısa süreli yap; solenoid aktifken
    Q1 Drain-to-Source gerilimini `VDS` olarak, ayrıca akımı, +5 V sag değerini ve
    MOSFET sıcaklığını kaydet.

## 8. Kabul ölçümleri

| Ölçüm | Beklenen / kabul kriteri | Sonuç |
|---|---|---|
| J1 +12 V | Adaptör çıkışına yaklaşık eşit | |
| LM2596 +5 V, yüksüz | 5.00 V | |
| LM2596 +5 V, kamera + DFPlayer aktif | Tercihen 4.75 V altına düşmemeli | |
| ESP32-CAM 3V3 | Yaklaşık 3.3 V; reset/brownout olmamalı | |
| Solenoid akımı | Yaklaşık 0.7-0.75 A | |
| Q1 VDS, solenoid açık | Tercihen 0.2 V altında; akım sınırlı testte ölç | |
| Q1 sıcaklığı | Tekrarlı testte anormal yükselme olmamalı | |
| Cold boot | Tüm modüller bağlıyken her açılışta başarılı | |

IRLZ44N için RDS(on) değeri 3.3 V gate seviyesinde garanti edilmez. Solenoidi
bağlamadan önce akım sınırlı testte MOSFET üzerindeki VDS ve sıcaklığı ölç; kabul
kriterleri karşılanmıyorsa solenoidi kullanma.

Fiziksel kilit konum sensörü bulunmadığı için yazılımdaki kilit durumu yalnızca
verilen komutu ifade eder; mekanik kilidin gerçekten hareket ettiğini ayrıca
gözlemle.
