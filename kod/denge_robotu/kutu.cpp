#include "kutu.h"
#include <esp_partition.h>

static const int N = 800;                       // 800 x 50 ms = 40 s
static const uint32_t DILIM = 12288, IMZA = 0x4B555432;
struct Baslik { uint32_t imza, sira, adet, ms; };
static KutuOrnek ornek[N];
static int yer = 0, adet = 0, kuyruk = 0;
static uint32_t sonSira = 0;
static bool okundu = false;

static const esp_partition_t* bolum() {
  static const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL);
  return p;
}
static int dilimSayisi() { return bolum() ? bolum()->size / DILIM : 0; }

// geri = 0 en yeni kayıt. Bulunan dilimi döndürür, yoksa -1.
static int bul(uint32_t sira, Baslik& b) {
  for (int i = 0; i < dilimSayisi(); i++)
    if (esp_partition_read(bolum(), i * DILIM, &b, sizeof(b)) == ESP_OK && b.imza == IMZA && b.sira == sira && b.adet <= (uint32_t)N) return i;
  return -1;
}
static void sonSirayiOku() {
  if (okundu) return;
  okundu = true;
  Baslik b;
  for (int i = 0; i < dilimSayisi(); i++)
    if (esp_partition_read(bolum(), i * DILIM, &b, sizeof(b)) == ESP_OK && b.imza == IMZA && b.sira > sonSira) sonSira = b.sira;
}

static void sakla() {
  int n = dilimSayisi();
  if (n == 0) return;
  sonSirayiOku();
  Baslik b = {IMZA, sonSira + 1, (uint32_t)adet, millis()};
  uint32_t bas = (b.sira % n) * DILIM;
  if (esp_partition_erase_range(bolum(), bas, DILIM) != ESP_OK) return;
  int ilk = adet < N ? 0 : yer;                 // en eski örnek
  int parca1 = min(adet, N - ilk);
  uint32_t k = bas + sizeof(b);
  esp_partition_write(bolum(), k, ornek + ilk, parca1 * sizeof(KutuOrnek));
  if (adet > parca1) esp_partition_write(bolum(), k + parca1 * sizeof(KutuOrnek), ornek, (adet - parca1) * sizeof(KutuOrnek));
  esp_partition_write(bolum(), bas, &b, sizeof(b));   // başlık en son: yarım kayıt geçerli sayılmaz
  sonSira++;
}

void kutuEkle(const KutuOrnek& o, bool dengede) {
  static bool once = false;
  if (dengede && !once) {
    if (kuyruk > 0 && adet > 40) sakla();
    yer = adet = 0;
  }
  if (!dengede && once) kuyruk = 10;            // durduktan sonraki 0.5 s de kayda girsin
  once = dengede;
  if (!dengede && kuyruk == 0) return;
  ornek[yer] = o;
  yer = (yer + 1) % N;
  if (adet < N) adet++;
  if (!dengede && --kuyruk == 0 && adet > 40) sakla();
}

void kutuYaz(Stream& s, int geri) {
  sonSirayiOku();
  Baslik b;
  int d = (geri < 0 || (uint32_t)geri >= sonSira) ? -1 : bul(sonSira - geri, b);
  if (d < 0) { s.println(F("KUTU BOS")); return; }
  s.printf("KUTU kayit %lu, %lu ornek, acilistan %.0f s sonra durdu\n", (unsigned long)b.sira, (unsigned long)b.adet, b.ms / 1000.0f);
  s.println(F("t;egim;hedef;acihizi;vsol;vsag;guc;hiz;durum;eldiven;hareket;yanasma"));
  for (uint32_t i = 0; i < b.adet; i++) {
    KutuOrnek o;
    if (esp_partition_read(bolum(), d * DILIM + sizeof(b) + i * sizeof(o), &o, sizeof(o)) != ESP_OK) break;
    s.printf("%.2f;%.2f;%.2f;%.1f;%.2f;%.2f;%.2f;%.2f;%u;%u;%u;%u\n", ((int)i - (int)b.adet + 10) * 0.05f, o.aci * 0.01f, o.hedef * 0.01f,
             o.aciHizi * 0.1f, o.vSol * 0.05f, o.vSag * 0.05f, o.u / 127.0f, o.hiz * 0.02f, o.durum & 3, (o.durum >> 2) & 7, (o.durum >> 5) & 3, o.yan);
    if (i % 8 == 0) delay(1);
  }
  s.println(F("KUTU BITTI"));
}
