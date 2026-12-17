// İstasyon IR alıcıları (sol, orta, sağ). İrem'in prototipindeki gibi istasyon NEC kodu yayar
// (adres 0x10, komut 0x45, 38 kHz). Her alıcı için doğru paketler kesme ile sayılır.
// Kütüphane kullanılmadı: NEC çözücü burada, motor PWM zamanlayıcılarına dokunmaz.
#pragma once
#include <Arduino.h>

constexpr uint8_t IR_ADRES = 0x10;
constexpr uint8_t IR_KOMUT = 0x45;

void irAc();                 // kesmeleri bağlar (alıcılar takılı değilken açma: boştaki pin gürültü yapar)
void irKapat();
bool irAcik();
// Son okumadan beri gelen doğru paket sayılarını verir ve sıfırlar. Diğer: kodu tutmayan çerçeve sayısı.
void irSayilariAl(uint16_t& sol, uint16_t& orta, uint16_t& sag, uint16_t& diger);
