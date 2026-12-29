# Şartname karşılaştırması

29.12.2026. Şartname v14 ile bu depodaki kod ve bilinen donanım durumu karşılaştırıldı.
"Kodda var" yazanlar bilgisayardaki fizik modelinde denendi, robotta henüz denenmedi.

## Puanlanan testler

| Madde | İstenen | Durum | Kalan iş |
|---|---|---|---|
| Ö1-1 | 30 s dengede durma | Kodda var, robot dengede duruyor | İlaç kutusuyla süre ölçülecek |
| Ö1-2, Ö1-3 | 1 m ileri, 1 m geri, 3 s durma | Kodda var (iki kez 0,5 m) | Kutuyla ölçülecek |
| Ö1-4 | +10 ve -10 dereceden 10 s içinde toparlanma | Kodda var (20 dereceye kadar başlıyor) | İki yönde denenecek |
| Ö2 | Eldivenle 5 komut, 2 s içinde tepki, 0,5 m ve 90 derece | Kodda var | Eldiven robotla denenecek, MAC adresi doğrulanacak |
| Ö3-1 | İnsan yönlendirmesi olmadan istasyonu bulma | 29.12'de eklendi: `yn_oto` | Yanaşma oturunca açılacak |
| Ö3-2 | Kendi yön ve hızıyla yerleşme | Kodda var | Robotta denenecek |
| Ö3-3 | 5 s içinde şarj, donanım ışığı | Şarj devresinin işi | Işık şarj devresinden yanmalı |
| Ö3-4 | Çekince 2 s'de sönme, koyunca 5 s'de yanma | Şarj devresinin işi | Denenecek |
| Ö4 | 1 Hz şarj ve eğim, kamera, otomatik sonuç | Robot veriyi gönderiyor | Pil ve şarj ölçüm dirençleri takılmalı, uygulama ayrıca kontrol edilmeli |
| Ö5 | Dört kez kesintisiz tam görev | Parçalar kodda var | Bütün sistem birlikte denenecek |

## Diğer zorunlu maddeler

| Madde | Durum |
|---|---|
| 4.3 Yerleşince motorlar durmalı | Eksikti, 29.12'de eklendi (`yn_kapat`) |
| 4.1 Eldiven açıkken de otonom yerleşme | Eldivenin DUR'u yanaşmayı iptal ediyordu, düzeltildi |
| 4.1 Fiziksel motor durdurma | **Eksik.** Acil stop takılmalı (README bölüm 7) |
| 4.1 BMS | Alındı, pakete takılı olduğu doğrulanmalı |
| 4.1 Motor hattında sigorta | Var. Şarj modülünden +12V hattına giden kabloda sigorta yok |
| 4.1 Finalde kod ve ayar değişmez | Ayarlar final öncesi `kaydet` ile yazılmalı |
| 5.1 Telefondan komut yok | Kumanda sayfası testte kullanılmamalı |

## Motorların kesilmesi nasıl çalışıyor

1. Robot kontağa değince istasyona doğru yavaşça eğilir. Denge robotu değdiği anda biraz geri seker, o yüzden kesintisiz kontak beklenmez.
2. Hem eğik hem hareketsiz 0,6 s kalırsa gövdesi istasyona dayanmıştır, motor sürücülerinin EN hattı kapatılır.
3. Dört denemede yaslanamazsa motorlar kesilmez, robot dengede bekler.
4. Robot elle çekilirse motorlar kapalı kalır. Eldivenle istasyonun ters yönüne 1 s komut ya da `cik` robotu doğrultup uzaklaştırır.

## İstasyon için gerekenler

Fizik modelinden çıkan sonuçlar. Robotun ağırlığı ve sürtünmesi tahmini girildi, o yüzden yön göstericidir.

- Robotun dayandığı yer teker aksından en az 10 cm yukarıda olmalı. 5 cm'de motor kesilince robot çoğu denemede devrildi, 12 cm'de hiç devrilmedi.
- Kontak yayı çok yumuşak olmamalı, robotun ağırlığını yay değil sabit bir yüzey taşımalı.
- Bakır plakalar geniş olmalı (en az 6 cm) ya da istasyonda robotu ortalayan V şeklinde kılavuz olmalı. Kaçan denemelerin çoğu yana kaymadandı.

## Final günü ayarları

- `set yn_oto 8` ve `kaydet`: robot dengede, istasyonu görüyor ve 8 saniye hareketsizse yanaşmaya kendisi başlar.
- Bu açıkken Ö1 ve Ö2 testlerinde istasyonun IR vericisi kapalı olmalı, yoksa robot 30 s denge testinin ortasında istasyona gitmeye kalkar.

Not (29.12.2026): Ö3 testinde robot istasyonun 30 cm yarıçaplı, 90 derecelik bölgesinden başlıyor. Şartnamede yanaşmanın kendisi için süre sınırı yok, yalnız doğru yerleştikten sonra şarj en geç 5 s içinde başlamalı.
