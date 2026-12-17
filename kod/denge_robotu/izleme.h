// Mobil izleme uygulaması (ÇDTP İzleme, Flutter) için Wi-Fi telemetrisi.
//
// Robot kendi Wi-Fi ağını açar (erişim noktası). Telefon bu ağa katılır ve 192.168.4.1:WIFI_IZLEME_PORT
// adresine TCP ile bağlanır. Her mesaj tek satırlık JSON'dur ve '\n' ile biter
// (uygulamadaki lib/core/protocol.dart ile aynı):
//
//   robot -> telefon, 1 Hz:
//     {"t":"tel","seq":12,"ms":918230,"tilt":1.42,"bat":78,"vbat":11.62,"chg":false,
//      "mode":"MANUAL","cmd":"STOP","fall":false}
//   robot -> telefon, değişince hemen:
//     {"t":"evt","seq":13,"ms":918540,"ev":"FALL"}      (ev: FALL, CHG_ON, CHG_OFF, MODE_<mod>)
//   telefon -> robot:
//     {"t":"ping","id":57}   ->   robot cevabı: {"t":"pong","id":57}
//     {"t":"hello",...}      yok sayılır
//
// Alanlar:
//   tilt  IMU eğimi, derece, öne eğilince + (telefonTelemetriYaz ile aynı kaynak: aci - ofset)
//   bat   pil yüzdesi, vbat pil voltajı. Pil bölücüsü bağlı değilse (ölçüm 8 V altı) gönderilmez.
//   chg   şarjda mı. Yalnız SARJ_ALGILAMA_BAGLI true ise gönderilir (VP bölücüsü takılı değilken
//         okunan değer anlamsızdır).
//   mode  IDLE (bekliyor ya da devrik), MANUAL (dengede, eldiven/telefon komutu bekliyor)
//   cmd   son uygulanan komut (telefon BLE ya da eldiven): STOP, FWD, BACK, LEFT, RIGHT
//   fall  robot DEVRIK durumunda mı
// Bilinmeyen alan gönderilmez; uygulama o alanı "—" gösterir ve çalışmaya devam eder.
//
// Bu modül yalnız veri gönderir, telefondan hareket komutu almaz.
//
// Mevcut işlevlerle ilişkisi:
//  - Eldiven (ESP-NOW), Wi-Fi'ın STA arayüzünü ESPNOW_CHANNEL kanalında kullanıyor. Erişim noktası aynı
//    kanalda açılır ve STA arayüzüne dokunulmaz, eldiven aynen çalışır. izlemeBaslat(), eldivenBaslat()'tan
//    SONRA çağrılmalı (eldivenBaslat içindeki WiFi.mode(WIFI_STA) erişim noktasını kapatırdı).
//  - BLE (telefon kumandası) ve Bluetooth seri port değişmedi.
//  - TCP işleri çekirdek 0'daki ayrı, düşük öncelikli bir görevde yürür. Denge döngüsü (çekirdek 1) ağ
//    işlemi beklemez; ana döngü yalnız izlemeTelemetri() ile değerleri kilit altında kopyalar.
#pragma once
#include <Arduino.h>

struct IzlemeVerisi {
  bool egimVar;       // IMU var ve açı hazır
  float egim;         // derece, öne +
  bool pilVar;        // pil ölçümü geçerli
  float pilV;         // V
  uint8_t pilYuzde;   // 0..100
  bool sarjVar;       // şarj algılama donanımı bağlı
  bool sarjda;
  const char* mod;    // sabit metin: "IDLE", "MANUAL" ...
  const char* komut;  // sabit metin: "STOP", "FWD" ...
  bool devrik;
};

// Erişim noktası + TCP sunucusu + gönderim görevi. Başarısızsa false; robotun geri kalanı etkilenmez.
bool izlemeBaslat(const char* agAdi, const char* sifre, uint16_t port);

// Ana döngüden sık çağrılır (IZLEME_GUNCELLEME_MS). Bloklamaz. Değerleri günceller ve değişimlerden
// olay üretir (devrilme, şarj başladı/bitti, mod değişti). Gönderimi görev yapar.
void izlemeTelemetri(const IzlemeVerisi& v);

bool izlemeBagli();
void izlemeDurum(Stream& s);  // ağ adı, adres, kanal, bağlantı ve sayaçlar
