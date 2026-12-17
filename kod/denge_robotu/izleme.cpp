#include "izleme.h"
#include "GloveBytes.h"  // ESPNOW_CHANNEL: erişim noktası eldivenle aynı kanalda açılır
#include <WiFi.h>

// Telemetri 1 Hz (şartname Ö4.1). Olaylar beklemeden gider.
static const uint32_t TEL_ARALIGI_MS = 1000;
// Uygulama 500 ms'de bir ping atar. 5 s hiç bayt gelmezse bağlantı ölmüş sayılır ve kapatılır
// (telefon Wi-Fi'dan habersiz çıktığında yarım kalan bağlantı yeni bağlantıyı engellemesin).
static const uint32_t SESSIZLIK_SINIRI_MS = 5000;
static const uint8_t EN_FAZLA_ISTEMCI = 2;  // erişim noktasına aynı anda bağlanabilecek cihaz

struct Olay {
  uint32_t ms;
  char ad[20];
};

static WiFiServer* sunucu = nullptr;
static QueueHandle_t olayKuyrugu = nullptr;
static portMUX_TYPE kilit = portMUX_INITIALIZER_UNLOCKED;
static IzlemeVerisi veri = {false, 0.0f, false, 0.0f, 0, false, false, "IDLE", "STOP", false};

static volatile bool bagli = false;
static volatile uint32_t baglantiSayisi = 0, telSayisi = 0, olaySayisi = 0, pingSayisi = 0;
static bool hazir = false;
static char agAdiK[33] = "";
static uint16_t portK = 0;
static uint32_t sira = 0;  // yalnız gönderim görevinde artar

static void olayEkle(const char* ad) {
  if (!bagli || olayKuyrugu == nullptr) return;  // dinleyen yoksa biriktirme (bayat olay gitmesin)
  Olay o;
  o.ms = millis();
  strlcpy(o.ad, ad, sizeof(o.ad));
  xQueueSend(olayKuyrugu, &o, 0);  // kuyruk doluysa düşer; ana döngü beklemez
}

void izlemeTelemetri(const IzlemeVerisi& v) {
  static IzlemeVerisi onceki;
  static bool ilk = true;
  if (!ilk) {
    if (v.devrik && !onceki.devrik) olayEkle("FALL");
    if (v.sarjVar && onceki.sarjVar && v.sarjda != onceki.sarjda) olayEkle(v.sarjda ? "CHG_ON" : "CHG_OFF");
    if (strcmp(v.mod, onceki.mod) != 0) {
      char ad[20];
      snprintf(ad, sizeof(ad), "MODE_%s", v.mod);
      olayEkle(ad);
    }
  }
  ilk = false;
  onceki = v;
  portENTER_CRITICAL(&kilit);
  veri = v;
  portEXIT_CRITICAL(&kilit);
}

bool izlemeBagli() { return bagli; }

// ---------------- Gönderim görevi (çekirdek 0) ----------------

static bool yaz(WiFiClient& c, const char* s, int n) {
  if (n <= 0) return true;
  return c.write(reinterpret_cast<const uint8_t*>(s), n) == (size_t)n;
}

static int telemetriSatiri(char* b, size_t n) {
  IzlemeVerisi v;
  portENTER_CRITICAL(&kilit);
  v = veri;
  portEXIT_CRITICAL(&kilit);
  int k = snprintf(b, n, "{\"t\":\"tel\",\"seq\":%lu,\"ms\":%lu", (unsigned long)++sira, (unsigned long)millis());
  if (v.egimVar && isfinite(v.egim)) k += snprintf(b + k, n - k, ",\"tilt\":%.2f", v.egim);
  if (v.pilVar && isfinite(v.pilV)) k += snprintf(b + k, n - k, ",\"bat\":%u,\"vbat\":%.2f", v.pilYuzde, v.pilV);
  if (v.sarjVar) k += snprintf(b + k, n - k, ",\"chg\":%s", v.sarjda ? "true" : "false");
  k += snprintf(b + k, n - k, ",\"mode\":\"%s\",\"cmd\":\"%s\",\"fall\":%s}\n", v.mod, v.komut,
                v.devrik ? "true" : "false");
  return k < (int)n ? k : (int)n - 1;
}

// Gelen satır: yalnız ping'e cevap verilir ({"t":"ping","id":57}). JSON kütüphanesi gerekmez.
static void satirIsle(WiFiClient& c, const char* s) {
  if (strstr(s, "\"ping\"") == nullptr) return;
  const char* p = strstr(s, "\"id\"");
  if (p == nullptr) return;
  p += 4;
  while (*p == ' ' || *p == ':') p++;
  char* son;
  long id = strtol(p, &son, 10);
  if (son == p) return;
  char b[40];
  int n = snprintf(b, sizeof(b), "{\"t\":\"pong\",\"id\":%ld}\n", id);
  if (yaz(c, b, n)) pingSayisi++;
}

static void izlemeGorevi(void*) {
  WiFiClient istemci;
  bool var = false;
  char satir[128];
  size_t uz = 0;
  bool tasti = false;
  bool telHemen = false;
  uint32_t sonTel = 0, sonGelen = 0;
  char b[200];

  for (;;) {
    // Yeni bağlantı gelirse eskisi bırakılır: telefon kopup yeniden bağlandığında beklemesin.
    WiFiClient yeni = sunucu->available();
    if (yeni) {
      if (var) istemci.stop();
      istemci = yeni;
      istemci.setNoDelay(true);
      var = true;
      uz = 0;
      tasti = false;
      sonGelen = millis();
      telHemen = true;  // bağlanır bağlanmaz güncel durum gitsin
      xQueueReset(olayKuyrugu);
      bagli = true;
      baglantiSayisi++;
    }

    if (var && (!istemci.connected() || millis() - sonGelen > SESSIZLIK_SINIRI_MS)) {
      istemci.stop();
      var = false;
      bagli = false;
    }
    if (!var) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    // Telefondan gelenler (ping / hello)
    while (istemci.available() > 0) {
      int c = istemci.read();
      if (c < 0) break;
      sonGelen = millis();
      if (c == '\n') {
        if (!tasti) {
          satir[uz] = 0;
          satirIsle(istemci, satir);
        }
        uz = 0;
        tasti = false;
      } else if (c != '\r') {
        if (uz < sizeof(satir) - 1) satir[uz++] = (char)c;
        else tasti = true;  // çok uzun satır: tamamı atılır
      }
    }

    // Olaylar
    Olay o;
    while (xQueueReceive(olayKuyrugu, &o, 0) == pdTRUE) {
      int n = snprintf(b, sizeof(b), "{\"t\":\"evt\",\"seq\":%lu,\"ms\":%lu,\"ev\":\"%s\"}\n",
                       (unsigned long)++sira, (unsigned long)o.ms, o.ad);
      if (yaz(istemci, b, n)) olaySayisi++;
    }

    // 1 Hz telemetri
    if (telHemen || millis() - sonTel >= TEL_ARALIGI_MS) {
      telHemen = false;
      sonTel = millis();
      if (yaz(istemci, b, telemetriSatiri(b, sizeof(b)))) telSayisi++;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

bool izlemeBaslat(const char* agAdi, const char* sifre, uint16_t port) {
  olayKuyrugu = xQueueCreate(8, sizeof(Olay));
  if (olayKuyrugu == nullptr) return false;
  // Eldivenin STA arayüzü korunur, yanına erişim noktası eklenir (WIFI_AP_STA). Tek radyo olduğu için
  // kanal eldivenin ESP-NOW kanalıyla aynı olmalı.
  if (!WiFi.softAP(agAdi, sifre, ESPNOW_CHANNEL, 0, EN_FAZLA_ISTEMCI)) return false;
  sunucu = new WiFiServer(port);
  if (sunucu == nullptr) return false;
  sunucu->begin();
  sunucu->setNoDelay(true);
  strlcpy(agAdiK, agAdi, sizeof(agAdiK));
  portK = port;
  if (xTaskCreatePinnedToCore(izlemeGorevi, "wifi_izleme", 6144, nullptr, 1, nullptr, 0) != pdPASS) return false;
  hazir = true;
  return true;
}

void izlemeDurum(Stream& s) {
  if (!hazir) {
    s.println(F("Wi-Fi izleme: KAPALI"));
    return;
  }
  s.printf("Wi-Fi izleme: ag '%s', %s:%u, kanal %d, %u cihaz agda, %s\n", agAdiK, WiFi.softAPIP().toString().c_str(),
           portK, (int)WiFi.channel(), (unsigned)WiFi.softAPgetStationNum(), bagli ? "UYGULAMA BAGLI" : "uygulama bagli degil");
  s.printf("  %lu baglanti, %lu telemetri, %lu olay, %lu ping cevabi\n", (unsigned long)baglantiSayisi,
           (unsigned long)telSayisi, (unsigned long)olaySayisi, (unsigned long)pingSayisi);
}
