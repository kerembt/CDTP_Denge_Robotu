#include "ota.h"
#include <Update.h>
#include "esp_ota_ops.h"
#include "esp_wifi.h"

static bool hata(Stream& k, const char* sebep) {
  k.printf("OTA HATA %s\n", sebep);
  if (Update.isRunning()) Update.abort();
  return false;
}

bool otaCalistir(Stream& kanal, uint32_t boyut, const char* md5) {
  if (boyut == 0) return hata(kanal, "boyut 0");
  if (!md5 || strlen(md5) != 32) return hata(kanal, "md5 32 karakter olmali");
  // Kart "Huge APP" bölümlemesiyle yüklendiyse tek yazılım bölümü vardır; üstüne yazmak kartı çökertir
  if (esp_ota_get_next_update_partition(NULL) == esp_ota_get_running_partition())
    return hata(kanal, "tek yazilim bolumu var: bir kez USB ile robot_guncelle_USB.bat calistir");
  // Robotun Wi-Fi ağına bağlı telefonlar belleği dolduruyor, yükleme tamponuna yer kalmıyordu: önce ağdan düşür
  esp_wifi_deauth_sta(0);
  delay(300);
  if (!Update.begin(boyut)) {
    kanal.printf("bos bellek: %u, en buyuk parca: %u\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    if (Update.getError() == UPDATE_ERROR_OK)
      return hata(kanal, "bellek yetmedi: telefonlari robotun Wi-Fi agindan cikar, robotu kapatip ac");
    return hata(kanal, "yer yok: Partition Scheme 'Minimal SPIFFS (OTA)' olmali");
  }
  if (!Update.setMD5(md5)) return hata(kanal, "md5 gecersiz");

  // Kanalda kalmış eski baytları temizle
  while (kanal.available()) kanal.read();
  kanal.printf("OTA HAZIR %u\n", (unsigned)OTA_BLOK);

  static uint8_t tampon[OTA_BLOK];
  uint32_t toplam = 0;
  while (toplam < boyut) {
    size_t kalan = boyut - toplam;
    size_t istenen = kalan < OTA_BLOK ? kalan : OTA_BLOK;
    size_t gelen = 0;
    uint32_t son = millis();
    while (gelen < istenen) {
      int n = kanal.available();
      if (n > 0) {
        size_t al = (size_t)n < istenen - gelen ? (size_t)n : istenen - gelen;
        gelen += kanal.readBytes(tampon + gelen, al);
        son = millis();
      } else if (millis() - son > 10000) {
        return hata(kanal, "zaman asimi (baglanti koptu mu?)");
      } else {
        delay(1);
      }
    }
    if (Update.write(tampon, gelen) != gelen) return hata(kanal, Update.errorString());
    toplam += gelen;
    kanal.printf("OTA OK %lu\n", (unsigned long)toplam);
  }

  if (!Update.end(true)) return hata(kanal, Update.errorString());  // MD5 burada denetlenir
  kanal.println(F("OTA BITTI. Robot yeniden basliyor."));
  kanal.flush();
  delay(800);
  ESP.restart();
  return true;
}
