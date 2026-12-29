# Denge ve hareket kontrolü (İP4)

Sorumlu: Kerem Oda (KOM). Son güncelleme: 29.12.2026 (yeni yanaşma birleştirildi).

Bu belge robotun denge yazılımını, ayarın nasıl yapıldığını, ölçülen değerleri ve karşılaşılan sorunları anlatır. Sonuç raporunun kontrol ile ilgili kısımları (2.1, 3.1.2, 3.2, 4.3) buradan yazılabilir. Kablolama için `README.md`, güncel bağlantılar ve tarihli notlar için `BAGLANTI_DURUMU.md`, kodun kendisi için `kod/denge_robotu` klasörüne bakın.

## 1. Genel yapı

Robotun beyni ESP32. Eğimi MPU6050, teker dönüşünü motorların enkoderleri ölçüyor. ESP32 iki BTS7960 sürücüye PWM veriyor, sürücüler JGB37-520 motorları çeviriyor.

Kontrol iç içe iki döngüden oluşan bir cascade PID:

- **Eğim kestirimi (200 Hz):** İvmeölçerden hesaplanan açı ile jiroskop hızı tümleyici filtreyle birleştiriliyor (α = 0.98). İvmeölçer uzun vadede doğru ama gürültülü, jiroskop anlık doğru ama zamanla kayıyor.
- **İç döngü, açı PID (200 Hz):** Ölçülen eğim ile hedef eğim arasındaki farktan motor gücünü (−1 ile +1 arası) hesaplıyor.
- **Dış döngü, hız PI (50 Hz):** İki tekerin ortalama hızı ile istenen hız arasındaki farktan iç döngünün hedef eğimini hesaplıyor. Robot ileri kaçıyorsa biraz geriye eğilmesi isteniyor, böylece yerinde duruyor. Hedef eğim ±10° ile sınırlı, integral birikmesine de sınır var.
- **Yön döngüsü, PI (50 Hz):** Sağ ve sol teker hızı arasındaki farkı düzeltiyor. Çıkışı iki motora zıt işaretle ekleniyor (±0.3 sınırlı).

Motor gücü motora verilmeden önce iki düzeltmeden geçiyor:

- **Ölü bölge telafisi:** Motorlar belli bir gücün altında dönmüyor. Her motor ve yön için ayrı ölçülen bir taban güç ekleniyor.
- **Pil gerilimi telafisi:** Güç 12 V / pil gerilimi oranıyla ölçekleniyor, pil boşaldıkça davranış değişmesin diye. Pil ölçüm bölücüsü henüz bağlı olmadığı için şu an etkisiz.

## 2. Ölçülü hareket

Eldivenden ya da telefondan gelen komutlar sabit bir hız yerine ölçülü harekete çevriliyor (şartname Ö2):

- İleri ve geri: 0.5 m. 65 mm teker için bu 2.45 teker turu demek.
- Sola ve sağa: 90°, yerinde dönüş. İki teker arası 240 mm.
- Hız hedefe yaklaşırken yavaşlıyor, hız ve dönüş değişimi rampayla yapılıyor (2 tur/s² ve 1 tur/s²).
- Hareket bitince robot dengede bekliyor. Dur komutu hareketi her an kesiyor.

Telefondan verilen ileri komutunda robot kayıtlara göre 0.50 m gidip durdu.

## 3. Güvenlik kontrolleri

| Durum | Robotun tepkisi |
|---|---|
| Eğim 30°'yi geçti | Motorlar kesilir. Gövde 45°'de yere değiyor, 30°'den sonra toparlanamıyor. |
| İki teker 1 s boyunca aynı yönde 4 tur/s üstünde döndü | Robot kaldırılmış sayılır, motorlar kesilir. |
| IMU art arda 5 kez okunamadı | Motorlar kesilir. Tek hatalı okumada kesilmiyor. |
| Teker hızı ölçümü 8 tur/s'yi geçti | Ölçüm atılır, önceki değer kullanılır. Motor en fazla yaklaşık 5.5 tur/s dönebiliyor. |
| Başlangıçta eğim 20°'den fazla | Denge başlamaz. |
| Eldivenden 1 s komut gelmedi ya da telefon bağlantısı koptu | Robot durur, dengede kalır. |
| ESP32 sinyal vermiyor (açılış, çökme) | Sürücülerin EN hattı 10k ile toprağa çekili, motorlar kapalı kalır. |

Acil stop butonu sürücülerin EN hattına NC kontakla bağlanacak. Yazılımdan bağımsız olarak motorları keser.

## 4. Ölçülen değerler

| Büyüklük | Değer | Not |
|---|---|---|
| Teker turu başına enkoder sayımı | 1312 (sol), 1313 (sağ) | Elle bir tur çevrilerek ölçüldü. |
| Teker çapı | 65 mm | |
| İki teker arası | 240 mm | |
| Denge noktası (ofset) | 0.13° | Robot dik tutulurken IMU'nun okuduğu açı. |
| Motorun dönmeye başladığı güç | Sol ileri 0.100, sağ ileri 0.155, sol geri 0.130, sağ geri 0.185 | Güç yavaşça artırılıp enkoder ilk saydığında okundu. |
| Yere yatma açısı | Ön +44.75°, arka −45.97° | Devrilme sınırı buna göre 30° seçildi. |
| Duruşta eğim | Yaklaşık ±1.5° | Robot yerinde ileri geri hafifçe sallanıyor. |
| Kablosuz yazılım yükleme | 1.6 MB, 89-96 s | Bluetooth seri port, MD5 ile doğrulanıyor. |

## 5. Ayar süreci ve son değerler

Ayar robot yerdeyken, seri ekrandan canlı veri izlenerek yapıldı. Ayarlar Bluetooth ile değiştirilip robotun hafızasına kaydediliyor.

1. İlk denemede sadece açı döngüsü açıktı (kp 0.08, kd 0.0015). Robot önce dengede durur gibi yapıp sonra bir yöne hızlanarak kaçtı.
2. Hız döngüsü açıldı, kp 0.13'e çıktı. Robot geriye kaçmaya devam etti. Sebebi enkoderden gelen yanlış hız değerleriydi (bkz. 6. bölüm).
3. kd 0.004'te robot titredi, 0.0025'e düşürüldü. Sonra itmelere daha iyi karşılık vermesi için kp 0.16, kd 0.003 yapıldı.
4. Vurunca uzağa kaçtığı için hız döngüsü güçlendirildi (vkp 2'den 3'e, vki 0.5'ten 1'e), en büyük hedef eğim 5°'den 7°'ye çıktı.
5. Sol teker sağdan yaklaşık %15 hızlı dönüyordu (0.28 ve 0.24 tur/s). Yön döngüsü güçlendirilince (tkp 0.05'ten 0.2'ye, tki 0.1'den 0.4'e) hızlar eşitlendi (0.20 ve 0.20 tur/s).
6. Duruşta ileri geri sallanmayı azaltmak için vki 0.6'ya indi, sert itmelerde toparlansın diye en büyük hedef eğim 10° oldu.
7. Duruştaki tık tık sesini azaltmak için ölü bölge telafisi ölçülen değerlerin %40'ından %20'sine indi.

Son değerler (`kod/robot_ayarlari_GUNCEL.txt`):

| Ayar | Değer | Ayar | Değer |
|---|---|---|---|
| kp (açı P) | 0.16 | vkp (hız P) | 3 |
| ki (açı I) | 0 | vki (hız I) | 0.6 |
| kd (açı D) | 0.003 | max_egim | 10° |
| tkp (yön P) | 0.2 | tki (yön I) | 0.4 |
| alfa (filtre) | 0.98 | ölü bölge | sol 0.02/0.026, sağ 0.031/0.037 |

Planda PID'den sonra LQR denemesi de vardı. Ayar beklenenden uzun sürdüğü için LQR denenmedi.

## 6. Karşılaşılan sorunlar ve çözümler

| Sorun | Sebep | Çözüm |
|---|---|---|
| IMU hiç bulunamadı | Shield'in G/V/S pin sıraları I2C için güvenilir değildi. | SDA ve SCL kabloları ESP32'nin doğrudan bağlı siyah pin yuvalarına alındı. |
| Motorlar dönünce "IMU okunamadı" hatası ve motorların kesilmesi | Motor gürültüsü ve uzun kablo yüzünden ara ara tek okuma kaçıyor. | I2C hızı 400 kHz'ten 100 kHz'e indi, motorlar art arda 5 hatada kesilecek şekilde değişti. |
| Robot geriye doğru kaçıyordu | Yük altında enkoderden 23-60 tur/s gibi imkânsız hız değerleri geliyordu. | 8 tur/s üstündeki ölçümler atılıyor. Sonrasında 4 hatalı örnek sayıldı, kaçma bitti. |
| Robot kendi etrafında hafif dönüyordu | Sol ve sağ motor farklı güçte dönmeye başlıyor, yön döngüsü zayıftı. | Motor başına ölü bölge telafisi, yön kazançları artırıldı. |
| Havaya kaldırınca tekerler tam hızda dönüyordu | Robot yere değmeyince denge döngüsü durmadan güç veriyor. | Kaldırılma algılama eklendi. |
| Devrilince robot yere sert çarpıyordu | Motorlar ancak 40°'de kesiliyordu. | Yere yatma açısı ölçüldü, sınır 30° yapıldı. |
| Her ayarda kablo takmak gerekiyordu | Robot USB kablosu takılıyken dengeye alınamıyor. | Ayar ve yazılım yükleme Bluetooth üzerinden yapılıyor. |
| Duruşta tık tık sesi | Yön değiştirirken dişli boşluğu kapanıyor, ölü bölge telafisi ani güç veriyor. | Telafi yarıya indirildi. Ses azaldı, tamamen gitmedi. |

## 7. Planda olmayan eklemeler

- **Telefon kumandası:** `kumanda/index.html`, adres kerembt.github.io/CDTP_Denge_Robotu/kumanda. Telefonun tarayıcısından BLE ile ileri, geri, sola, sağa ve dur komutu veriyor, robottan eğimi okuyor. iPhone'da Bluefy, Android'de Chrome ile açılıyor. Eldiven hazır olmadan hareket testleri için yapıldı.
- **Bluetooth ile ayar ve yazılım yükleme:** `kod/guncelle/robot_guncelle_COM11.bat`. Arduino IDE'de Sketch > Export Compiled Binary ile çıkan dosyayı robota Bluetooth üzerinden yüklüyor.
- **IR alıcı okuma:** Üç alıcıdan istasyonun kodlu sinyali sayılıyor, seri ekranda `test ir` ile görülüyor. Ayrıntı `kod/ir_modulu/OKU.md`.
- **Otonom yanaşma:** `kod/denge_robotu/yanasma.ino`. Robot dengedeyken `yanas` komutuyla ya da telefondaki İSTASYONA GİT tuşuyla başlıyor. İki yöntem var. V7'de robot yerinde bir tur dönüp IR haritası çıkarıyor, durarak ölçüp sol ve sağ alıcıyı dengeliyor, üç alıcı birlikte görünce ilerliyor. Hizalanamazsa kenar yöntemine geçiyor: sol ve sağ alıcının istasyonu birlikte gördüğü aralığın iki kenarını enkoderle ölçüp ortasına dönüyor. Kontağa değince istasyona yaslanıp motorları kesiyor. Şartname karşılaştırması `SARTNAME_KONTROL.md` içinde. Birleşik sürüm (29.12.2026) derlendi, robotta henüz denenmedi. Kurulum ve test sırası `YANASMA_TESTI.md` içinde.

## 8. Rapora nereden ne alınır

| Rapor bölümü | Bu belgede |
|---|---|
| 2.1 Uygulanan çözümler ve sorunlar | 5. ve 6. bölüm |
| 3.1.2 Alt sistemler (denge robotu, güç) | 1. bölüm, ayrıntı `README.md` |
| 3.1.3 Arayüzler (telefon, bilgisayar) | 7. bölüm |
| 3.2 Çalışma prensibi, hata durumları | 1., 2. ve 3. bölüm |
| 4.3 Prototip ve test sonuçları | 4. ve 5. bölüm |
| Görev dağılımı (Kerem Oda) | Gövde ve parça yerleşimi, güç dağıtımı ve sinyal kablolaması, denge yazılımı ve ayarı, güvenlik kontrolleri, Bluetooth ile ayar ve yükleme, telefon kumandası, IR okuma yazılımı, GitHub deposu |

Şartname testleri (Ö1) için henüz kayıtlı bir ölçüm yok. Testler robot üzerinde ilaç kutusuyla, video kaydıyla yapılacak.

## Kara kutu

- Robot dengedeyken son 40 saniyeyi saniyede 20 kez kaydeder. Durunca (BOOT, devrilme, istasyon) karta yazar. Son 10 kayıt saklanır, güç kesilince silinmez.
- Okumak için: robot dururken USB'yi tak, `kod/guncelle/robot_kutu.bat` çalıştır. Son 4 kayıt `son_kutu.log` dosyasına yazılır. Seri ekrandan `kutu`, `kutu 1` de olur.
