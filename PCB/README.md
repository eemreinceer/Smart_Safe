# PCB kaynakları

`akilli_guvenlik_kasasi/` altındaki KiCad proje, şema ve PCB dosyaları tasarım
kaynağıdır.

Repository'deki eski Gerber, drill, zip ve schematic PDF dosyaları güncel RFID +
MOSFET mimarisini temsil etmedikleri için kaldırılmıştır. PCB tasarımı
tamamlanıp ERC/DRC kontrolleri geçmeden bu repository'den üretim dosyası
gönderilmemelidir.

Yeni üretim paketi oluşturulurken en az şu dosyalar aynı KiCad revizyonundan
yeniden üretilmelidir:

- Copper, solder mask ve silkscreen Gerber katmanları
- Edge cuts
- PTH ve NPTH drill dosyaları
- Gerber job dosyası
- Assembly/BOM dokümanları
- Görsel kontrol için schematic PDF

KiCad'in kullanıcıya ve yerel pencere durumuna özel `*.kicad_prl` dosyaları
takip edilmez.

## Güncel durum

Mevcut prototip delikli plakette kurulacaktır; PCB yerleşimi sonraki prototipe
ertelenmiştir.

Görsel yerleşim referansı: [perfboard_placement_reference.png](perfboard_placement_reference.png)
ve düzenlenebilir KiCad taslağı [perfboard_placement_reference.kicad_pcb](perfboard_placement_reference.kicad_pcb).
Bu yalnızca komponent/modül yerleşimini gözde canlandırmak içindir; üretim PCB'si,
elektriksel bağlantı şeması veya lehimleme ölçü şablonu değildir. Bakır bağlantı,
net ataması ve üretim geometrisi içermez. Kart sınırı ile modül zarfları yaklaşık
çizilmiştir; gerçek modülleri ve delikli plaketi ölçüp yerleşimi buna göre
uyarlayın. Elektriksel bağlantılar için SCH-R7 şemasını ve delikli plaket
bağlantı rehberini izleyin.

`akilli_guvenlik_kasasi.kicad_sch` şema revizyonu `SCH-R7`'dır. Yanındaki
`akilli_guvenlik_kasasi.kicad_pcb` dosyası bu şemayla senkronize değildir ve
üretim için kullanılamaz. PCB'de şemada olmayan footprint'ler ve şemada olup
PCB'de bulunmayan bileşenler vardır; ayrıca bazı referanslar eski bileşenlere
atanmıştır. PCB yerleşimi yeniden eşleştirilip KiCad DRC'den temiz geçene kadar
Gerber veya delik dosyası üretmeyin.

İlk prototipin fiziksel bağlantıları `PERFBOARD_WIRING_GUIDE.md` içinde
anlatılır. Bu rehber bir PCB üretim onayı veya fiziksel enerji verme onayı
değildir; fiziksel test öncesinde `docs/PHYSICAL_BRINGUP_CHECKLIST.md`
koşullarının tamamı karşılanmalıdır.
