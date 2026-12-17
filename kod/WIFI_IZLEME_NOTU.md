# Wi-Fi izleme eklentisi (ÇDTP İzleme mobil uygulaması için)

Temel: `kerembt/CDTP_Denge_Robotu` deposundaki `kod/denge_robotu`, son commit d373f28 (08.12.2026).
Amaç: robot, mobil izleme uygulamasına Wi-Fi üzerinden 1 Hz eğim / pil / şarj / mod / son komut / devrilme bilgisi göndersin.
Denge, eldiven (ESP-NOW), telefon kumandası (BLE), Bluetooth seri port ve kablosuz güncelleme değişmedi.

## Ne değişti

| Dosya | Değişiklik |
|---|---|
| `izleme.h`, `izleme.cpp` | **Yeni.** Erişim noktası (robotun kendi Wi-Fi ağı) + TCP sunucusu (port 8080) + çekirdek 0'da gönderim görevi |
| `config.h` | Sona 6 sabit eklendi: `WIFI_IZLEME_ACIK`, ağ adı/şifre, port, güncelleme aralığı, `SARJ_ALGILAMA_BAGLI` |
| `telefon.h/.cpp` | Son uygulanan komutu okuyan `telefonSonUygulananKomut()` eklendi (3 satır). Mevcut davranış aynı |
| `denge_robotu.ino` | `setup()` sonunda `izlemeBaslat`, döngüde 100 ms'de bir `izlemeTelemetriYaz()`, `izleme` komutu, `durum` çıktısına bir satır |

Var olan hiçbir satır silinmedi ya da değiştirilmedi; yalnız ekleme yapıldı.

## Nasıl çalışır

- Robot açılınca **`CDTP-ROBOT-GR43`** adlı Wi-Fi ağı açar (şifre **`cdtp2026`**). Adres 192.168.4.1, port 8080.
- Ağ, eldivenin ESP-NOW kanalında (6) açılır. Eldivenin kullandığı STA arayüzüne dokunulmaz.
- Ağ işleri çekirdek 0'daki ayrı bir görevde yürür. Denge döngüsü (çekirdek 1) ağ işlemi beklemez, yalnız 100 ms'de bir değerleri kopyalar.
- Gönderilen satırlar (her biri `\n` ile biter):
  - 1 Hz: `{"t":"tel","seq":12,"ms":918230,"tilt":1.42,"bat":78,"vbat":11.62,"mode":"MANUAL","cmd":"STOP","fall":false}`
  - Değişince hemen: `{"t":"evt","seq":13,"ms":918540,"ev":"FALL"}` (`FALL`, `CHG_ON`, `CHG_OFF`, `MODE_MANUAL`, `MODE_IDLE`)
  - Telefonun `{"t":"ping","id":57}` satırına cevap: `{"t":"pong","id":57}`
- `mode`: dengedeyken `MANUAL`, bekliyor ya da devrikken `IDLE`. `fall`: robot DEVRIK durumundaysa `true`.
- `cmd`: telefon kumandasından (BLE) ya da eldivenden gelen son uygulanan komut: `STOP`, `FWD`, `BACK`, `LEFT`, `RIGHT`.
- Pil bölücüsü bağlı değilken (ölçüm 8 V altı) `bat`/`vbat` gönderilmez; uygulama "—" gösterir.
- Şarj algılama (VP bölücüsü) takılı olmadığı için `chg` şimdilik **gönderilmez**. Takılınca `config.h`'de `SARJ_ALGILAMA_BAGLI = true` yap.
- Robotta otonom yanaşma kodu henüz yok; `AUTO_DOCK` / `DOCKED` modları eklenince uygulama onları da tanır.

## Yükleme

Arduino IDE ayarları (BAGLANTI_DURUMU.md ile aynı): esp32 çekirdeği 2.0.17, **ESP32 Dev Module**, Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA)**, Flash Mode DOUT, 40 MHz, 115200.

- **Erase All Flash Before Sketch Upload: Disabled** kalsın. Aksi halde robottaki kayıtlı ayarlar (kp, kd, ofset…) silinir. Yedekleri `kod/robot_ayarlari_GUNCEL.txt` içinde.
- USB kablosuyla yükleme en kolayı. Bluetooth ile yüklemek istersen: Sketch > Export Compiled Binary, sonra `kod/guncelle/robot_guncelle.bat COMx`.

## İlk deneme

1. Seri ekranda (115200) açılış çıktısında `Wi-Fi izleme acik: ag 'CDTP-ROBOT-GR43'...` görünmeli. `izleme` komutu durumu yazar.
2. Bilgisayar ya da telefon `CDTP-ROBOT-GR43` ağına bağlanır. Uygulamada IP `192.168.4.1`, port `8080` → Bağlan.
3. Robotu elle öne/arkaya eğ: uygulamadaki eğim değişmeli (öne +).
4. **Eski işlevleri yeniden dene:** `basla` ile denge, eldiven komutları (`eldiven`), telefon kumandası (BLE), Bluetooth seri port ve kablosuz güncelleme.

## Sorun çıkarsa

ESP32 tek radyoyla Wi-Fi ve Bluetooth'u sırayla paylaşır. Robotta artık Bluetooth seri port + BLE + ESP-NOW + Wi-Fi erişim noktası birlikte çalışıyor.
Eldiven komutları gecikirse, Bluetooth bağlantısı kopuyorsa ya da kablosuz güncelleme yavaşlarsa `config.h`'de
`WIFI_IZLEME_ACIK = false` yapıp yeniden yükle. Robot bu eklentiden önceki gibi çalışır.

Kod robotta derlenip denenmedi. `izleme.cpp` bilgisayarda Arduino/Wi-Fi taklitleriyle derlenip test edildi
(ping/pong, 1 Hz telemetri, olaylar, kopan bağlantının 5 s'de kapanması, yeniden bağlanma, JSON geçerliliği).
