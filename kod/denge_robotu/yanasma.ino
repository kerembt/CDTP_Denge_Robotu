// Otonom yanaşma: şarj istasyonunu IR ile bulup kontaklara yaklaşma (şartname Ö3).
// Arduino IDE bu dosyayı denge_robotu.ino'nun arkasına ekler; oradaki değişkenleri kullanır.
//
// Robot dengedeyken "yanas" komutuyla başlar. Adımlar:
//   ARA     : sinyal yoksa olduğu yerde yavaşça döner (yn_ara).
//   HIZALA  : sinyal gelince sol ve sağ alıcı farkına göre istasyona döner.
//   YAKLAS  : yön tam önde (orta alıcı görüyor) ise yn_hiz ile ilerler, giderken yönü düzeltir.
//   YERLESTI: şarj kontaklarında 5 V görülünce (sarjda) durur ve dengede bekler.
// Güvenlik: sinyal kaybolursa durur ve tekrar arar, yn_sure dolunca durur, eldiven ya da telefon komutu
// gelirse ve robot dengeden çıkarsa yanaşma iptal olur. Devrilme ve diğer kontroller her zamanki gibi çalışır.
// "yanas dur" iptal eder, "cik" istasyondan yn_cik_m kadar uzaklaşır.

const uint8_t Y_YOK = 0, Y_ARA = 1, Y_HIZALA = 2, Y_YAKLAS = 3, Y_YERLESTI = 4;
const char* Y_AD[] = {"YOK", "ARA", "HIZALA", "YAKLAS", "YERLESTI"};
uint8_t yDurum = Y_YOK;
uint32_t yBaslangicMs = 0, yDurumMs = 0, ySinyalMs = 0, yPencereMs = 0, yLogMs = 0, yOrtaMs = 0, yKontakMs = 0;
float ySol = 0, yOrta = 0, ySag = 0;  // paket/s, yumuşatılmış

// Sinyal eşikleri (paket/s). Tek vericide karşıdan her alıcı yaklaşık 4 paket/s alıyor.
const float Y_SINYAL_VAR = 1.0f;   // üç alıcının toplamı bunun üstündeyse istasyon görülüyor
const float Y_ORTA_VAR = 1.0f;     // orta alıcı bunun üstündeyse istasyon önde
const float Y_HIZALI = 0.15f;      // |yön hatası| bunun altındaysa hizalı
const float Y_SAPMA = 0.6f;        // yaklaşırken |yön hatası| bunu geçerse durup yeniden hizalan

bool yanasmaAktif() { return yDurum != Y_YOK; }

void yanasmaDurumu(uint8_t yeni) {
  if (yeni == yDurum) return;
  Log.printf("Yanasma: %s -> %s\n", Y_AD[yDurum], Y_AD[yeni]);
  yDurum = yeni;
  yDurumMs = millis();
}

void yanasmaBaslat() {
  if (durum != DENGE) { Log.println(F("Once dengeyi baslat (BOOT ya da 'basla').")); return; }
  if (test != T_YOK) { Log.println(F("Once testi bitir (Enter).")); return; }
  if (eldivenKontrolde) { Log.println(F("Eldiven acikken yanasma baslamaz.")); return; }
  hareketIptal();
  irAc();
  uint16_t a, b, c, d, kod[IR_KOMUT_ADET];
  irSayilariAl(a, b, c, d);
  irKodSayilariAl(kod);
  ySol = yOrta = ySag = 0;
  uint32_t t = millis();
  yBaslangicMs = yPencereMs = yLogMs = ySinyalMs = t;
  yOrtaMs = yKontakMs = 0;
  yDurum = Y_YOK;
  Log.printf("Yanasma basladi. En fazla %.0f s. Iptal: 'yanas dur' ya da 'dur'.\n", A.yn_sure);
  if (!SARJ_ALGILAMA_BAGLI)
    Log.println(F("Not: sarj algilama (VP bolucusu) bagli degilse robot kontaga degdigini anlayamaz, sure dolunca durur."));
  yanasmaDurumu(Y_ARA);
}

void yanasmaIptal(const char* neden) {
  if (yDurum == Y_YOK) return;
  Log.printf("Yanasma iptal: %s\n", neden);
  yDurum = Y_YOK;
  hedefHiz = 0;
  hedefDonus = 0;
  irKapat();
}

void yanasmaCik() {
  if (durum != DENGE) { Log.println(F("Once dengeyi baslat.")); return; }
  yanasmaIptal("cik komutu");
  Log.printf("Istasyondan %.2f m uzaklasiyor.\n", A.yn_cik_m);
  hareketBaslat(H_DUZ, -A.yn_yon * A.yn_cik_m);
}

// kontrolAdimi() içinden her tikte (200 Hz) çağrılır. Aktifse hedefHiz ve hedefDonus'u belirler.
void yanasmaAdimi() {
  if (yDurum == Y_YOK) return;
  if (durum != DENGE) { yanasmaIptal("robot dengede degil"); return; }
  if (eldivenKontrolde) { yanasmaIptal("eldiven komutu geldi"); return; }
  uint32_t t = millis();
  if (t - yBaslangicMs > (uint32_t)(A.yn_sure * 1000.0f) && yDurum != Y_YERLESTI) {
    yanasmaIptal("sure doldu, istasyon bulunamadi");
    return;
  }

  // 250 ms'de bir alıcı sayılarını oku, paket/s olarak yumuşat
  if (t - yPencereMs >= 250) {
    float sn = (t - yPencereMs) / 1000.0f;
    yPencereMs = t;
    uint16_t s, o, g, d, kod[IR_KOMUT_ADET];
    irKodSayilariAl(kod);
    irSayilariAl(s, o, g, d);
    ySol += 0.5f * (s / sn - ySol);
    yOrta += 0.5f * (o / sn - yOrta);
    ySag += 0.5f * (g / sn - ySag);
  }
  float toplam = ySol + yOrta + ySag;
  bool sinyal = toplam >= Y_SINYAL_VAR;
  if (sinyal) ySinyalMs = t;
  // + hata: istasyon sağda. hedefDonus + sola döndürür, o yüzden işaret ters.
  float hata = toplam > 0.1f ? A.yn_ters * (ySag - ySol) / toplam : 0.0f;
  float donus = constrain(-A.yn_kp * hata, -fabsf(A.yn_ara) * 1.5f, fabsf(A.yn_ara) * 1.5f);

  if (t - yLogMs >= 1000) {
    yLogMs = t;
    Log.printf("yanas %s  sol %.1f orta %.1f sag %.1f paket/s  hata %+.2f  sarj %s\n", Y_AD[yDurum], ySol, yOrta, ySag,
               hata, sarjda() ? "evet" : "hayir");
  }

  // Kontağa değdi mi (her durumda bakılır)
  if (sarjda()) {
    if (yKontakMs == 0) yKontakMs = t;
  } else {
    yKontakMs = 0;
  }
  if (yDurum != Y_YERLESTI && yKontakMs && t - yKontakMs > 200) {
    yanasmaDurumu(Y_YERLESTI);
    Log.println(F("Istasyona yerlesti, sarj kontaklarinda gerilim var."));
  }

  switch (yDurum) {
    case Y_ARA:
      hedefHiz = 0;
      hedefDonus = A.yn_ara;
      if (sinyal) yanasmaDurumu(Y_HIZALA);
      break;

    case Y_HIZALA:
      hedefHiz = 0;
      hedefDonus = donus;
      if (!sinyal && t - ySinyalMs > 2000) { yanasmaDurumu(Y_ARA); break; }
      if (fabsf(hata) < Y_HIZALI && yOrta >= Y_ORTA_VAR) {
        if (yOrtaMs == 0) yOrtaMs = t;
        if (t - yOrtaMs > 1000) { yOrtaMs = 0; yanasmaDurumu(Y_YAKLAS); }
      } else {
        yOrtaMs = 0;
      }
      break;

    case Y_YAKLAS:
      hedefHiz = A.yn_yon * A.yn_hiz;
      hedefDonus = donus;
      if (!sinyal && t - ySinyalMs > 1500) {
        hedefHiz = 0;
        yanasmaDurumu(Y_ARA);
      } else if (fabsf(hata) > Y_SAPMA) {
        hedefHiz = 0;
        yanasmaDurumu(Y_HIZALA);
      }
      break;

    case Y_YERLESTI:
      hedefHiz = 0;
      hedefDonus = 0;
      if (!sarjda() && t - yDurumMs > 1000) {
        // Kontak koptu (robot itildi ya da kaydı): bir kez daha yaklaşmayı dene
        Log.println(F("Sarj kontagi koptu, tekrar yaklasiyor."));
        yanasmaDurumu(Y_HIZALA);
      }
      break;
  }
  sonKomutMs = millis();  // yanaşma kendi komutunu üretir (1 s zaman aşımına düşmesin)
}

void yanasmaDurumYaz(Stream& s) {
  s.printf("Yanasma: %s", Y_AD[yDurum]);
  if (yDurum != Y_YOK)
    s.printf("  %lu s  sol %.1f orta %.1f sag %.1f paket/s", (unsigned long)((millis() - yBaslangicMs) / 1000), ySol,
             yOrta, ySag);
  s.printf("  sarj girisi %.2f V (%s)\n", sarjVoltaji(), sarjda() ? "kontakta" : "kontak yok");
}
