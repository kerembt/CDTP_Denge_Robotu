# ÇDTP Denge Robotu – Güncel Bağlantı Durumu (kod yazan oturum için)

Tarih: 05.12.2026 · Kaynak: Kerem ile kablolama sohbeti (01–03.12.2026)

**Önemli:** Bu liste, robotun **planlanan** bağlantısıdır ve Kerem'in sohbette "yaptık" dediği adımlarla güncellendi. Robotun üstünde ölçüp doğrulanmadı. Emin olunmayan her şeye **bilinmiyor** yazıldı. Kodda pin kullanmadan önce robotta bir kez kontrol edin.

---

## 1) ESP32 (30 pinli DevKit + shield) pin tablosu

Kablo renkleri (jumper renkleri) bilinmiyor. Sadece motorun kendi tel renkleri biliniyor.

| Pin | Neye bağlı |
|---|---|
| EN | boş |
| VP (GPIO36) | Şarj algılama bölücüsü (10k/18k orta noktası) – **planlandı, bağlı olup olmadığı bilinmiyor** |
| VN (GPIO39) | Pil ölçüm bölücüsü (100k/27k orta noktası) – **planlandı, bağlı olup olmadığı bilinmiyor** |
| D34 | Sol IR alıcı (TSOP38238) OUT – **planlandı, takılı olduğu bilinmiyor** |
| D35 | Sağ IR alıcı (TSOP38238) OUT – **planlandı, takılı olduğu bilinmiyor** |
| D32 | Sol motor enkoder **sarı** teli (A) |
| D33 | Sol motor enkoder **yeşil** teli (B) |
| D25 | Sol sürücü RPWM |
| D26 | Sol sürücü LPWM |
| D27 | Sağ sürücü RPWM |
| D14 | Sağ sürücü LPWM |
| D12 | boş |
| D13 | boş |
| GND (VIN yanındaki) | Regülatör (LM2596) OUT− |
| VIN | Regülatör (LM2596) OUT+ (ölçülen: 5.1 V) |
| D23 | IMU INT – **isteğe bağlıydı, takılıp takılmadığı bilinmiyor** |
| D22 | IMU SCL |
| TX0 | boş (USB seri) |
| RX0 | boş (USB seri) |
| D21 | IMU SDA |
| D19 | Sağ motor enkoder **yeşil** teli (B) |
| D18 | Sağ motor enkoder **sarı** teli (A) |
| D5 | boş |
| TX2 (GPIO17) | boş |
| RX2 (GPIO16) | boş |
| D4 | EN hattı (dört EN telinin birleşimi). Acil stop şu an yok, doğrudan bağlı. |
| D2 | boş |
| D15 | boş |
| GND (3V3 yanındaki) | Sinyal GND Wago'su |
| 3V3 | 3.3V Wago'su |

Not: Planda sol/sağ ataması yukarıdaki gibi. Hangi fiziksel tekerleğin "sol" sayıldığı **bilinmiyor** (bkz. madde 4).

---

## 2) Wago'lar (4 × Wago 221-415, 5 delikli)

Delik numarası önemli değil (aynı Wago'nun 5 deliği ortak). Kerem kabloları yerleşime göre deliklere dağıttı, hangi deliğe ne girdiği **bilinmiyor**. Aşağıdakiler her Wago'ya giren kablolardır.

**+12V Wago'su (anahtardan sonra)**
- Açma/kapama anahtarının çıkışı
- Sol sürücü B+
- Sağ sürücü B+
- 2A sigorta → regülatör IN+
- Voltmetre + ve 100k direnç – **bağlı olup olmadığı bilinmiyor**

**Güç GND Wago'su (kalın eksiler)**
- Pil XT30 −
- Sol sürücü B−
- Sağ sürücü B−
- Regülatör IN−
- Şarj modülü OUT− – **şarj modülü henüz bağlı değil** (bkz. madde 8)
- Voltmetre − ve 27k direnç – **bilinmiyor**
- Motorlardan birinin siyah teli **burada olabilir** (bkz. madde 4)

**3.3V Wago'su (ESP32'nin 3V3 pininden)**
- ESP32 3V3
- Sol sürücü VCC
- Sağ sürücü VCC
- Sol motor mavi
- Sağ motor mavi
- IMU VCC
- Sol + sağ IR alıcı VS – **bilinmiyor**

**Sinyal GND Wago'su**
- ESP32 GND (3V3 yanındaki)
- Sol sürücü GND (pin)
- Sağ sürücü GND (pin)
- IMU GND
- Motor siyah telleri (en az biri; diğeri güç GND'de olabilir)
- EN hattının 10k direncinin alt bacağı
- Sol + sağ IR alıcı GND – **bilinmiyor**

Bütün GND'ler elektriksel olarak ortaktır (sürücünün pin GND'si kartta B−'ye, regülatörün IN− ve OUT− uçları kendi içinde bağlı).

---

## 3) BTS7960 sürücüler

| Sürücü pini | Sol sürücü | Sağ sürücü |
|---|---|---|
| RPWM | ESP32 D25 | ESP32 D27 |
| LPWM | ESP32 D26 | ESP32 D14 |
| R_EN | EN birleşimi → D4 | EN birleşimi → D4 |
| L_EN | EN birleşimi → D4 | EN birleşimi → D4 |
| R_IS | boş | boş |
| L_IS | boş | boş |
| VCC | 3.3V Wago'su | 3.3V Wago'su |
| GND (pin) | Sinyal GND Wago'su | Sinyal GND Wago'su |
| B+ | +12V Wago'su | +12V Wago'su |
| B− | Güç GND Wago'su | Güç GND Wago'su |
| M+ | Sol motor kırmızı | Sağ motor kırmızı |
| M− | Sol motor beyaz | Sağ motor beyaz |

Akım ölçümü (R_IS / L_IS) kullanılmıyor. Motor ileri dönüş yönü (RPWM mi LPWM mi ileri) **bilinmiyor**, testte belirlenecek. Ters dönen tekerlek kodda düzeltilecek diye anlaşıldı.

---

## 4) Motorlar (JGB37-520, 6 tel)

| Tel | Sol motor | Sağ motor |
|---|---|---|
| Kırmızı | Sol sürücü M+ | Sağ sürücü M+ |
| Beyaz | Sol sürücü M− | Sağ sürücü M− |
| Mavi (enkoder VCC) | 3.3V Wago'su | 3.3V Wago'su |
| Siyah (enkoder GND) | GND Wago'su* | GND Wago'su* |
| Sarı (enkoder A) | ESP32 D32 | ESP32 D18 |
| Yeşil (enkoder B) | ESP32 D33 | ESP32 D19 |

\* Siyah teller birbirinden uzak olduğu için biri sinyal GND, diğeri güç GND Wago'suna takılmış olabilir. Hangisinin nerede olduğu **bilinmiyor**. Enkoder telleri 20 AWG ile uzatıldı (planlandı).

**Robotun önü:** **bilinmiyor.** Öneri "IR alıcıların baktığı taraf ön" idi ama kesinleşmedi. Sol/sağ: robotun arkasından öne bakınca soldaki tekerlek "sol motor" olacaktı, sürücülere "SOL/SAĞ" bandı yapıştırılması önerildi. Yapılıp yapılmadığı **bilinmiyor**.

Enkoder çözünürlüğü (darbe/tur) ve dişli oranı bu belgede yok, **bilinmiyor**.

---

## 5) EN hattı

- Sol R_EN + Sol L_EN jumper uçları birbirine bükülü → tek uç
- Sağ R_EN + Sağ L_EN jumper uçları birbirine bükülü → tek uç
- İki uç + 10k direncin üst bacağı + ESP32'ye giden kablo birleşiyor (bükme, mümkünse lehim, makaron)
- **ESP32 D4**'e gidiyor. Acil stop şu an takılı değil, araya sonra girecek (NC kontak, D4 ile birleşim arasına).
- **10k direnç**: bir bacağı EN birleşiminde, diğer bacağı sinyal GND Wago'sunda (pull-down)

Kod için: **D4 HIGH = sürücüler etkin, LOW = ikisi de kapalı.** Açılışta D4 LOW kalmalı.

---

## 6) IMU (MPU6050 / GY-521)

| IMU pini | Nereye |
|---|---|
| VCC | 3.3V Wago'su |
| GND | Sinyal GND Wago'su |
| SDA | ESP32 D21 |
| SCL | ESP32 D22 |
| INT | ESP32 D23 – **takılıp takılmadığı bilinmiyor** |
| AD0 | boş → I²C adresi 0x68 |
| XDA, XCL | boş |

Yeri: alt kat. **Kartın yönü (X oku öne mi yana mı) bilinmiyor.** Plan "X ekseni ileri" idi ama yapıldığı doğrulanmadı. Kodda denge ekseni (pitch) seçilmeden önce kart elle eğilip hangi eksenin değiştiğine bakılmalı.

---

## 7) Güç yolu

```
Pil 3S (XT30) +  ──●── 5A/7.5A sigorta ── Anahtar ── +12V Wago'su
                   │
                   └── 5A sigorta ── Şarj modülü OUT+   (henüz bağlı değil)

Pil XT30 − ─────────────────────────────── Güç GND Wago'su

+12V Wago'su ── 2A sigorta ── LM2596 IN+      LM2596 OUT+ (5.1 V) ── ESP32 VIN
Güç GND Wago'su ────────────── LM2596 IN−      LM2596 OUT− ───────── ESP32 GND (VIN yanı)
```

- Ana hat sigortası: ilk denemede 5A, sonra 7.5A önerildi. **Şu an hangisi takılı, bilinmiyor.**
- Pille mi adaptörle mi çalıştığı **bilinmiyor**. Pil 3S Li-ion (3 × INR18650A28 + A0703 BMS): tam dolu 12.6 V, boş ~9.9 V.
- LM2596 çıkışı 5.1 V'a ayarlandı (Kerem ölçtü).
- **Pil ölçüm bölücüsü** (100k üst, 27k alt, orta nokta → VN/GPIO39, 12.6 V → 2.68 V): planlandı, **bağlı olduğu bilinmiyor.** Kodda kullanmadan önce sorun.
- **Şarj algılama bölücüsü** (10k üst, 18k alt, orta nokta → VP/GPIO36, 5 V → 3.2 V): planlandı, **bağlı değil** (şarj modülü takılı değil).

---

## 8) Şu an takılı olmayan parçalar

Kesin olarak takılı değil:
- Acil stop butonu (EN hattı doğrudan D4'e bağlı)
- Şarj modülü (A0831) ve 5A şarj sigortası

Takılı olduğu **bilinmiyor** (sohbette bağlandığı söylenmedi):
- Voltmetre (A0926)
- Pil ölçüm bölücüsü (100k/27k → VN)
- Şarj algılama bölücüsü ve pogo pin (10k/18k → VP)
- İki IR alıcı (TSOP38238 → D34, D35)
- IMU INT teli (D23)
- Röle ve mikroşalter (planda yeri yoktu)

---

## 9) GitHub README'den (kerembt/CDTP_Denge_Robotu) farklar

| README'de | Gerçek durum |
|---|---|
| Acil stop D4 ile EN birleşimi arasında | Acil stop takılı değil, EN birleşimi doğrudan D4'e bağlı |
| İki motor siyah teli sinyal GND Wago'sunda | Biri sinyal GND, diğeri güç GND Wago'sunda olabilir (bilinmiyor) |
| Wago'larda delik numaraları belirli | Delikler yerleşime göre karışık dağıtıldı, numara yok |
| Ana sigorta 7.5A | İlk test için 5A önerildi, şu an hangisi takılı bilinmiyor |
| Regülatör 5.0 V | Ölçülen 5.1 V (uygun) |
| Şarj modülü, voltmetre, bölücüler, IR alıcılar bağlı | Şarj modülü yok, diğerleri bilinmiyor |
| IMU X ekseni ileri | Doğrulanmadı |
| Robotun önü IR alıcıların baktığı taraf (öneri) | Kesinleşmedi |

---

## 10) 08.12.2026 ilk açılış ve test sonuçları

Kod: Eyüp'ün `robot/denge_robotu` kodu (08.12 sürümü), `kod/denge_robotu` klasöründe. Arduino IDE, esp32 2.0.17, ESP32 Dev Module, Minimal SPIFFS (OTA), DOUT, 40 MHz, 115200.

Koddaki tek değişiklik: `imu.cpp` içinde I2C hızı 400 kHz yerine 100 kHz.

Donanımda yapılanlar:
- IMU SDA ve SCL kabloları shield'in G/V/S sırasından çıkarılıp ESP32'nin yanındaki siyah dişi pinlere (D21, D22) takıldı. G/V/S sırasında IMU hiç görünmüyordu.
- EN birleşimi (4 EN kablosu + 10k) bir jumper ile D4'e bağlandı. Acil stop hâlâ yok.
- Röle ve şarj modülü elektrikçinin bağladığı gibi duruyor: pogo + 2A cam sigorta, röle NO, röle COM, şarj modülü VIN. Röle VCC pogo +, röle IN ve GND pogo −. ESP32'ye bağlı değil, istasyona oturunca kendisi çeker. Şarj modülü B+ ile +12V Wago'su, B− ile güç GND Wago'su.

Test sonuçları (ESP32 hafızasına kaydedildi):
- IMU: kimlik 0x70, imu_eksen ve imu_yon varsayılan doğru. Öne eğince +, arkaya eğince −.
- Enkoder: bir turda sol 1312, sağ 1313, ikisi de ileri yönde +. enk_tur = 1312 (Eyüp'ün motorlarında 4117, bizim motorlar 3 kat hızlı).
- Motor yönleri varsayılan doğru, iki teker de + güçte ileri dönüyor.
- Ölü bölge (dönmeye başladığı güç): sol ileri 0.100, sağ ileri 0.155, sol geri 0.130, sağ geri 0.185. Kaydedilen (yüzde 40): olu_sol 0.04, olu_sag 0.062, olu_sol_g 0.052, olu_sag_g 0.074.
- teker_cap = 0.065. iz (iki teker arası) henüz ölçülmedi.
- ofset = 0.13 derece.

İlk denge denemesi (kaydedilmedi, sadece RAM): kp 0.08, ki 0, kd 0.0015, vkp 0, vki 0, vff 0. `basla` sonrası "IMU okunamadi, motorlar kesildi" hatası geldi. Motorlar dönünce IMU okuması kopuyor. SDA/SCL kablolarının sağlam oturtulması ve motor kablolarından uzak geçirilmesi gerekiyor.

Bluetooth: robot CDTP_Denge adıyla eşleşti. Arduino IDE'de çalışan port COM8 (COM3, COM4, COM9 cevap vermiyor).

---

## 11) 08.12.2026 akşam: kod düzeltmeleri, denge ayarı, kablosuz güncelleme, telefon

Koddaki değişiklikler (`kod/denge_robotu`, Eyüp'ün koduna göre):
- `imu.cpp`: I2C 100 kHz.
- IMU okuma hatası: tek hatada değil, arka arkaya 5 hatada motorlar kesiliyor. Motorlar çalışınca ara ara tek okuma kaçıyordu.
- Enkoder süzgeci: 8 tur/s üstü teker hızı ölçümü atılıyor. Yük altında arada 23-60 tur/s gibi yanlış ölçümler geliyor, robotu geriye kaçırıyordu. `durum` çıktısında "atilan enkoder ornegi" sayılıyor.
- Kaldırılma algılama: iki teker de 1 saniye boyunca aynı yönde 4 tur/s üstünde dönerse robot kaldırıldı sayılıp motorlar kesiliyor.
- `config.h`: DEVRILME_ACISI 40 yerine 30 derece. Robot yerde yatarken ön 44.75, arka -45.97 derece ölçüldü.
- `config.h`: Bluetooth adı CDTP_Denge_GR43 (Eyüp'lerin robotuyla karışmasın diye).

Kablosuz güncelleme: Bluetooth üzerinden yükleniyor (17.12.2026 itibarıyla `kod/guncelle/robot_guncelle_COM11.bat`) (yaklaşık 90 saniye). Arduino IDE'de port robotun portundan (şimdi COM11) başka porta alınmalı, robot durmuş olmalı.

Robotta kayıtlı güncel ayarlar: `kod/robot_ayarlari_GUNCEL.txt`. Özet: kp 0.16, kd 0.003, vkp 3, vki 0.6, tkp 0.2, tki 0.4, max_egim 10, ölü bölge değerleri ölçülenin yüzde 20'si (olu_sol 0.02, olu_sag 0.031, olu_sol_g 0.026, olu_sag_g 0.037).

Durum: robot kendi kendine dengede duruyor, hafif vurunca toparlıyor, sert vuruşta kaçabiliyor. Dururken hafif tık tık sesi var (dişli boşluğu).

Telefon kontrolü: `kumanda/index.html`, adres kerembt.github.io/CDTP_Denge_Robotu/kumanda. iPhone'da Bluefy tarayıcısı, Android'de Chrome. İleri/geri 0.5 m, sola/sağa 90 derece. Test edildi, çalışıyor.

Hâlâ eksik: acil stop (elektrikçi takacak), pil ölçüm bölücüsü (pil 0.67 V görünüyor, bağlı değil).

---

## 12) 17.12.2026: Hasan'ın Wi-Fi izleme kodu ve İrem'in IR alıcıları

- Robot kodu artık Hasan'ın Wi-Fi izleme eklentisini içeriyor (ayrıntı `kod/WIFI_IZLEME_NOTU.md`). Robot `CDTP-ROBOT-GR43` Wi-Fi ağını açıyor.
- İrem'in IR devresi: istasyonda 1 IR LED (NEC, adres 0x10, komut 0x45, Arduino Uno), robotta 3 alıcı. Arduino üzerinde test edildi: üç kanal ayrı ayrı doğru, verici kapalıyken 0, 40 cm'de ve iki yanda 45 derecede yön doğru.
- Alıcılar ESP32'ye bağlandı (breadboard, siyah dişi pinler): turuncu 3V3, yeşil GND, yeşil (sol) D34, sarı (orta) D13, gri (sağ) D35. Besleme 3.3 V.
- Robot koduna IR okuma eklendi (`ir.cpp`, `ir.h`, kütüphanesiz NEC çözücü). Seri ekranda `test ir` 2 saniyede bir paket sayılarını ve yön kararını yazar. ESP32 üzerinde test edildi: karşıdan 8/8/7 paket "düz ileri", sol kapatılınca 0/7/7 "sağa dön".
- Robotun Bluetooth seri portu artık COM11 (Arduino'lar COM8 ve COM9'u aldı). Kablosuz güncelleme: `kod/guncelle/robot_guncelle_COM11.bat`.
- Proje klasörü Masaüstü\ÇDTP\CDTP_Denge_Robotu altına taşındı.
- Hâlâ eksik: otonom yanaşma yazılımı (istasyon hazır olunca), acil stop, pil ölçüm bölücüsü.

---

## 13) 29.12.2026: Bluetooth adı ve bağlantı kopması

- Bluetooth adı `denge_43` oldu. Telefon kumandasının yayını da aynı adı kullanıyor, önceden ayrı bir `CDTP-ROBOT` cihazı görünüyordu.
- Ad değişince bilgisayarda eski kayıtlar (CDTP_Denge, CDTP_Denge_GR43, CDTP-ROBOT) kaldırılıp `denge_43` yeniden eşleştirilmeli. Kerem'in bilgisayarında port COM10 (Bluetooth) ve COM7 (USB).
- Yükleme USB ile `kod/guncelle/robot_guncelle_USB.bat` üzerinden yapılır, portu kendisi bulur, robotun kayıtlı ayarları silinmez. Bağlantı testi için `kod/guncelle/bluetooth_test.bat` (yalnız durum okur, motor çalıştırmaz).
- Denge ayarı (robota kaydedildi): kd 0.002, olu_sol 0.045, olu_sag 0.07, olu_sol_g 0.058, olu_sag_g 0.083. Daha büyük kd ya da ölü bölge titreme yapıyor.
- Yanaşma: robot istasyonu gören tarafın tersine dönüyordu, `yn_ters` -1 yapıldı. Kenar yöntemiyle (`yn_v7` 0) istasyonun yönünü ölçtü ve 0,67 m ilerledi, sonra sinyal kesildi.
- Kopmaları azaltmak için telefon yayını seyreltildi ve seri portun yayın gücü artırıldı.
- `durum` artık kartın ne kadar süredir açık olduğunu, neden açıldığını ve kaç kez Bluetooth kopması olduğunu yazıyor. "BESLEME GERILIMI DUSTU" yazarsa sorun Bluetooth değil, kartın beslemesidir.
- Hâlâ kopuyorsa robotun Wi-Fi ağına bağlı telefonlar ayrılmalı. O da yetmezse `config.h` içinde `WIFI_IZLEME_ACIK = false` denenebilir (mobil uygulama o sürede bağlanamaz).
