// USB seri port + Bluetooth seri port birlikte.
// Yazılan her şey ikisine de gider; komutlar ikisinden de okunur.
// Bilgisayarda: Bluetooth ayarlarından "denge_43" ile eşleştir, Windows bir COM portu açar.
// Arduino IDE'de o portu seçip Seri Port Ekranı'nı 115200 ile aç.
#pragma once
#include <Arduino.h>
#include <BluetoothSerial.h>
#include "esp_bt.h"

class Iletisim : public Stream {
 public:
  BluetoothSerial bt;
  uint32_t btBaglanti = 0, btKopma = 0, btSonKopmaMs = 0;  // açılıştan beri

  void begin(const char* btAdi) {
    Serial.setRxBufferSize(1024);  // kablosuz güncelleme USB'den de yapılabilsin (blok 480 bayt)
    Serial.begin(115200);
    // Seri portun yayın gücü varsayılanda düşük (en çok +3 dBm); +9 dBm bağlantıyı sağlamlaştırır.
    // Bluetooth görünür olmadan önce ayarlanmalı.
    if (btStart()) esp_bredr_tx_power_set(ESP_PWR_LVL_P3, ESP_PWR_LVL_P9);
    btHazir = bt.begin(btAdi);
  }
  // Döngüden çağrılır: bağlantı ve kopmaları sayar ('durum' yazar)
  void btIzle() {
    bool b = btBagli();
    if (b && !btOnceki) btBaglanti++;
    if (!b && btOnceki) { btKopma++; btSonKopmaMs = millis(); }
    btOnceki = b;
  }
  bool btBagli() { return btHazir && bt.hasClient(); }

  size_t write(uint8_t c) override {
    Serial.write(c);
    if (btBagli()) bt.write(c);
    return 1;
  }
  size_t write(const uint8_t* buf, size_t n) override {
    Serial.write(buf, n);
    if (btBagli()) bt.write(buf, n);
    return n;
  }
  int available() override { return Serial.available() + (btHazir ? bt.available() : 0); }
  int read() override {
    if (Serial.available()) { sonKaynakBt = false; return Serial.read(); }
    if (btHazir && bt.available()) { sonKaynakBt = true; return bt.read(); }
    return -1;
  }
  // Son okunan bayt hangi porttan geldiyse o (kablosuz güncelleme yalnız o porttan yürür)
  Stream& kaynak() { return sonKaynakBt ? (Stream&)bt : (Stream&)Serial; }
  int peek() override {
    if (Serial.available()) return Serial.peek();
    return btHazir ? bt.peek() : -1;
  }
  void flush() override { Serial.flush(); }

 private:
  bool btHazir = false;
  bool btOnceki = false;
  bool sonKaynakBt = false;
};

extern Iletisim Log;
