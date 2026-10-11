# SmartSafe Delikli Plaket Bağlantı ve Bring-up Rehberi

Bu rehber `akilli_guvenlik_kasasi.kicad_sch` revizyon `SCH-R5` içindir. Modül
klonlarında pin sırası değişebileceği için lehimden önce fiziksel modül üzerindeki
silkscreen yazılarıyla aşağıdaki pin adlarını karşılaştır.

Bu ilk prototipte yeni malzeme eklenmez. Kullanılan küçük devre elemanları eski
repo şemasında zaten bulunan `1 x 470 µF`, `1 x 1N4007`, `1 x 1 kΩ`,
`1 x 220 Ω` ve `1 x 10 kΩ` parçalarıdır. Şemadaki connector sembolleri yeni
satın alınacak parçaları değil, mevcut jumper kabloların/lehimli kabloların
bağlantı noktalarını temsil eder.

## 1. Montaj ilkeleri

- Modülleri mevcut jumper kablolar veya lehimli kablolarla bağla. Elinde uygun
  soket yoksa yeni soket satın alma zorunluluğu yoktur; fakat modül pinlerini
  aşırı ısıtmamaya dikkat et.
- Solenoid akım yolunu breadboard veya ince lehim köprülerinden geçirme.
  `+12V`, `SOL_12V`, `SOL_LOW` ve solenoid GND dönüşünde kısa, en az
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

## 5. Solenoid sürücüsü

| Bağlantı | Açıklama |
|---|---|
| +12V → J9 pin 1 | Solenoid pozitif ucu (`SOL_12V`) |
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

## 6. USB-UART programlama

| USB-UART | ESP32-CAM |
|---|---|
| GND | ESP32 GND |
| TX, 3.3 V logic | ESP32 GPIO3 `U0R` |
| RX, 3.3 V logic | ESP32 GPIO1 `U0T` |
| VCC / 5V | Bağlantı yok; boş bırak |
| GPIO0 → GND | Yalnız firmware yükleme sırasında |

Programlama sırasında sistemi mevcut 12 V adaptör ve LM2596 besler. FTDI/CH340
üzerindeki VCC veya 5 V pini bağlanmaz. Yalnız GND, TX ve RX bağlanır;
USB-UART TX/RX logic seviyesi 3.3 V olmalıdır.

## 7. İlk enerji verme sırası

1. Tüm modülleri soketlerinden çıkar, adaptörü ayır.
2. Görsel olarak lehim köprüsü, ters diyot ve ters elektrolitik kontrolü yap.
3. Multimetre continuity/ohm modunda +12V-GND ve +5V-GND arasında kısa devre
   olmadığını doğrula. Kapasitörler nedeniyle ilk anda değişen değer görülebilir.
4. Yalnız J1 ve LM2596 bağlıyken enerji ver.
5. J1 çıkışında +12 V'u, LM2596 OUT+/OUT- arasında +5 V'u ölç. LM2596'yı
   tam 5.00 V'a ayarla.
6. Gücü kes; ESP32-CAM'i tak. Yeniden enerji ver ve boot logunu doğrula.
7. Gücü kes; RC522'yi tak ve kart okuma testini yap.
8. Gücü kes; DFPlayer'ı tak, düşük ses seviyesinde ses testini yap.
9. Solenoid bağlı değilken GPIO2 komutuyla Q1 Gate-to-GND gerilimini ölç.
   Solenoid yokken Q1 Drain düğümü floating olduğu için bu aşamada Drain ölçümü
   anlamlı değildir.
10. Solenoidi en son bağla. İlk testleri kısa süreli yap; solenoid aktifken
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
| Q1 VDS, solenoid açık | Tercihen 0.2 V altında | |
| Q1 sıcaklığı | Tekrarlı testte anormal yükselme olmamalı | |
| Cold boot | Tüm modüller bağlıyken her açılışta başarılı | |

Fiziksel kilit konum sensörü bulunmadığı için yazılımdaki kilit durumu yalnızca
verilen komutu ifade eder; mekanik kilidin gerçekten hareket ettiğini ayrıca
gözlemle.
