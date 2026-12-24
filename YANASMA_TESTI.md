# Otonom yanaşma: kurulum, yükleme ve test

Hazırlayan: Kerem Oda, 24.12.2026. Kod `kod/denge_robotu/yanasma.ino` içinde. Kod derlendi ama robotta henüz denenmedi. İlk denemeyi bu sırayla yapın.

## 1. Gerekenler

- IR alıcı kartı robota takılı olmalı: sol D34, orta D13, sağ D35, besleme 3V3, GND. Alıcılar robotun istasyona yanaşacak tarafına bakmalı.
- İstasyonun IR vericisi çalışıyor olmalı. Robot şu kodları istasyon sayar: adres 0x10, komut 0x45, 0x46 ya da 0x47.
- **Şarj algılama bağlantısı.** Robot istasyona oturduğunu bununla anlıyor. Kontak tipi fark etmez (pogo pin, bakır levha), robota gelen şarj artısını ölçüyoruz:
  - Robot tarafındaki şarj kontağının artısı (rölenin ve sigortanın **önü**, istasyondan 5 V gelen nokta) → **10 kΩ** → ESP32 **VP (GPIO36)** pini
  - VP pini → **18 kΩ** → GND
  - 5 V gelince VP'de yaklaşık 3.2 V olur. Robot 3.5 V üstü kontak gerilimini "kontakta" sayar.
  - Bu bağlanmazsa yanaşma yine çalışır ama robot kontağa değdiğini anlamaz. İlerlemeye çalışır, süre dolunca (90 s) durur.
  - Bağladıktan sonra `kod/denge_robotu/config.h` içinde `SARJ_ALGILAMA_BAGLI = false;` satırını `true` yapın. Bu sadece mobil uygulamaya şarj bilgisinin gitmesi için.

## 2. Kodu robota yükleme

1. GitHub'dan depoyu indirin: github.com/kerembt/CDTP_Denge_Robotu > Code > Download ZIP (ya da GitHub Desktop ile çekin).
2. Arduino IDE'de `kod/denge_robotu/denge_robotu.ino` dosyasını açın. Klasördeki diğer dosyalar sekme olarak kendisi açılır.
3. Kart desteği: Boards Manager'da **esp32 by Espressif Systems 2.0.17** kurulu olmalı. 3.x sürümüyle derlenmez.
4. Tools menüsünde şunları seçin. Bunlar önemli, farklı olursa robotun kayıtlı ayarları silinebilir:
   - Board: **ESP32 Dev Module**
   - Partition Scheme: **Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)**
   - Flash Mode: **DOUT**, Flash Frequency: **40MHz**
   - Upload Speed: **115200**
   - Erase All Flash Before Sketch Upload: **Disabled**
5. ESP32'yi USB-C kabloyla bilgisayara takın, Port olarak çıkan COM'u seçin (sürücü: CP2102). Robotun anahtarı kapalı olabilir, USB kartı besler.
6. Upload'a basın. "Connecting..." yazınca gelmezse ESP32 üzerindeki BOOT tuşuna basılı tutun.
7. Yükleme bitince Serial Monitor'ü 115200 baud ile açın, `liste` yazın. kp 0.16, kd 0.003, enk_tur 1312, teker_cap 0.065 görünmeli. Farklıysa `kod/robot_ayarlari_GUNCEL.txt` içindeki değerleri `set <ad> <deger>` ile girip `kaydet` yazın. Bu sürümde varsayılan değerler de bizim robotunkiyle aynı yapıldı.

Kablosuz yükleme de mümkün (`kod/guncelle/robot_guncelle_COM11.bat`), ama robotun Bluetooth'u o bilgisayarla eşleşmiş olmalı. USB daha kolay.

## 3. Test sırası

Her adımda robotun yanında durun. Yanaşma sırasında herhangi bir sorun olursa seri ekrana `dur` yazın ya da telefondan DUR'a basın, ya da robotu tutun (30° eğilince motorlar kesilir).

1. **Alıcı testi (robot dururken).** Seri ekrana `test ir` yazın. Verici karşıdayken üç alıcı da paket almalı, alt satırda hangi koddan (0x45, 0x46, 0x47) kaç paket geldiği yazar. Enter ile bitirin.
2. **Kontak testi.** İstasyonun 5 V'unu kontaklara elle değdirin, `durum` yazın. Son satırda "sarj girisi ... V (kontakta)" görünmeli. 3.5 V'un altındaysa bölücüyü kontrol edin.
3. **Yanaşma.** Robotu istasyona 30 cm uzağa, yaklaşık karşısına koyun. BOOT tuşuyla dengeye alın. Seri ekrana `yanas` yazın ya da telefondaki kumanda sayfasında **İSTASYONA GİT**'e basın.
   - Robot saniyede bir şöyle bir satır yazar: `yanas YAKLAS sol 4.0 orta 4.0 sag 3.5 paket/s hata -0.06 sarj hayir`
   - Sırası: ARA (sinyal yoksa yerinde sola döner) → HIZALA (istasyona döner) → YAKLAS (yavaşça ilerler) → YERLESTI (kontakta durur).
4. **Çıkış.** Yerleşince `cik` yazın ya da **İSTASYONDAN ÇIK**'a basın. Robot 0.3 m geri gider.

## 4. Ayarlanabilecekler

Hepsi `set <ad> <deger>` ile değişir, `kaydet` ile kalıcı olur.

| Ayar | Varsayılan | Ne zaman değiştirilir |
|---|---|---|
| yn_yon | 1 | Kontaklar ve alıcılar robotun **arkasındaysa** -1 yapın, robot istasyona geri geri yaklaşır. |
| yn_ters | 1 | Robot istasyonun tersine dönüyorsa -1 yapın (sol ve sağ alıcı ters takılmış ya da alıcılar arkada). |
| yn_hiz | 0.25 | Yaklaşma hızı, tur/s (yaklaşık 5 cm/s). Kontağa sert çarpıyorsa düşürün, çok yavaşsa artırın. |
| yn_ara | 0.15 | Arama dönüş hızı. Sinyali kaçırıp dönüp duruyorsa düşürün. |
| yn_kp | 0.4 | Yaklaşırken yön düzeltme kazancı. Sağa sola salınıyorsa düşürün, istasyonu ıskalıyorsa artırın. |
| yn_sure | 90 | Bu kadar saniyede yerleşemezse durur. |
| yn_cik_m | 0.3 | Çıkışta gidilecek mesafe (m). |

## 5. Sonuçları bildirin

Seri ekrandaki "yanas ..." satırlarını kopyalayıp Kerem'e gönderin. Özellikle robot hangi durumda takıldı, paket sayıları ne kadardı, kontakta "evet" oldu mu.
