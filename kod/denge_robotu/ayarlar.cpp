#include "ayarlar.h"
#include <Preferences.h>

Ayarlar A;

struct AyarTanim {
  const char* ad;      // NVS anahtarı da bu (en fazla 15 karakter)
  float* deger;
  float varsayilan;
  const char* aciklama;
};

// Varsayılanlar GR43 robotunun ayarlarıdır (Kerem, 08.12.2026, kod/robot_ayarlari_GUNCEL.txt).
// Robotun hafızası silinirse bu değerlerle açılır.
// (Eyüp'ün robotundaki ilk değerler: kazançlar 06.12.2026'da denenerek bulunmuştu.)
// Yön işaretleri, ölü bölge, enk_tur ve imu_eksen robotta ölçüldü (05.12.2026).
static const AyarTanim TABLO[] = {
  {"kp", &A.kp, 0.16f, "aci P (derece basina guc)"},
  {"ki", &A.ki, 0.0f, "aci I"},
  {"kd", &A.kd, 0.003f, "aci D (derece/s basina guc)"},
  {"vkp", &A.vkp, 3.0f, "hiz P (tur/s basina derece)"},
  {"vki", &A.vki, 0.6f, "hiz I"},
  {"vff", &A.vff, 0.0f, "ileri besleme: hiz basina egim (derece / tur/s)"},
  {"tkp", &A.tkp, 0.2f, "yon P"},
  {"tki", &A.tki, 0.4f, "yon I"},
  {"alfa", &A.alfa, 0.98f, "tumleyici filtre"},
  {"ofset", &A.ofset, 0.13422f, "denge noktasi acisi (derece)"},
  {"max_egim", &A.max_egim, 10.0f, "hiz dongusunun en buyuk hedef egimi (derece)"},
  {"olu_sol", &A.olu_sol, 0.02f, "sol motor olu bolge, ileri (0..1)"},
  {"olu_sag", &A.olu_sag, 0.031f, "sag motor olu bolge, ileri (0..1)"},
  {"olu_sol_g", &A.olu_sol_g, 0.026f, "sol motor olu bolge, geri (0..1)"},
  {"olu_sag_g", &A.olu_sag_g, 0.037f, "sag motor olu bolge, geri (0..1)"},
  {"enk_tur", &A.enk_tur, 1312.0f, "tekerlek turu basina sayim (olculdu)"},
  {"el_hiz", &A.el_hiz, 0.5f, "eldiven en buyuk ileri/geri hizi (tur/s)"},
  {"el_donus", &A.el_donus, 0.4f, "eldiven en buyuk donus (tur/s fark)"},
  {"el_ters", &A.el_ters, 1.0f, "eldiven yonu: 0 degistirme, 1 yalniz ileri/geri ters, 2 ileri/geri ve sol/sag ters"},
  {"el_mod", &A.el_mod, 0.0f, "0: el egik kaldikca hareket, ortada dur; 1: olculu hareket (0.5 m / 90 der)"},
  {"adim_m", &A.adim_m, 0.5f, "ileri/geri komutu mesafesi (m)"},
  {"donus_der", &A.donus_der, 90.0f, "sola/saga komutu donus acisi (derece)"},
  {"teker_cap", &A.teker_cap, 0.065f, "teker capi (m), 65 mm"},
  {"iz", &A.iz, 0.24f, "iki teker arasi mesafe (m), olculdu 240 mm"},
  {"yavas_ivme", &A.yavas_ivme, 1.0f, "hedefe yaklasirken yavaslama (tur/s2)"},
  {"yn_ara", &A.yn_ara, 0.15f, "yanasma: arama donus hizi (tur/s fark, + sola)"},
  {"yn_hiz", &A.yn_hiz, 0.25f, "yanasma: yaklasma hizi (tur/s)"},
  {"yn_kp", &A.yn_kp, 0.4f, "yanasma: yon hatasindan donus kazanci"},
  {"yn_yon", &A.yn_yon, 1.0f, "yanasma: +1 istasyona ileri, -1 geri giderek"},
  {"yn_ters", &A.yn_ters, 1.0f, "yanasma: sol/sag alici ters takiliysa -1"},
  {"yn_sure", &A.yn_sure, 90.0f, "yanasma: en uzun sure (s), sonra durur"},
  {"yn_cik_m", &A.yn_cik_m, 0.3f, "cik komutunda istasyondan uzaklasma (m)"},
  {"yn_v7", &A.yn_v7, 1.0f, "yanasma yontemi: 1 V7 (360 tarama), olmazsa kenar; 0 yalniz kenar"},
  {"yn_kapat", &A.yn_kapat, 1.0f, "yanasma: 1 yerlesince istasyona yaslan ve motorlari kes, 0 dengede bekle"},
  {"yn_yasla", &A.yn_yasla, 3.0f, "yanasma: motorlar kesilmeden once istasyona egilme (derece)"},
  {"yn_kay", &A.yn_kay, 0.0f, "yanasma: pin alicinin ortasinda degilse yana kayma (m, + saga)"},
  {"yn_cek", &A.yn_cek, 0.0f, "yanasma: 1 pini cekerek dene (zayif miknatisi koparir), 0 deme, durunca motorlari kes"},
  {"yn_pil", &A.yn_pil, 0.055f, "yanasma: yaslaninca pil bu kadar yukselirse (V) sarj basladi sayilir, 0: bakma"},
  {"yn_ali", &A.yn_ali, 0.025f, "yanasma: pinler degerken IR alici ile istasyon LEDi arasi (m)"},
  {"yn_vp", &A.yn_vp, 0.0f, "yanasma: 1 sarj direncleri (VP) takili, pinin tuttugunu gerilimden anla; tutmazsa yeniden dene"},
  {"yn_oto", &A.yn_oto, 0.0f, "yanasma: IR varken bu kadar s hareketsiz kalinca kendi baslar (0 kapali)"},
  {"imu_eksen", &A.imu_eksen, 1.0f, "ileri bakan IMU ekseni (0: X, 1: Y)"},
  {"imu_yon", &A.imu_yon, 1.0f, "one egilince aci + olmali (+1/-1)"},
  {"sol_motor_yon", &A.sol_motor_yon, -1.0f, "+ gucte sol teker ileri (+1/-1)"},
  {"sag_motor_yon", &A.sag_motor_yon, 1.0f, "+ gucte sag teker ileri (+1/-1)"},
  {"sol_enk_yon", &A.sol_enk_yon, -1.0f, "ileri donuste sol sayim + (+1/-1)"},
  {"sag_enk_yon", &A.sag_enk_yon, 1.0f, "ileri donuste sag sayim + (+1/-1)"},
};
static const int ADET = sizeof(TABLO) / sizeof(TABLO[0]);
static const char* NS = "denge";

void ayarlarVarsayilan() {
  for (int i = 0; i < ADET; i++) *TABLO[i].deger = TABLO[i].varsayilan;
}

void ayarlarYukle() {
  ayarlarVarsayilan();
  Preferences p;
  if (!p.begin(NS, true)) return;  // hiç kaydedilmemiş: varsayılanlar kalır
  for (int i = 0; i < ADET; i++) {
    if (p.isKey(TABLO[i].ad)) *TABLO[i].deger = p.getFloat(TABLO[i].ad, TABLO[i].varsayilan);
  }
  p.end();
}

void ayarlarKaydet() {
  Preferences p;
  p.begin(NS, false);
  for (int i = 0; i < ADET; i++) p.putFloat(TABLO[i].ad, *TABLO[i].deger);
  p.end();
}

bool ayarYaz(const char* ad, float deger) {
  for (int i = 0; i < ADET; i++) {
    if (strcmp(ad, TABLO[i].ad) == 0) {
      *TABLO[i].deger = deger;
      return true;
    }
  }
  return false;
}

void ayarlariListele(Stream& s) {
  for (int i = 0; i < ADET; i++) {
    s.printf("  %-14s = %-10.5g // %s\n", TABLO[i].ad, *TABLO[i].deger, TABLO[i].aciklama);
  }
}
