# İstasyon IR alıcıları modülü (ESP32)

İrem'in Arduino prototipindeki üç alıcılı istasyon bulma mantığının ESP32 sürümü.
Kütüphane kullanmaz (IRremote gerekmez), NEC çerçevesini GPIO kesmesiyle kendisi çözer.
Motor PWM zamanlayıcılarına dokunmaz.

## Bağlantı (alıcılar 3.3 V ile beslenir, 5 V verme)
| Alıcı | ESP32 |
|---|---|
| Sol OUT | D34 |
| Orta OUT | D13 |
| Sağ OUT | D35 |
| VCC (150 ohm + kondansatörler üzerinden) | 3V3 |
| GND | GND |

İstasyon: NEC, adres 0x10, komut 0x45 (İrem'in IR_Verici.ino kodu). Üç vericili istasyon için 0x46 ve 0x47 de istasyon sayılır, `irKodSayilariAl` kod başına sayıları verir.

## Koda eklemek
1. `ir.h` ve `ir.cpp` dosyalarını robot kodunun klasörüne kopyala.
2. `config.h` içine: `constexpr int PIN_IR_ORTA = 13;` (PIN_IR_SOL = 34 ve PIN_IR_SAG = 35 zaten var).
3. Ana dosyada `#include "ir.h"`.
4. `irAc()` alıcıları dinlemeye başlar, `irKapat()` bırakır. Alıcılar takılı değilken açma (boştaki pin gürültü yapar).
5. `irSayilariAl(sol, orta, sag, bozuk)` son çağrıdan beri gelen doğru paket sayılarını verir ve sıfırlar.
   Yaklaşık 2 saniyede bir çağırınca İrem'in kodundaki gibi her kanalda 7-8 paket görülür.
6. Yön kararı için örnek: `irTestYaz_ornek.txt` (İrem'in eşikleri: ölü bölge 0.10, dönüş 0.30 ve 0.65, en az 2 paket).
   Bizim kodda bu, seri ekranda `test ir` komutuyla çağrılıyordu.

Not: Bu modül derlendi ama ESP32 üzerinde henüz denenmedi. Arduino prototipi 17.12.2026'da test edildi:
üç kanal ayrı ayrı doğru, verici kapalıyken 0, 40 cm'de ve iki yanda 45 derecede yön doğru.
