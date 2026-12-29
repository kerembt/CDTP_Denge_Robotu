# Otonom yanaşma: kurulum, yükleme ve test

Hazırlayan: Kerem Oda, 24.12.2026. Kod `kod/denge_robotu/yanasma.ino` içinde. 29.12.2026 sürümü: elektrikçinin en son kullandığı V7 yanaşma, 25 Aralık'taki kenar ölçme yöntemi, IR parazit süzgeci ve şarj ölçümü denetimi birleştirildi. Birleşik sürüm derlendi ama robotta henüz denenmedi. Denemeyi bu sırayla yapın.

Eldiven açıkken de yanaşır. Eldivenin DUR'u yok sayılır, 0,5 saniye süren bir hareket komutu yanaşmayı iptal eder. İlk denemelerde yine de kapalı tutun.

## 1. Gerekenler

- IR alıcı kartı robota takılı olmalı: sol D34, orta D13, sağ D35, besleme 3V3, GND. Alıcılar robotun istasyona yanaşacak tarafına bakmalı.
- İstasyonun IR vericisi çalışıyor olmalı. Robot şu kodları istasyon sayar: adres 0x10, komut 0x45, 0x46 ya da 0x47.
- **Şarj algılama bağlantısı.** Robot istasyona oturduğunu bununla anlıyor. Kontak tipi fark etmez (pogo pin, bakır levha), robota gelen şarj artısını ölçüyoruz:
  - Robot tarafındaki şarj kontağının artısı (rölenin ve sigortanın **önü**, istasyondan 5 V gelen nokta) → **10 kΩ** → ESP32 **VP (GPIO36)** pini
  - VP pini → **18 kΩ** → GND
  - 5 V gelince VP'de yaklaşık 3.2 V olur. Robot 3.5 V üstü kontak gerilimini "kontakta" sayar.
  - Bu bağlanmazsa robot kontağa değdiğini ölçemez. İstasyona dayanıp 4-8 saniye ilerleyemeyince durur, şarjın başladığını ışıktan siz kontrol edersiniz.
  - `kod/denge_robotu/config.h` içinde `SARJ_ALGILAMA_BAGLI` şu an `true`, mobil uygulamaya şarj bilgisi gider. Bölücü takılı değilse `false` yapın, yoksa uygulama yanlış şarj bilgisi gösterebilir.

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

Derlenmiş dosya hazırsa (Arduino IDE'de Sketch, Export Compiled Binary) USB için `kod/guncelle/robot_guncelle_USB.bat` dosyasına çift tıklamak yeter, portu kendisi bulur. Kablosuz yükleme de mümkün (`robot_guncelle.bat COMx`), ama robotun Bluetooth'u o bilgisayarla eşleşmiş olmalı.

## 3. Test sırası

Her adımda robotun yanında durun. Yanaşma sırasında herhangi bir sorun olursa seri ekrana `dur` yazın ya da telefondan DUR'a basın, ya da robotu tutun (30° eğilince motorlar kesilir).

1. **Alıcı testi (robot dururken).** Seri ekrana `test ir` yazın. Verici karşıdayken üç alıcı da paket almalı, alt satırda hangi koddan (0x45, 0x46, 0x47) kaç paket geldiği yazar. Enter ile bitirin.
   - Sonra robotu BOOT ile dengeye alıp aynı testi tekrarlayın. Dengedeyken paket sayısı çok düşüyor ya da "bozuk" sayısı artıyorsa sorun motor parazitidir: alıcı kablolarını motor kablolarından uzaklaştırın.
2. **Kontak testi.** İstasyonun 5 V'unu kontaklara elle değdirin, `durum` yazın. Son satırda "sarj girisi ... V (kontakta)" görünmeli. 3.5 V'un altındaysa bölücüyü kontrol edin.
3. **Yanaşma.** Robotu istasyona 30 cm uzağa, yaklaşık karşısına koyun. BOOT tuşuyla dengeye alın. Seri ekrana `yanas` yazın ya da telefondaki kumanda sayfasında **İSTASYONA GİT**'e basın.
   - Robot saniyede bir şöyle bir satır yazar: `yanas YAKLAS sol 4.0 orta 4.0 sag 3.5 paket/s yon +12 hedef +13 yol 0.10 m bozuk 0 sarj hayir`
   - Robot önce yerinde tam bir tur döner (yaklaşık 25 saniye), sonra istasyona dönüp durarak ölçer. Üç alıcı birlikte görünce yavaşça ilerler, kontakta durur. Bu V7 yöntemi.
   - V7 ile hizalanamazsa ekrana "V7 olmadi, kenar yontemine geciliyor" yazar ve öbür yöntemle devam eder: sol ve sağ alıcının gördüğü aralığın iki kenarını ölçüp ortasına döner. Bu sırada istasyondan öteye dönmesi normaldir.
   - Tam tur beklemeden yalnız kenar yöntemini denemek için `set yn_v7 0` yazın. Geri almak için `set yn_v7 1`.
   - Robot hep aynı tarafa kayık yanaşıyorsa: robotu elle tam istasyona çevirip dengedeyken `yanas kalib` yazın. Farkı kendisi ölçüp kaydeder. Bu ayar yalnız kenar yönteminde geçerlidir.
4. **Motorların kesilmesi.** Robot kontağa değince istasyona hafifçe eğilir, dayanınca motorlar kesilir ve ekrana "SARJDA" yazar. **İlk denemede elinizi robotun arkasında tutun**, istasyon robotu yeterince yüksekten desteklemiyorsa devrilebilir. İstemezseniz `set yn_kapat 0`.
5. **Çıkış.** Yerleşince `cik` yazın ya da **İSTASYONDAN ÇIK**'a basın. Robot 0.3 m geri gider.

## 4. Ayarlanabilecekler

Hepsi `set <ad> <deger>` ile değişir, `kaydet` ile kalıcı olur.

| Ayar | Varsayılan | Ne zaman değiştirilir |
|---|---|---|
| yn_yon | 1 | Kontaklar ve alıcılar robotun **arkasındaysa** -1 yapın, robot istasyona geri geri yaklaşır. |
| yn_ters | 1 | Alıcı kartı ters takıldıysa (sol ile sağ yer değiştirdiyse) -1 yapın. Kontrolü: `test ir` açıkken alıcıların baktığı yöne bakıp vericiyi sağınıza koyun. "SAGA DON" yazıyorsa 1 kalır, "SOLA DON" yazıyorsa -1. |
| yn_hiz | 0.25 | Yaklaşma hızı, tur/s (yaklaşık 5 cm/s). Kontağa sert çarpıyorsa düşürün, çok yavaşsa artırın. |
| yn_ara | 0.15 | Arama dönüş hızı. Sinyali kaçırıp dönüp duruyorsa düşürün. |
| yn_kp | 0.4 | Yön tutma kazancı. Sağa sola salınıyorsa düşürün. |
| yn_v7 | 1 | 1: önce V7, olmazsa kenar yöntemi. 0: yalnız kenar yöntemi, daha hızlı. |
| yn_sure | 90 | Kenar yönteminde bu kadar saniyede yerleşemezse durur. V7'de yaklaşmaya geçmek için 60 saniye var. |
| yn_cik_m | 0.3 | Çıkışta gidilecek mesafe (m). |
| yn_kapat | 1 | 1: yerleşince yaslanıp motorları keser. 0: dengede bekler. |
| yn_yasla | 3 | Motorlar kesilmeden önce istasyona eğilme (derece). |
| yn_oto | 0 | 0: yalnız komutla başlar. 8 yapılırsa istasyonu görüp 8 s hareketsiz kalınca kendisi başlar. Önce komutla yanaşma çalışmalı. |

## 5. Sonuçları bildirin

Seri ekrandaki "yanas ..." satırlarını kopyalayıp Kerem'e gönderin. `durum` yazınca çıkan yazılım derleme tarihini de ekleyin. Özellikle robot hangi durumda takıldı, paket sayıları ne kadardı, kontakta "evet" oldu mu.

## 29.12.2026: istasyona oturma

- İlk başarılı yanaşma: robot istasyonu buldu, ortasına döndü, 0,51 m gidip pogo pinlere değdi. Motor kesme kapalı olduğu için itmeye devam edip geriye devrildi.
- Ayarlar: `yn_yon` 1, `yn_ters` -1, `yn_v7` 0, `yn_hiz` 0.15, `yn_kapat` 1, `yn_yasla` 3, `yn_oto` 8. Alıcıların arasındaki siyah perde kalacak.
- Yazılım artık şarj gerilimini görmese de (VP bölücüsü takılı değilken) ilerlerken durduğunu fark edip istasyona 3 derece yaslanıyor, 1,5 saniye hareketsiz kalınca motorları kesiyor. Gerilim görünüyorsa 0,6 saniye bekliyor.
- Yön düzeltmesi durmadan, ilerlerken yapılıyor.
- Fizik modelinde temas noktası teker ekseninden 10 cm yukarıdayken 100 denemenin 99'unda oturdu, hiç devrilmedi. 6 cm'de sık sık, 3 cm ve altında her seferinde devrildi. Robotta denenmedi.

## Pinin tuttuğunu anlama: şarj dirençleri

- Robottaki pogo +5 V ucu, 10k, VP pini, 10k (ya da 18k), GND. İki eşit direnç de olur, 5 V'ta VP'ye 2,5 V gider.
- Takılınca `set yn_vp 1` ve `kaydet`. Robot gerilimi gördüğü an motorları bırakır, pin tutmadıysa geri çekilip ortalar ve yeniden dener.
- Takılı değilken `yn_vp` 0 kalmalı. O zaman robot değdiği yerde motorları keser, pinin tutup tutmadığını bilmez.
