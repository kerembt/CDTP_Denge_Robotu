// ÇDTP Denge Robotu - sabitler ve pinler
// Pinler README §3 ile birebir aynıdır. Değiştirirsen README'yi de güncelle.
#pragma once
#include <Arduino.h>

// ---------------- Pinler ----------------
constexpr int PIN_SOL_RPWM = 25;   // Sol sürücü RPWM
constexpr int PIN_SOL_LPWM = 26;   // Sol sürücü LPWM
constexpr int PIN_SAG_RPWM = 27;   // Sağ sürücü RPWM
constexpr int PIN_SAG_LPWM = 14;   // Sağ sürücü LPWM

constexpr int PIN_SOL_ENK_A = 32;  // Sol motor sarı
constexpr int PIN_SOL_ENK_B = 33;  // Sol motor yeşil
constexpr int PIN_SAG_ENK_A = 18;  // Sağ motor sarı
constexpr int PIN_SAG_ENK_B = 19;  // Sağ motor yeşil

constexpr uint32_t ELDIVEN_IPTAL_MS = 3000;   // el bu kadar geri eğik tutulursa yanaşma iptal / istasyondan ayrılma
constexpr int PIN_SDA = 21;        // IMU SDA
constexpr int PIN_SCL = 22;        // IMU SCL
constexpr int PIN_IMU_INT = 23;    // IMU INT (şimdilik kullanılmıyor)

constexpr int PIN_EN = 4;          // Acil stop NC üzerinden 4 EN pinine gider. LOW = motorlar kapalı
constexpr int PIN_IR_SOL = 34;     // Sol TSOP OUT (sinyal varken LOW)
constexpr int PIN_IR_SAG = 35;     // Sağ TSOP OUT
constexpr int PIN_IR_ORTA = 13;    // Orta TSOP OUT (üçüncü alıcı, İrem'in devresi)
constexpr int PIN_SARJ = 36;       // VP: şarj algılama (10k/18k)
constexpr int PIN_PIL = 39;        // VN: pil ölçümü (100k/27k)
constexpr int PIN_DUGME = 0;       // Kartın BOOT tuşu: başlat/durdur (basınca LOW)
constexpr int PIN_LED = 2;         // Kartın mavi LED'i: durum göstergesi

// ---------------- PWM ----------------
constexpr uint32_t PWM_FREKANS = 20000;      // 20 kHz: duyulmaz, BTS7960 sınırı 25 kHz
constexpr uint8_t PWM_BIT = 10;              // 0..1023
constexpr int PWM_MAX = (1 << PWM_BIT) - 1;

// ---------------- Zamanlama ----------------
constexpr uint32_t IC_DONGU_US = 5000;       // 200 Hz: IMU + açı döngüsü
constexpr int DIS_DONGU_BOLEN = 4;           // 200 / 4 = 50 Hz: hız ve yön döngüsü
constexpr float DT = IC_DONGU_US / 1e6f;

// ---------------- Güvenlik ----------------
constexpr float DEVRILME_ACISI = 30.0f;          // derece; geçerse motorlar kesilir (Kerem robotu: gövde 45 derecede yere değiyor, 30 dan sonra kurtaramıyor)
constexpr float BASLAMA_ACISI = 20.0f;           // "basla" ancak bu açının içindeyken kabul edilir (şartname Ö1: ±10° den başlama)
constexpr uint32_t KOMUT_ZAMAN_ASIMI_MS = 1000;  // hız komutu gelmezse hedef 0'a döner, denge sürer
constexpr float HIZ_IVME = 2.0f;                 // hedef hız rampası, tur/s²
constexpr float DONUS_IVME = 1.0f;               // hedef dönüş rampası, tur/s²
constexpr uint32_t ELDIVEN_ZAMAN_ASIMI_MS = 1000; // eldivenden bu kadar süre paket gelmezse dur (Bluetooth açıkken kısa kopmalar olur)

// ---------------- Ölçüm ----------------
constexpr float PIL_BOLUCU = (100.0f + 27.0f) / 27.0f;   // 12.6 V -> 2.68 V
constexpr float SARJ_BOLUCU = (10.0f + 18.0f) / 18.0f;   // 5 V -> 3.2 V (ADC ~3.1 V'ta doyar)
constexpr float NOMINAL_VOLTAJ = 12.0f;                  // PWM bu voltaja göre ölçeklenir
constexpr float SARJ_ESIGI = 3.0f;                       // pogo pinde bundan fazlası = şarjda
constexpr float PIL_BOS_VOLTAJ = 9.0f;                   // 3S Li-ion: %0 (hücre başı 3.0 V)
constexpr float PIL_DOLU_VOLTAJ = 12.6f;                 // 3S Li-ion: %100 (hücre başı 4.2 V)

// ---------------- Kablosuz ----------------
// Bilgisayar (Bluetooth seri port) ve telefon (BLE) aynı adı kullanır: cihaz listesinde iki ayrı robot görünmesin.
// Kumanda sayfası robotu adıyla değil servis kimliğiyle bulur, ad değişse de çalışır.
constexpr const char* BT_ADI = "denge_43";
constexpr const char* BLE_ADI = BT_ADI;
constexpr uint32_t TELEFON_TELEMETRI_MS = 200;  // telemetri değerlerinin güncellenme aralığı (gönderim 1 Hz)

// Mobil izleme uygulaması (ÇDTP İzleme) için Wi-Fi (izleme.h). Robot kendi ağını açar,
// telefon bu ağa katılıp 192.168.4.1:WIFI_IZLEME_PORT adresine bağlanır. Kanal eldivenin ESP-NOW kanalıdır.
// Eldiven, Bluetooth ya da kablosuz güncellemede sorun çıkarsa false yap: robot bu eklentiden önceki gibi çalışır.
constexpr bool WIFI_IZLEME_ACIK = true;
constexpr const char* WIFI_AG_ADI = "CDTP-ROBOT-GR43";
constexpr const char* WIFI_AG_SIFRE = "cdtp2026";        // en az 8 karakter
constexpr uint16_t WIFI_IZLEME_PORT = 8080;
constexpr uint32_t IZLEME_GUNCELLEME_MS = 100;           // değer güncelleme ve olay denetimi (gönderim 1 Hz, olaylar anında)
constexpr bool SARJ_ALGILAMA_BAGLI = true;              // VP şarj bölücüsü takılınca true: "chg" alanı ve CHG_ON/OFF olayları gider
