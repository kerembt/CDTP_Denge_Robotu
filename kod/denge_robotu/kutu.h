// Kara kutu: dengedeyken son 40 saniyeyi 20 Hz bellekte tutar. Robot durunca (BOOT, devrilme, istasyon)
// kaydı karta yazar; güç kesilse de silinmez. Okumak için: kutu (son kayıt), kutu 1 (bir önceki) ...
#pragma once
#include <Arduino.h>

struct KutuOrnek {
  int16_t aci, hedef;      // 0.01 derece
  int16_t aciHizi;         // 0.1 derece/s
  int8_t vSol, vSag;       // 0.05 tur/s
  int8_t u;                // 1/127
  int8_t hiz;              // istenen hız, 0.02 tur/s
  uint8_t durum;           // bit 0-1 durum, 2-4 eldiven komutu, 5-6 ölçülü hareket
  uint8_t yan;             // yanaşma durumu
} __attribute__((packed));

void kutuEkle(const KutuOrnek& o, bool dengede);   // 20 Hz çağrılır
void kutuYaz(Stream& s, int geri);                 // kayıtları yazdırır (robot dengede değilken)
