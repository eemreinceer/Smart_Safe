# Dashboard bağlantı teşhisi — 2026-11-03

## Doğrulanan neden

Dashboard'a ESP32 hesabıyla giriş yapılıyor. Canlı token'da yalnız
`device_id: safe_001` var; `admin` ve `operator` claim'leri yok. Giriş HTTP 200,
`/safe_001/status` ve `/safe_001/logs` GET istekleri HTTP 401, alarm kanalı GET
HTTP 200 döndü. Bu testte database yazısı ve permission değişikliği yapılmadı.

ESP32'nin database'e yazabilmesi dashboard hesabının okuma izni olduğunu
göstermez. RTDB, repository'deki rol ayrımıyla uyumlu davranıyor.

Canlı `https://smartsafe-8f4f9.web.app/` HTML ve JavaScript dosyaları repository
sürümünden farklı. Canlı sürümde eski uzaktan açma UI/istekleri hâlâ var. Canlı
JavaScript ile firmware aynı database URL'sini kullanıyor; proje karışıklığı
bulunmadı. Sayfayı yenilemek eski deployment'ı güncellemez.

## Yerel düzeltme

- Status/log listener hata callback'leri eklendi. Permission hatası artık
  "Görüntüleme yetkisi yok" olarak gösterilir ve refresh sırasında kaybolmaz.
- Eksik veri, beklenen veri, eski heartbeat ve okuma hatası ayrıldı.
- Veri yokken/eskimişken kilit KİLİTLİ yerine BİLİNMİYOR gösterilir.
- Cihaz durum kartı artık güncellenir. 60 task turuna ve ağ gecikmesine pay
  bırakmak için heartbeat geçerlilik penceresi 180 saniye oldu. Bunun trade-off'u,
  bağlantı kesildiğinde offline algısının üç dakikaya kadar gecikebilmesidir.
- Logout/restart sırasında gerçek ordered/limited log query'si detach edilir;
  önceki hesabın verileri ve timer'ları temizlenir.

Dosyalar: `FIRMWARE/WEB/akilli-kasa-dashboard/web/script.js`, `web/index.html`,
`tests/dashboard-state.test.cjs` ve bu rapor. Firmware ve RTDB rules bu teşhiste
değiştirilmedi. Canlı hosting deployment yapılmadı.
Eksik yerel `web/firebase-config.js`, canlı deployment'ın zaten public olan web
config alanlarından oluşturuldu ve syntax kontrolü geçti. Git tarafından ignore
ediliyor; cihaz parolası veya token içermiyor.

Doğrulama:

```bash
node /home/pipe/Smart_Safe/FIRMWARE/WEB/akilli-kasa-dashboard/tests/dashboard-state.test.cjs
```

Permission hatasının korunması, 90 saniyelik heartbeat'in online kalması,
181 saniyelik/future timestamp'in reddi, bilinmeyen kilit, hesap değişimi,
listener ve timer cleanup testleri başarılı. JavaScript syntax ve diff whitespace
kontrolleri geçti. Gerçek operator hesabıyla browser testi henüz yapılmadı.

## Canlı çözüm için gerekenler

1. Firebase Authentication içinde ESP32 hesabından ayrı bir dashboard hesabı
   oluşturulur. Şifre yalnız Firebase Console/login ekranında girilir, Git'e veya
   sohbete yazılmaz. Yeni hesabın UID'si rol ataması için kullanılır.
2. Proje yöneticisi bu hesaba `{ operator: true }` custom claim'i tanımlar.
   Operator status/log okuyabilir; solenoidi açamaz ve admin alarm yetkisi almaz.
   Cihaz hesabına operator/admin eklenmez. RTDB rules herkese açılmaz.
3. Rol ataması yalnız yetkili Firebase Admin SDK ortamından yapılır. Aşağıdaki
   örnek mevcut claim'leri korur ve yanlışlıkla device hesabını yükseltmeyi reddeder:

```javascript
// Yetkili bir Admin SDK ortamında; UID'yi yeni dashboard hesabından al.
const user = await getAuth().getUser(dashboardUid);
if (user.customClaims?.device_id) throw new Error('Device hesabina dashboard rolu atanamaz');
await getAuth().setCustomUserClaims(dashboardUid, {
    ...user.customClaims,
    operator: true
});
```

4. Kullanıcı dashboard'dan çıkıp ayrı hesapla giriş yapar; böylece yeni claim'li
   token alınır. Rol client-side JavaScript ile verilemez.
5. Hosting yetkisi olan ortamda yerel public Firebase config doğrulanır ve yalnız
   hosting güncellenir. Bu komut mevcut public deployment'ı değiştirir; bu teşhis
   sırasında çalıştırılmadı:

```bash
cd /home/pipe/Smart_Safe/FIRMWARE/WEB/akilli-kasa-dashboard
firebase deploy --only hosting --project smartsafe-8f4f9
```

Bu makinede Firebase CLI çalıştırılabilir dosyası ve kullanılabilir CLI access
token bulunmadı; canlı rol/deploy işlemleri bu aşamada tamamlanamadı.

6. Kabul: operator hesabıyla status/log okumaları başarılı, ESP32 açıkken panel
   online, heartbeat kesilince 180 saniyeden sonra offline ve kilit bilinmiyor.
   Permission reddedilince açık yetki hatası görülmeli. Eski uzaktan açma düğmesi
   güncel deployment'ta bulunmamalı.

Kaynak: [Firebase custom claims ve Security Rules](https://firebase.google.com/docs/auth/admin/custom-claims).
