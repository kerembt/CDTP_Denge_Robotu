#include "imu.h"
#include "config.h"
#include "ayarlar.h"
#include <driver/gpio.h>
#include <Preferences.h>

static const uint8_t ADR = 0x68;           // AD0 boş -> 0x68
static const float GYRO_OLCEK = 65.5f;     // ±500 °/s
static float gyroBiasX = 0.0f, gyroBiasY = 0.0f;  // derece/s, ham eksende
static int16_t ham[7];

// ---- I2C, pinler doğrudan sürülerek ----
// ESP32'nin donanım I2C sürücüsü hatta bir parazit ya da anlık kopma olunca yaklaşık 1 s kilitleniyordu; bu sürede denge
// döngüsü durup robot düşüyordu (30 Aralık, pinler çarpınca). Burada hiçbir adım beklemez: hata olursa okuma false
// döner, hat 9 saat darbesiyle açılır ve 5 ms sonra yeniden okunur.
static uint32_t i2cSayac[4] = {};   // hata türü: SCL yükselmedi, SDA takılı, sensör onay vermedi, ikinci okumada düzeldi
static inline void sda(bool y) { gpio_set_level((gpio_num_t)PIN_SDA, y); }
static inline void bek() { delayMicroseconds(5); }   // yaklaşık 100 kHz, uzun kablo için
static bool scl(bool y) {
  gpio_set_level((gpio_num_t)PIN_SCL, y);
  if (y) {   // hat yükselmiyorsa (kısa devre, saat uzatma) en çok 200 us bekle
    uint32_t t0 = micros();
    while (!gpio_get_level((gpio_num_t)PIN_SCL)) {
      if (micros() - t0 < 200) continue;
      if (gpio_get_level((gpio_num_t)PIN_SCL)) break;   // araya kesme girmiş, hat aslında yükselmiş
      i2cSayac[0]++;
      return false;
    }
  }
  bek();
  return true;
}
static void hatBaslat() {
  gpio_config_t c = {};
  c.pin_bit_mask = (1ULL << PIN_SDA) | (1ULL << PIN_SCL);
  c.mode = GPIO_MODE_INPUT_OUTPUT_OD;
  c.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&c);
  sda(1);
  scl(1);
}
static void dur_() { sda(0); bek(); scl(1); sda(1); bek(); }
// Yarıda kalmış bir okumada sensör SDA'yı aşağıda tutar: bırakana kadar saat ver
static void hatAc() {
  sda(1);
  for (uint8_t i = 0; i < 9; i++) { scl(0); if (!scl(1)) return; }
  scl(0);
  dur_();
}
static bool basla_() {
  sda(1); bek();
  if (!scl(1)) return false;
  if (!gpio_get_level((gpio_num_t)PIN_SDA)) { i2cSayac[1]++; return false; }
  sda(0); bek();
  scl(0);
  return true;
}
static bool gonder(uint8_t b) {
  for (uint8_t i = 0; i < 8; i++) {
    sda(b & 0x80);
    b <<= 1;
    if (!scl(1)) return false;
    scl(0);
  }
  sda(1);
  if (!scl(1)) return false;
  bool onay = !gpio_get_level((gpio_num_t)PIN_SDA);
  if (!onay) i2cSayac[2]++;
  scl(0);
  return onay;
}
static bool al(uint8_t& b, bool devam) {
  b = 0;
  sda(1);
  for (uint8_t i = 0; i < 8; i++) {
    if (!scl(1)) return false;
    b = (b << 1) | gpio_get_level((gpio_num_t)PIN_SDA);
    scl(0);
  }
  sda(!devam);
  if (!scl(1)) return false;
  scl(0);
  sda(1);
  return true;
}
static bool sonuc(bool tamam) {
  if (tamam) dur_(); else hatAc();
  return tamam;
}

static bool yaz(uint8_t reg, uint8_t deger) {
  return sonuc(basla_() && gonder(ADR << 1) && gonder(reg) && gonder(deger));
}

static bool oku(uint8_t reg, uint8_t* buf, int n) {
  bool t = basla_() && gonder(ADR << 1) && gonder(reg) && basla_() && gonder((ADR << 1) | 1);
  for (int i = 0; t && i < n; i++) t = al(buf[i], i < n - 1);
  return sonuc(t);
}

static bool ayarla() {
  bool ok = yaz(0x6B, 0x01);           // uyan, saat: gyro X PLL
  ok &= yaz(0x19, 4);                  // örnekleme: 1 kHz / (1+4) = 200 Hz
  ok &= yaz(0x1A, 3);                  // alçak geçiren filtre ~44 Hz
  ok &= yaz(0x1B, 0x08);               // gyro ±500 °/s
  ok &= yaz(0x1C, 0x08);               // ivme ±4 g
  return ok;
}

uint8_t imuKimlik() {
  uint8_t k = 0;
  if (!oku(0x75, &k, 1)) return 0;
  return k;
}

bool imuBaslat() {
  hatBaslat();
  hatAc();
  delay(20);
  if (!yaz(0x6B, 0x80)) return false;  // reset
  delay(100);
  bool ok = ayarla();
  delay(50);
  return ok && imuKimlik() != 0;
}

static bool hamOku() {
  uint8_t b[14];
  if (!oku(0x3B, b, 14)) {   // tek seferlik parazit: hemen bir daha dene (1,7 ms)
    if (!oku(0x3B, b, 14)) return false;
    i2cSayac[3]++;
  }
  int16_t h[7];
  for (int i = 0; i < 7; i++) h[i] = (int16_t)((b[2 * i] << 8) | b[2 * i + 1]);
  // Beslemesi bir an kesilen sensör uykuda ve sıfır verir, hat havada kalınca hep -1 okunur: ayarları yeniden yaz
  if ((h[0] == 0 && h[1] == 0 && h[2] == 0) || (h[0] == -1 && h[1] == -1 && h[2] == -1)) { ayarla(); return false; }
  for (int i = 0; i < 7; i++) ham[i] = h[i];
  return true;
}

// Z yukarı. Öne doğru bakan eksen ayarla seçilir (imu_eksen):
//  0: X ileri. Öne eğilince ax = -g·sinθ -> θ = atan2(-ax, az), eğim hızı = +gy
//  1: Y ileri. Öne eğilince ay = -g·sinθ -> θ = atan2(-ay, az), eğim hızı = -gx
// Kart 180° ters takıldıysa imu_yon = -1 açıyı ve hızı birlikte çevirir.
static bool yEkseni() { return A.imu_eksen > 0.5f; }

bool imuOku(float& ivmeAci, float& hiz) {
  if (!hamOku()) return false;
  float ax = ham[0], ay = ham[1], az = ham[2], gx = ham[4], gy = ham[5];
  if (yEkseni()) {
    ivmeAci = A.imu_yon * atan2f(-ay, az) * RAD_TO_DEG;
    hiz = A.imu_yon * -(gx / GYRO_OLCEK - gyroBiasX);
  } else {
    ivmeAci = A.imu_yon * atan2f(-ax, az) * RAD_TO_DEG;
    hiz = A.imu_yon * (gy / GYRO_OLCEK - gyroBiasY);
  }
  return true;
}

bool imuGyroKalibre(int ornek) {
  double tx = 0, ty = 0, kare = 0;
  int n = 0;
  for (int i = 0; i < ornek; i++) {
    if (hamOku()) {
      float gx = ham[4] / GYRO_OLCEK, gy = ham[5] / GYRO_OLCEK;
      float g = yEkseni() ? gx : gy;
      tx += gx;
      ty += gy;
      kare += (double)g * g;
      n++;
    }
    delay(3);
  }
  if (n < ornek / 2) return false;
  gyroBiasX = tx / n;
  gyroBiasY = ty / n;
  float ort = yEkseni() ? gyroBiasX : gyroBiasY;
  float sapma = sqrt(fmax(0.0, kare / n - (double)ort * ort));
  return sapma < 1.5f;  // °/s; üstü = kalibrasyon sırasında hareket vardı
}

float imuGyroBias() { return yEkseni() ? gyroBiasX : gyroBiasY; }

void imuBiasKaydet() {
  Preferences p;
  if (!p.begin("imu", false)) return;
  p.putFloat("bias_x", gyroBiasX);
  p.putFloat("bias_y", gyroBiasY);
  p.end();
}

bool imuBiasYukle() {
  Preferences p;
  if (!p.begin("imu", true)) return false;
  bool var = p.isKey("bias_x") && p.isKey("bias_y");
  if (var) {
    gyroBiasX = p.getFloat("bias_x", 0.0f);
    gyroBiasY = p.getFloat("bias_y", 0.0f);
  }
  p.end();
  return var;
}

// 1 saniyelik pencere (200 okuma). Durgunluk ölçütleri:
//   ileri eksendeki gyro titreşimi (std) < TAKIP_STD derece/s
//   ivmeölçer açısının pencere içindeki değişimi < TAKIP_ACI derece (yavaş ve düzgün dönüşü de yakalar)
static const int TAKIP_PENCERE = 200;
static const float TAKIP_STD = 0.6f;
static const float TAKIP_ACI = 0.6f;
static double tkX = 0, tkY = 0, tkKare = 0;
static float tkAciMin = 1e9f, tkAciMax = -1e9f;
static int tkN = 0;

bool imuBiasTakip(float& eski, float& yeni) {
  float gx = ham[4] / GYRO_OLCEK, gy = ham[5] / GYRO_OLCEK;
  float g = yEkseni() ? gx : gy;
  float aci = (yEkseni() ? atan2f(-(float)ham[1], ham[2]) : atan2f(-(float)ham[0], ham[2])) * RAD_TO_DEG;
  tkX += gx;
  tkY += gy;
  tkKare += (double)g * g;
  tkAciMin = fminf(tkAciMin, aci);
  tkAciMax = fmaxf(tkAciMax, aci);
  if (++tkN < TAKIP_PENCERE) return false;
  float ortX = tkX / tkN, ortY = tkY / tkN;
  float ort = yEkseni() ? ortX : ortY;
  float std = sqrt(fmax(0.0, tkKare / tkN - (double)ort * ort));
  bool durgun = std < TAKIP_STD && (tkAciMax - tkAciMin) < TAKIP_ACI;
  tkX = tkY = tkKare = 0;
  tkAciMin = 1e9f;
  tkAciMax = -1e9f;
  tkN = 0;
  if (!durgun) return false;
  eski = imuGyroBias();
  gyroBiasX = ortX;
  gyroBiasY = ortY;
  yeni = imuGyroBias();
  return true;
}

void imuSonHam(int16_t out[7]) {
  for (int i = 0; i < 7; i++) out[i] = ham[i];
}

void imuHataYaz(Stream& s) {
  s.printf("IMU hat hatalari: SCL %lu, SDA %lu, onay yok %lu, ikinci okumada duzelen %lu\n", (unsigned long)i2cSayac[0],
           (unsigned long)i2cSayac[1], (unsigned long)i2cSayac[2], (unsigned long)i2cSayac[3]);
}

void i2cTara(Stream& s) {
  int bulunan = 0;
  for (uint8_t a = 1; a < 127; a++) {
    if (sonuc(basla_() && gonder(a << 1))) {
      s.printf("  0x%02X bulundu%s\n", a, a == 0x68 ? " (MPU6050)" : "");
      bulunan++;
    }
  }
  if (!bulunan) s.println(F("  Hicbir cihaz yok. SDA=D21, SCL=D22, VCC=3.3V, GND kablolarini kontrol et."));
}
