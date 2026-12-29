// Otonom yanaşma: şarj istasyonunu IR ile bulup kontaklara yaklaşma (şartname Ö3).
// Arduino IDE bu dosyayı denge_robotu.ino'nun arkasına ekler; oradaki değişkenleri kullanır.
//
// Alıcılar sinyalin gücünü değil, yalnız görüp görmediğini bildirir. Bu yüzden "sol ve sağ eşit" tek bir yön
// değil, bir ARALIKTIR. Robot bu aralığın iki kenarını enkoderle ölçer ve tam ORTASINA döner.
//
// Robot dengedeyken "yanas" komutuyla başlar. Adımlar:
//   ARA     : istasyonu görene kadar döner, gören tarafa yönelir. İki yan da görüyorsa önce aralığın dışına çıkar.
//             Yerinde döner, ilerlemez. Zayıf sinyali (duvardan yansıma) saymaz; bir turda güçlü sinyal bulamazsa
//             en çok paketin geldiği yönü seçer.
//   OLC     : aralığın bir ucundan öbürüne yavaşça döner, iki kenarın yönünü kaydeder.
//   DON     : aralığın ortasına (+ eksen ayarı) döner ve kısa süre bekler.
//   YAKLAS  : yönü enkoderle koruyarak yn_hiz ile ilerler. Yanlardan biri görmez olursa durup 3 derece düzeltir.
//   YERLESTI: şarj kontaklarında gerilim görülünce (sarjda) durur ve dengede bekler.
// Güvenlik: sinyal kaybolursa durur ve tekrar arar; istasyona dayanıp ilerleyemezse, en uzun yol gidilirse ya da
// yn_sure dolarsa durur; eldiven/telefon komutu gelirse ve robot dengeden çıkarsa yanaşma iptal olur.
//
// Komutlar:
//   yanas               istasyona yanaş
//   yanas dur           iptal et, dengede kal
//   yanas kalib         eksen kalibrasyonu: robotu önce tam istasyona çevir, sonra yaz. Sonuç kalıcı kaydedilir.
//   yanas eksen         kayıtlı eksen ayarını göster
//   yanas eksen <der>   eksen ayarını elle gir (+ sola, - sağa), kalıcı kaydedilir
//   cik                 istasyondan yn_cik_m kadar uzaklaş
#include <Preferences.h>

const uint8_t Y_YOK = 0, Y_ARA = 1, Y_OLC = 2, Y_DON = 3, Y_YAKLAS = 4, Y_YERLESTI = 5;
const char* Y_AD[] = {"YOK", "ARA", "OLC", "DON", "YAKLAS", "YERLESTI"};

// ---------------- Sabitler ----------------
// Verici saniyede ~4 paket yollar; doğrudan gören alıcı bunların çoğunu, duvardan yansıyanı gören azını alır.
// Bir alıcı Y_GORUR_MS içinde yAc paket alınca "görüyor" olur, yAc - Y_KAPA_FARK'ın altına düşünce "görmüyor" olur.
// Böylece zayıf yansıma istasyon sanılmaz. Bütün bir turda bu kadar güçlü sinyal çıkmazsa (paketler kaçıyor ya da
// verici seyrek yolluyor) en çok paketin geldiği yön seçilir ve eşik ona göre düşürülür (yEnGucluYon).
const uint32_t Y_GORUR_MS = 2000;
const uint8_t Y_AC = 5, Y_AC_MIN = 2, Y_KAPA_FARK = 2;
const uint32_t Y_EMIN_MS = 1200;     // yalnız bir yan görüyorsa ölçmeden önce bu kadar emin ol (dönerken)
const uint32_t Y_OTURMA_MS = 1200;   // hedef yöne dönünce bekleme: iki alıcıya da taze paket gelsin
const uint32_t Y_KAYIP_DUR_MS = 1500;   // yaklaşırken sinyal bu kadar kesilirse dur
const uint32_t Y_KAYIP_ARA_MS = 3500;   // bu kadar kesilirse yeniden ara
const uint32_t Y_BOS_YON_MS = 2500;     // dönülen yönde bu kadar bekleyince sinyal yoksa yeniden ara
const uint32_t Y_DAYANMA_MS = 4000;     // bu sürede beklenen yolun dörtte biri gidilmediyse "dayandı"
const float Y_TOLERANS = 3.0f;       // derece: hedef yöne geldi sayılır
const float Y_DUZELT = 3.0f;         // derece: tek alıcı görüyorsa bir seferde düzeltme
const uint8_t Y_DUZELT_MAX = 8;      // ilerlemeden art arda bu kadar düzeltme olursa yeniden ölç
const uint8_t Y_DENEME_MAX = 5;      // en fazla ölçüm sayısı
const float Y_TARAMA_MAX = 200.0f;   // derece: tek yönde en uzun ölçüm dönüşü
const float Y_BOSLUK_MAX = 90.0f;    // derece: bir yan bıraktıktan sonra öbürünü en fazla bu kadar ara
const float Y_ARAMA_MAX = 390.0f;    // derece: güçlü sinyal bulunamadan en fazla dönüş (bir turdan biraz fazla)
const float Y_YOL_MAX = 2.0f;        // m: bir yanaşmada en uzun yol
const float Y_EKSEN_MAX = 45.0f;     // derece

// ---------------- Durum ----------------
uint8_t yDurum = Y_YOK;
uint32_t yBaslangicMs = 0, yDurumMs = 0, yPencereMs = 0, yLogMs = 0, yKontakMs = 0, yOturmaMs = 0, yDayanMs = 0, ySinyalMs = 0;
float ySol = 0, yOrta = 0, ySag = 0;           // paket/s, yumuşatılmış (yalnız ekrana yazmak için)
uint16_t yTopSol = 0, yTopOrta = 0, yTopSag = 0;
// Yan alıcılar: [0] = istasyon solda görünür, [1] = istasyon sağda görünür (yn_ters uygulanmış hali)
const uint8_t Y_ORTA = 2;                      // [2] = orta alıcı
uint32_t yanMs[3][Y_AC] = {};                  // son paketlerin zamanı ([0] en yeni), 0 = gelmedi
float yanPaketYon[3][Y_AC] = {};               // o paketler gelirken robotun yönü
bool yanGorur[3] = {false, false, false};      // alıcı istasyonu görüyor mu
float yanIlkYon[3] = {0, 0, 0}, yanSonYon[3] = {0, 0, 0};   // görmeye başladığı ve son gördüğü yön
uint8_t yAc = Y_AC;
// Yön haritası: robot dönerken her 10 derecelik dilimde geçen süre ve gelen paketler
const uint8_t Y_DILIM = 36;
float yHarSure[Y_DILIM];                       // s
uint16_t yHarPaket[2][Y_DILIM];
uint32_t yHarMs = 0;
float yAraBas = 0;                             // aramanın başladığı yön (ölçüm denemeleri bunu değiştirmez)
float yBasYon = 0;                             // bulunulan adımın başladığı yön
int8_t yYon = 1;                               // dönüş yönü: + sola
uint8_t yIlk = 0;                              // ölçümde önce gören yan (dönülen taraftaki)
bool yKenarVar = false;                        // öbür yanın görmeye başladığı kenar ölçüldü mü
float yKenar = 0, yGenis = 0, yHedef = 0;      // kenar yönü, ortak görüş genişliği (- ise boşluk), hedef yön
uint8_t yDuzeltme = 0, yDeneme = 0;
float yYolBas = 0, yDayanYol = 0, yDuzeltYol = 0;   // m
bool yKalibre = false;
float yKalYon = 0;                             // kalibrasyon başındaki (doğru çevrilmiş) yön
float yEksen = 0;                              // derece, + sola
bool yEksenOkundu = false;

// VP bölücüsü takılı değilse pin boşta kalır ve rastgele gerilim gösterebilir. Robot istasyona doğru ilerlemeye
// başlamadan şarj gerilimi görünüyorsa bu ölçüme o yanaşmada güvenilmez, robot istasyona dayanınca durur.
bool yKontakGuvenilir = true, yYaklasti = false;
uint16_t yBozuk = 0;                           // son ekran satırından beri çözülemeyen IR çerçevesi (parazit belirtisi)
bool yKontakta() { return yKontakGuvenilir && sarjda(); }

bool yanasmaAktif() { return yDurum != Y_YOK; }

// Kendiliğinden biten işler (kalibrasyon): dur, dengede kal
void yBitir() {
  yDurum = Y_YOK;
  yKalibre = false;
  hedefHiz = 0;
  hedefDonus = 0;
  irKapat();
}

// Robotun yönü, derece (+ sola), enkoderden
float yRobotYonu() { return (konumSag() - konumSol()) * PI * A.teker_cap / A.iz * 180.0f / PI; }
// Bir yana paket geldi
void yPaket(uint8_t yan, uint32_t t, float yon) {
  for (uint8_t i = Y_AC - 1; i > 0; i--) {
    yanMs[yan][i] = yanMs[yan][i - 1];
    yanPaketYon[yan][i] = yanPaketYon[yan][i - 1];
  }
  yanMs[yan][0] = t;
  yanPaketYon[yan][0] = yon;
}
// Son Y_GORUR_MS içinde en az n paket geldi mi (n: 1..Y_AC)
bool yPaketVar(uint8_t yan, uint8_t n, uint32_t t) { return yanMs[yan][n - 1] && t - yanMs[yan][n - 1] < Y_GORUR_MS; }

uint8_t yDilim(float yon) {
  float d = fmodf(yon, 360.0f);
  if (d < 0) d += 360.0f;
  return (uint8_t)(d / 10.0f) % Y_DILIM;
}
void yHaritaSil() {
  for (uint8_t i = 0; i < Y_DILIM; i++) yHarSure[i] = yHarPaket[0][i] = yHarPaket[1][i] = 0;
}
// i. dilim çevresinde (30 derece) bir yanın paket hızı, paket/s
float yHarHiz(uint8_t yan, int i) {
  float p = 0, sn = 0;
  for (int k = -1; k <= 1; k++) {
    int j = (i + k + Y_DILIM) % Y_DILIM;
    p += yHarPaket[yan][j];
    sn += yHarSure[j];
  }
  return sn > 0.2f ? p / sn : 0;
}
// Bütün tura bakıp en çok paketin geldiği yönü bul. Belirgin bir yön yoksa false.
bool yEnGucluYon(float yon, float& sonuc) {
  int tepe = 0;
  float enCok = 0, toplam = 0;
  for (int i = 0; i < Y_DILIM; i++) {
    // Tek dilim yanıltabilir: 70 derecelik kesimin toplamına bak
    float h = 0;
    for (int k = -3; k <= 3; k++) h += yHarHiz(0, (i + k + Y_DILIM) % Y_DILIM) + yHarHiz(1, (i + k + Y_DILIM) % Y_DILIM);
    h /= 14.0f;
    toplam += h;
    if (h > enCok) { enCok = h; tepe = i; }
  }
  float ort = toplam / Y_DILIM;
  if (enCok < 0.4f || enCok < 1.6f * ort) return false;
  // Her yan için o kesimin ağırlık merkezi; ikisinin ortası istasyonun yönü
  float merkez = 0;
  for (uint8_t y = 0; y < 2; y++) {
    float a = 0, ab = 0;
    for (int k = -8; k <= 8; k++) {
      float w = yHarHiz(y, (tepe + k + Y_DILIM) % Y_DILIM) - 0.5f * enCok;
      if (w > 0) { a += w; ab += w * k; }
    }
    if (a <= 0) return false;
    merkez += 0.5f * ab / a;
  }
  float hedef = (tepe + 0.5f + merkez) * 10.0f;
  sonuc = yon + remainderf(hedef - yon, 360.0f);   // en kısa dönüş
  yAc = (uint8_t)constrain(lroundf(0.6f * enCok * Y_GORUR_MS / 1000.0f), (long)Y_AC_MIN, (long)Y_AC);
  return true;
}

// İstasyona doğru gidilen yol, m
float yYol() { return A.yn_yon * 0.5f * (konumSag() + konumSol()) * PI * A.teker_cap; }
// Derece/s -> tekerlek hız farkı (tur/s)
float yDereceden(float d) { return d * PI / 180.0f * A.iz / (PI * A.teker_cap); }
// Hedef yöne dön ve orada tut. Sonuç: hedefDonus (tur/s)
float yYonTut(float yon) {
  float k = 1.5f * A.yn_kp / 0.4f;   // yn_kp = 0.4 iken 1.5 (derece/s) / derece
  float lim = fabsf(A.yn_ara) * 1.5f;
  return constrain(yDereceden(k * (yHedef - yon)), -lim, lim);
}

// Eksen ayarı denge ayarlarından ayrı bir yerde ("yanasma") saklanır; 'kaydet' ve 'varsayilan' onu etkilemez.
void yEksenOku() {
  if (yEksenOkundu) return;
  yEksenOkundu = true;
  Preferences p;
  if (!p.begin("yanasma", true)) return;   // hiç kaydedilmemiş
  yEksen = constrain(p.getFloat("eksen", 0.0f), -Y_EKSEN_MAX, Y_EKSEN_MAX);
  p.end();
}

void yEksenYaz(float d) {
  yEksenOkundu = true;
  yEksen = constrain(d, -Y_EKSEN_MAX, Y_EKSEN_MAX);
  Preferences p;
  p.begin("yanasma", false);
  p.putFloat("eksen", yEksen);
  p.end();
}

void yanasmaDurumu(uint8_t yeni) {
  if (yeni != yDurum) Log.printf("Yanasma: %s -> %s\n", Y_AD[yDurum], Y_AD[yeni]);
  yDurum = yeni;
  yDurumMs = millis();
  yOturmaMs = 0;
}

void yanasmaIptal(const char* neden) {
  if (yDurum == Y_YOK) return;
  Log.printf("Yanasma iptal: %s\n", neden);
  yBitir();
}

// Seri porttan gelen satırda "yanas"tan sonraki kelime. Komut satırı komutIsle() içinde strtok ile bölünmüş
// haldedir ("yanas\0kalib"). Telefondan başlatılınca satır boştur, NULL döner.
const char* yArguman(uint8_t n) {
  const char* son = satir + satirUz;
  const char* p = satir;
  while (p < son && *p == ' ') p++;
  if (strcmp(p, "yanas") != 0) return NULL;
  for (uint8_t i = 0; i < n; i++) {
    p += strlen(p) + 1;
    while (p < son && *p == ' ') p++;
    if (p >= son) return NULL;
  }
  return p;
}

void yAramaBasla(float yon) {
  yBasYon = yAraBas = yon;
  yHaritaSil();
  yKenarVar = false;
  yanasmaDurumu(Y_ARA);
}

void yanasmaBaslat() {
  yEksenOku();
  const char* a = yArguman(1);
  if (a && !strcmp(a, "eksen")) {
    const char* d = yArguman(2);
    if (d) yEksenYaz(atof(d));
    Log.printf("Eksen ayari: %+.1f derece (+ sola)\n", yEksen);
    return;
  }
  bool kalibre = a && !strcmp(a, "kalib");
  if (durum != DENGE) { Log.println(F("Once dengeyi baslat (BOOT ya da 'basla').")); return; }
  if (test != T_YOK) { Log.println(F("Once testi bitir (Enter).")); return; }
  if (eldivenKontrolde) { Log.println(F("Eldiven acikken yanasma baslamaz.")); return; }
  // hareketIptal() hız döngüsünün integralini sıfırlar. Robot yerinde dururken bu integral denge açısındaki
  // küçük hatayı karşılıyor; sıfırlanınca robot dönmeye başlamadan bir süre ileri ya da geri kayıyordu.
  bool duruyordu = hareket == H_YOK;
  float vi = vIntegral, ti = tIntegral;
  hareketIptal();
  if (duruyordu) { vIntegral = vi; tIntegral = ti; }
  irAc();
  uint16_t s, o, g, d, kod[IR_KOMUT_ADET];
  irSayilariAl(s, o, g, d);
  irKodSayilariAl(kod);
  ySol = yOrta = ySag = 0;
  yTopSol = yTopOrta = yTopSag = 0;
  for (uint8_t i = 0; i < 3; i++) {
    yanGorur[i] = false;
    for (uint8_t k = 0; k < Y_AC; k++) yanMs[i][k] = 0;
  }
  yAc = Y_AC;
  yHarMs = millis();
  yBaslangicMs = yPencereMs = yLogMs = millis();
  yKontakMs = 0;
  yBozuk = 0;
  yYaklasti = false;
  yKontakGuvenilir = !sarjda();
  if (!yKontakGuvenilir)
    Log.printf("UYARI: sarj girisi simdiden %.2f V. Robot istasyondaysa once 'cik'. Degilse VP bolucusunu kontrol et, "
               "bu yanasmada sarj olcumune bakilmayacak.\n", sarjVoltaji());
  yDuzeltme = yDeneme = 0;
  yYon = A.yn_ara >= 0 ? 1 : -1;
  yKalibre = kalibre;
  yKalYon = yHedef = yRobotYonu();
  yYolBas = yYol();
  yDurum = Y_YOK;
  if (kalibre) Log.println(F("Eksen kalibrasyonu: robot saga sola donup olcecek, dokunma."));
  else Log.printf("Yanasma basladi. En fazla %.0f s. Iptal: 'yanas dur' ya da 'dur'.\n", A.yn_sure);
  if (!SARJ_ALGILAMA_BAGLI && !kalibre)
    Log.println(F("Not: sarj algilama (VP bolucusu) bagli degilse robot kontagi goremez, istasyona dayaninca durur."));
  yAramaBasla(yHedef);
}

void yanasmaCik() {
  if (durum != DENGE) { Log.println(F("Once dengeyi baslat.")); return; }
  yanasmaIptal("cik komutu");
  Log.printf("Istasyondan %.2f m uzaklasiyor.\n", A.yn_cik_m);
  hareketBaslat(H_DUZ, -A.yn_yon * A.yn_cik_m);
}

// Ölçülen ortaya göre hedefi belirle (kalibrasyonda: farkı kaydet ve başlangıç yönüne dön)
void yOlcumBitti(float birakma) {
  float orta = 0.5f * (yKenar + birakma);
  yGenis = yYon * (birakma - yKenar);   // iki yanın birlikte gördüğü açı; eksi ise ikisinin de görmediği boşluk
  if (yKalibre) {
    float fark = yKalYon - orta;
    if (fabsf(fark) > Y_EKSEN_MAX) {
      yanasmaIptal("kalibrasyon olmadi, fark 45 dereceden buyuk. Robotu tam istasyona cevir");
      return;
    }
    yEksenYaz(fark);
    yHedef = yKalYon;
  } else {
    yHedef = orta + yEksen;
  }
  Log.printf("Olcum: ortak gorus %.0f derece, orta %+.1f, eksen %+.1f, hedefe %+.1f derece\n", yGenis, orta, yEksen,
             yHedef - yRobotYonu());
  yDuzeltme = 0;
  yanasmaDurumu(Y_DON);
}

// Son ölçümden beri beklenen yolun dörtte biri bile gidilmediyse robot istasyona dayanmıştır
bool yDayandi(uint32_t t) {
  float beklenen = A.yn_hiz * PI * A.teker_cap * (t - yDayanMs) / 1000.0f;
  if (yYol() - yDayanYol >= 0.25f * beklenen) return false;
  yanasmaIptal(yKontakGuvenilir ? "istasyona dayandi, ilerleyemiyor. Sarj gerilimi yok, kontaklari kontrol et"
                                : "istasyona dayandi, durdu. Sarj olculemiyor, isiktan kontrol et");
  hareketIptal();   // itmeye devam etmesin, olduğu yerde dengede kalsın
  return true;
}

void yYaklasBasla() {
  yDayanMs = millis();
  yDayanYol = yYol();
  yYaklasti = true;
  yanasmaDurumu(Y_YAKLAS);
}

// Yeniden ölçüme dön; çok tekrarlandıysa bırak
void yYenidenOlc(float yon, const char* neden) {
  if (yDeneme >= Y_DENEME_MAX) { yanasmaIptal(neden); return; }
  Log.printf("Yeniden olculuyor: %s\n", neden);
  yDuzeltme = 0;
  yAramaBasla(yon);
}

// Tek yan görüyor: hedefi o tarafa 3 derece kaydır
void yDuzelt(int8_t taraf, float yon) {
  if (yYol() - yDuzeltYol > 0.05f) yDuzeltme = 0;   // arada ilerlediyse sayma
  yDuzeltYol = yYol();
  if (++yDuzeltme > Y_DUZELT_MAX) { yYenidenOlc(yon, "sol ve sag esitlenemedi"); return; }
  yHedef = yon + taraf * Y_DUZELT;
  yanasmaDurumu(Y_DON);
}

// disDongu() içinden 50 Hz çağrılır. Aktifse hedefHiz ve hedefDonus'u belirler.
void yanasmaAdimi() {
  if (yDurum == Y_YOK) return;
  if (durum != DENGE) { yanasmaIptal("robot dengede degil"); return; }
  if (eldivenKontrolde) { yanasmaIptal("eldiven komutu geldi"); return; }
  uint32_t t = millis();
  if (t - yBaslangicMs > (uint32_t)(A.yn_sure * 1000.0f) && yDurum != Y_YERLESTI) {
    yanasmaIptal("sure doldu");
    return;
  }

  // Gelen paketler: hangi alıcı, hangi yönde gördü
  float yon = yRobotYonu();
  uint16_t s, o, g, d;
  irSayilariAl(s, o, g, d);
  uint8_t solYan = A.yn_ters >= 0 ? 0 : 1;   // sol alıcının gösterdiği yan
  if (s) yPaket(solYan, t, yon);
  if (g) yPaket(1 - solYan, t, yon);
  if (o) yPaket(Y_ORTA, t, yon);
  if (yDurum == Y_ARA || yDurum == Y_OLC) {
    uint8_t i = yDilim(yon);
    yHarSure[i] += (t - yHarMs) / 1000.0f;
    yHarPaket[solYan][i] += s;
    yHarPaket[1 - solYan][i] += g;
  }
  yHarMs = t;
  yTopSol += s; yTopOrta += o; yTopSag += g;
  yBozuk += d;
  if (t - yPencereMs >= 250) {
    float sn = (t - yPencereMs) / 1000.0f;
    yPencereMs = t;
    ySol += 0.5f * (yTopSol / sn - ySol);
    yOrta += 0.5f * (yTopOrta / sn - yOrta);
    ySag += 0.5f * (yTopSag / sn - ySag);
    yTopSol = yTopOrta = yTopSag = 0;
    uint16_t kod[IR_KOMUT_ADET];
    irKodSayilariAl(kod);
  }
  uint8_t kapa = yAc > 3 ? yAc - Y_KAPA_FARK : 1;
  for (uint8_t i = 0; i < 3; i++) {
    if (!yanGorur[i] && yPaketVar(i, yAc, t)) {
      yanGorur[i] = true;
      yanIlkYon[i] = yanPaketYon[i][yAc - 1];
    } else if (yanGorur[i] && !yPaketVar(i, kapa, t)) {
      yanGorur[i] = false;
    }
    // Bırakma kenarı: sinyalin hâlâ güçlü olduğu son yön (sonradan gelen tek tük yansıma kenarı kaydırmasın)
    if (yanGorur[i] && yPaketVar(i, yAc - 1, t)) yanSonYon[i] = yanPaketYon[i][0];
  }
  bool ikisi = yanGorur[0] && yanGorur[1];
  int8_t taraf = yanGorur[0] == yanGorur[1] ? 0 : (yanGorur[0] ? 1 : -1);   // yalnız bir yan görüyorsa dönülecek yön (+ sola)
  if (yanGorur[0] || yanGorur[1] || yanGorur[Y_ORTA] || yDurum == Y_ARA) ySinyalMs = t;
  uint32_t sessiz = t - ySinyalMs;   // hiçbir alıcı bu kadar süredir görmüyor

  if (t - yLogMs >= 1000) {
    yLogMs = t;
    Log.printf("yanas %s  sol %.1f orta %.1f sag %.1f paket/s  yon %+.0f hedef %+.0f  yol %.2f m  bozuk %u  sarj %s\n",
               Y_AD[yDurum], ySol, yOrta, ySag, yon, yHedef, yYol() - yYolBas, yBozuk,
               !yKontakGuvenilir ? "olculemiyor" : sarjda() ? "evet" : "hayir");
    yBozuk = 0;
  }

  // Kontağa değdi mi (kalibrasyon dışında her adımda bakılır)
  if (yKontakGuvenilir && !yYaklasti && sarjda()) {
    yKontakGuvenilir = false;
    Log.println(F("UYARI: robot ilerlemeden sarj gerilimi gorundu. VP bolucusunu kontrol et, olcume bakilmayacak."));
  }
  if (yKontakta()) {
    if (yKontakMs == 0) yKontakMs = t;
  } else {
    yKontakMs = 0;
  }
  if (!yKalibre && yDurum != Y_YERLESTI && yKontakMs && t - yKontakMs > 200) {
    yanasmaDurumu(Y_YERLESTI);
    Log.println(F("Istasyona yerlesti, sarj kontaklarinda gerilim var."));
  }

  float yavas = fabsf(A.yn_ara);
  hedefHiz = 0;
  hedefDonus = 0;

  switch (yDurum) {
    case Y_ARA:
      if (ikisi) {
        yOturmaMs = 0;
        // Aralığın içindeyiz: kenarı ölçebilmek için önce dışına çık
        hedefDonus = yYon * yavas;
        if (fabsf(yon - yBasYon) > Y_TARAMA_MAX)
          yanasmaIptal("sol ve sag her yonden goruyor, alicilarin arasina siyah perde koy");
      } else if (taraf != 0) {
        // Yalnız bir yan görüyor: hemen o tarafa dön, kısa süre emin olunca ölçmeye başla
        hedefDonus = taraf * yavas;
        if (yOturmaMs == 0) yOturmaMs = t;
        if (t - yOturmaMs < Y_EMIN_MS) break;
        yYon = taraf;
        yIlk = taraf > 0 ? 0 : 1;
        yKenarVar = false;
        yBasYon = yon;
        yDeneme++;
        yanasmaDurumu(Y_OLC);
      } else {
        yOturmaMs = 0;
        hedefDonus = yYon * yavas * 2.0f;   // hiç sinyal yok: daha hızlı dön
        if (fabsf(yon - yAraBas) > Y_ARAMA_MAX) {
          // Bir tur döndük, güçlü sinyal yok: haritadaki en güçlü yönü dene
          float h;
          if (!yEnGucluYon(yon, h)) { yanasmaIptal("tam tur dondu, istasyon bulunamadi"); break; }
          yDeneme++;
          yGenis = 0;   // kenarlar ölçülmedi: yaklaşırken sol/sağ düzeltmesi yapılmaz
          yHedef = h + yEksen;
          if (yKalibre) { yanasmaIptal("kalibrasyon olmadi, sinyal zayif. Istasyona yaklastirip yeniden dene"); break; }
          Log.printf("Sinyal zayif, en guclu yon secildi: %+.0f derece donecek (esik %u paket)\n", yHedef - yon, yAc);
          yanasmaDurumu(Y_DON);
        }
      }
      break;

    case Y_OLC: {
      // Dönülen taraftaki yan (yIlk) zaten görüyor. Öbür yanın görmeye başladığı yön ile yIlk'in bıraktığı yön
      // aralığın iki kenarıdır. İkisi hiç birlikte görmüyorsa aradaki boşluğun kenarlarıdır; ortası yine istasyondur.
      hedefDonus = yYon * yavas;
      uint8_t obur = 1 - yIlk;
      if (!yKenarVar && yanGorur[obur]) { yKenarVar = true; yKenar = yanIlkYon[obur]; }
      float donulen = fabsf(yon - yBasYon);
      if (yKenarVar && !yanGorur[yIlk]) yOlcumBitti(yanSonYon[yIlk]);
      else if (!yKenarVar && !yanGorur[yIlk] && fabsf(yon - yanSonYon[yIlk]) > Y_BOSLUK_MAX)
        yanasmaIptal("yalniz bir yan goruyor. Ters donuyorsa: set yn_ters -1 (simdi -1 ise 1). Degilse obur aliciya bak");
      else if (donulen > Y_TARAMA_MAX)
        yanasmaIptal("sol ve sag her yonden goruyor, alicilarin arasina siyah perde koy");
      break;
    }

    case Y_DON: {
      hedefDonus = yYonTut(yon);
      if (fabsf(yHedef - yon) > Y_TOLERANS) { yOturmaMs = 0; break; }
      if (yOturmaMs == 0) yOturmaMs = t;
      if (t - yOturmaMs < Y_OTURMA_MS) break;
      if (yKalibre) {
        Log.printf("Eksen kalibre edildi ve kaydedildi: %+.1f derece\n", yEksen);
        yBitir();
        break;
      }
      // Eksen ayarı aralığın kenarına yakınsa ya da ortak görüş yoksa hedefte tek yanın görmesi normaldir
      bool ortak = fabsf(yEksen) < 0.5f * yGenis - 4.0f;
      if (ikisi || (!ortak && sessiz < 500)) yYaklasBasla();
      else if (ortak && taraf != 0) yDuzelt(taraf, yon);
      else if (t - yOturmaMs > Y_BOS_YON_MS) yYenidenOlc(yon, "hedef yonde sinyal zayif ya da yok");
      break;
    }

    case Y_YAKLAS: {
      hedefDonus = yYonTut(yon);
      float yol = yYol();
      if (sessiz > Y_KAYIP_DUR_MS) {   // sinyal yok: dur, bekle, gelmezse yeniden ara
        // İstasyonun dibinde alıcılar vericiyi göremeyebilir: durmadan önce dayanmış mı diye bak
        if (yOturmaMs == 0) {
          yOturmaMs = t;
          if (t - yDayanMs > 1500 && yDayandi(t)) break;
        }
        if (sessiz > Y_KAYIP_ARA_MS) yYenidenOlc(yon, "sinyal kesildi");
        break;
      }
      if (yOturmaMs) { yOturmaMs = 0; yDayanMs = t; yDayanYol = yol; }   // sinyal geri geldi
      bool ortak = fabsf(yEksen) < 0.5f * yGenis - 4.0f;
      if (ortak && taraf != 0) { yDuzelt(taraf, yon); break; }
      hedefHiz = A.yn_yon * A.yn_hiz;
      if (yol - yYolBas > Y_YOL_MAX) { yanasmaIptal("en uzun yol gidildi, istasyona varilamadi"); break; }
      if (t - yDayanMs > Y_DAYANMA_MS) {
        if (yDayandi(t)) break;
        yDayanMs = t;
        yDayanYol = yol;
      }
      break;
    }

    case Y_YERLESTI:
      if (!yKontakta() && t - yDurumMs > 1000) {
        // Kontak koptu (robot itildi ya da kaydı): aynı yönde yeniden yaklaş
        Log.println(F("Sarj kontagi koptu, tekrar yaklasiyor."));
        yHedef = yon;
        yYolBas = yYol();
        yBaslangicMs = t;
        yYaklasBasla();
      }
      break;
  }
  sonKomutMs = millis();  // yanaşma kendi komutunu üretir (1 s zaman aşımına düşmesin)
}

void yanasmaDurumYaz(Stream& s) {
  yEksenOku();
  s.printf("Yanasma: %s", Y_AD[yDurum]);
  if (yDurum != Y_YOK)
    s.printf("  %lu s  sol %.1f orta %.1f sag %.1f paket/s", (unsigned long)((millis() - yBaslangicMs) / 1000), ySol,
             yOrta, ySag);
  s.printf("  eksen %+.1f derece  sarj girisi %.2f V (%s)\n", yEksen, sarjVoltaji(), sarjda() ? "kontakta" : "kontak yok");
}
