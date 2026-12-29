#include "ir.h"
#include "config.h"
#include "esp_timer.h"
#include "soc/gpio_struct.h"

// NEC çerçevesi (alıcı çıkışı ters: ışık varken LOW):
//   9 ms LOW + 4.5 ms HIGH başlık, sonra 32 bit. Her bit 562 us LOW, ardından
//   562 us HIGH (0) ya da 1687 us HIGH (1). Baytlar: adres, ~adres, komut, ~komut (LSB önce).
struct IrKanal {
  uint8_t pin;
  volatile uint8_t durum;      // 0 bekle, 1 başlık LOW geldi, 2 veri
  volatile uint8_t bit;
  volatile uint32_t deger;
  volatile int64_t sonKenar;
  volatile uint16_t dogru;
  volatile uint16_t diger;
  volatile uint16_t kod[IR_KOMUT_ADET];
  volatile bool seviye;        // sonKenar'dan beri geçerli seviye
  volatile bool bekleyenVar;   // biten ama henüz işlenmeyen darbe
  volatile bool bekleyenLow;
  volatile int64_t bekleyenBas;
};

static IrKanal kanal[3] = {
  {(uint8_t)PIN_IR_SOL, 0, 0, 0, 0, 0, 0, {0, 0, 0}},
  {(uint8_t)PIN_IR_ORTA, 0, 0, 0, 0, 0, 0, {0, 0, 0}},
  {(uint8_t)PIN_IR_SAG, 0, 0, 0, 0, 0, 0, {0, 0, 0}},
};
static bool acik = false;

// Bundan kısa darbeler parazit sayılır (NEC'te en kısa darbe 562 us). Motorlar çalışırken alıcı kablolarına
// binen kısa iğneler eskiden bütün çerçeveyi bozuyordu.
constexpr int32_t PARAZIT_US = 150;

static inline bool IRAM_ATTR pinOku(uint8_t p) {
  return p < 32 ? (GPIO.in >> p) & 1 : (GPIO.in1.val >> (p - 32)) & 1;
}

static inline bool IRAM_ATTR araliktaMi(int32_t t, int32_t alt, int32_t ust) { return t >= alt && t <= ust; }

// Süzgeçten geçmiş bir darbeyi (LOW ya da HIGH, süresi t) çerçeveye işler.
static void IRAM_ATTR irDarbe(IrKanal* k, bool bitenLow, int32_t t) {
  if (t > 15000) k->durum = 0;     // uzun boşluk: yeni çerçeve

  switch (k->durum) {
    case 0:
      if (bitenLow && araliktaMi(t, 7000, 11000)) k->durum = 1;
      break;
    case 1:
      if (!bitenLow && araliktaMi(t, 3500, 5500)) {
        k->durum = 2; k->bit = 0; k->deger = 0;
      } else {
        k->durum = 0;  // tekrar kodu (2.25 ms) ya da bozuk başlık
      }
      break;
    case 2:
      if (bitenLow) {
        if (!araliktaMi(t, 250, 900)) { k->durum = 0; k->diger++; }
      } else {
        if (araliktaMi(t, 250, 900)) {
          k->bit++;
        } else if (araliktaMi(t, 1200, 2200)) {
          k->deger |= (1UL << k->bit);
          k->bit++;
        } else {
          k->durum = 0; k->diger++;
          break;
        }
        if (k->bit >= 32) {
          uint8_t b0 = k->deger, b1 = k->deger >> 8, b2 = k->deger >> 16, b3 = k->deger >> 24;
          if ((uint8_t)(b0 ^ b1) == 0xFF && (uint8_t)(b2 ^ b3) == 0xFF && b0 == IR_ADRES &&
              b2 >= IR_KOMUT && b2 < IR_KOMUT + IR_KOMUT_ADET) {
            k->dogru++;
            k->kod[b2 - IR_KOMUT]++;
          } else {
            k->diger++;
          }
          k->durum = 0;
        }
      }
      break;
  }
}

// Kenar kesmesi. Biten darbe hemen işlenmez, arkasından gelen darbenin parazit olmadığı görülünce işlenir.
// Araya kısa bir iğne girerse iğne atılır, önceki darbe kaldığı yerden sürer.
static void IRAM_ATTR irKesme(void* arg) {
  IrKanal* k = (IrKanal*)arg;
  int64_t simdi = esp_timer_get_time();
  bool yeni = pinOku(k->pin);         // kenardan sonraki seviye
  if (yeni == k->seviye) return;      // iğne kesmeden kısa sürdü, seviye değişmedi
  int64_t t = simdi - k->sonKenar;
  k->seviye = yeni;
  if (t < PARAZIT_US && k->bekleyenVar) {
    k->sonKenar = k->bekleyenBas;     // iğneyi yok say: bekleyen darbe devam ediyor
    k->bekleyenVar = false;
    return;
  }
  if (k->bekleyenVar) {
    int64_t tb = k->sonKenar - k->bekleyenBas;
    irDarbe(k, k->bekleyenLow, tb > 1000000 ? 1000000 : (int32_t)tb);
  }
  k->bekleyenVar = true;
  k->bekleyenLow = yeni;              // HIGH'a çıktıysa biten darbe LOW (ışık) idi
  k->bekleyenBas = k->sonKenar;
  k->sonKenar = simdi;
}

void irAc() {
  if (acik) return;
  for (auto& k : kanal) {
    pinMode(k.pin, INPUT);
    k.durum = 0; k.dogru = 0; k.diger = 0; k.sonKenar = esp_timer_get_time();
    k.seviye = pinOku(k.pin); k.bekleyenVar = false;
    for (auto& c : k.kod) c = 0;
    attachInterruptArg(digitalPinToInterrupt(k.pin), irKesme, &k, CHANGE);
  }
  acik = true;
}

void irKapat() {
  if (!acik) return;
  for (auto& k : kanal) detachInterrupt(digitalPinToInterrupt(k.pin));
  acik = false;
}

bool irAcik() { return acik; }

void irSayilariAl(uint16_t& sol, uint16_t& orta, uint16_t& sag, uint16_t& diger) {
  noInterrupts();
  sol = kanal[0].dogru; orta = kanal[1].dogru; sag = kanal[2].dogru;
  diger = kanal[0].diger + kanal[1].diger + kanal[2].diger;
  for (auto& k : kanal) { k.dogru = 0; k.diger = 0; }
  interrupts();
}

void irKodSayilariAl(uint16_t kod[IR_KOMUT_ADET]) {
  noInterrupts();
  for (uint8_t i = 0; i < IR_KOMUT_ADET; i++) {
    kod[i] = 0;
    for (auto& k : kanal) { kod[i] += k.kod[i]; k.kod[i] = 0; }
  }
  interrupts();
}
