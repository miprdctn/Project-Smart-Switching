#define BLYNK_TEMPLATE_ID "TMPL6UjRokPoE"
#define BLYNK_TEMPLATE_NAME "Smart Switching"
#define BLYNK_AUTH_TOKEN "oBIjcmgBYpcHrRyeLUIGpJ6TJGZ5qINS"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <RTClib.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include "DHT.h"

// --- BLYNK AUTH ---
char auth[] = BLYNK_AUTH_TOKEN;

// --- WiFi utama & cadangan ---
char ssid1[] = "Redmi 12";
char pass1[] = "rehand0404";

char ssid2[] = "";
char pass2[] = "";

bool wifiConnected = false;

// --- PIN DEFINISI ---
#define LDR_PIN 36
#define RELAY_CH1 25
#define RELAY_CH2 26
#define RELAY_CH3 27
#define DHT_PIN1 14
#define DHT_PIN2 33
#define DHTTYPE DHT11

// --- VARIABEL SENSOR ---
int ldrValue = 0;
float humi1, tempC1;
float humi2, tempC2;
//batas suhu untuk kandang 3
float batasSuhu3 = 32.0;

bool dht1_ok = true;
bool dht2_ok = true;
bool manual1 = false;
bool manual2 = false;
bool manual3 = false;

// --- OBJEK SENSOR & RTC ---
RTC_DS3231 rtc;
DHT dhtS1(DHT_PIN1, DHTTYPE);
DHT dhtS2(DHT_PIN2, DHTTYPE);

BlynkTimer timer;
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 28800); // GMT+8 (Makassar)

// FUNGSI KONEKSI WIFI
void connectWiFi() {
  Serial.println("\nMenghubungkan ke WiFi utama...");
  WiFi.begin(ssid1, pass1);
  unsigned long startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 8000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n Terhubung ke WiFi utama!");
    wifiConnected = true;
    return;
  }

  Serial.println("\n WiFi utama gagal, mencoba WiFi cadangan...");
  WiFi.begin(ssid2, pass2);
  startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 8000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n Terhubung ke WiFi cadangan!");
    wifiConnected = true;
  } else {
    Serial.println("\n Gagal terhubung ke kedua jaringan WiFi!");
    wifiConnected = false;
  }
}

// SETUP

void setup() {
  Serial.begin(9600);

  pinMode(LDR_PIN, INPUT);
  pinMode(RELAY_CH1, OUTPUT);
  pinMode(RELAY_CH2, OUTPUT);
  pinMode(RELAY_CH3, OUTPUT);

  dhtS1.begin();
  dhtS2.begin();

  if (!rtc.begin()) {
    Serial.println("RTC module tidak ditemukan!");
    while (1);
  }

  connectWiFi();

  if (wifiConnected) {
    timeClient.begin();
    if (timeClient.update()) {
      rtc.adjust(DateTime(timeClient.getEpochTime()));
      Serial.println(" RTC disinkronkan via NTP (internet).");
    } else {
      Serial.println(" Gagal sinkron NTP, pakai waktu RTC lama.");
    }

    Blynk.begin(auth, WiFi.SSID().c_str(), WiFi.psk().c_str(), "blynk.cloud", 80);
  } else {
    Serial.println("Tidak ada WiFi, sistem berjalan lokal (offline).");
  }

  timer.setInterval(1000L, bacaSemua);
  Serial.println("Setup complete!");
}


// LOOP UTAMA

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(" WiFi terputus! Mencoba reconnect...");
    connectWiFi();
  }

  if (wifiConnected) Blynk.run();
  timer.run();
}


// PEMBACAAN SENSOR & LAMPU

void bacaSemua() {
  bacaRTC();
  bacaLDR();
  bacaDHT();

  if (!manual1) lampu1();
  if (!manual2) lampu2();
  if (!manual3) lampu3();

  dataBlynk();
}

void bacaRTC() {
  DateTime now = rtc.now();
  Serial.print("Waktu: ");
  Serial.println(now.timestamp());
}

void bacaLDR() {
  ldrValue = analogRead(LDR_PIN);
  Serial.print("LDR Value: ");
  Serial.println(ldrValue);
}

void bacaDHT() {
  float newHumi1 = dhtS1.readHumidity();
  float newTempC1 = dhtS1.readTemperature();
  float newHumi2 = dhtS2.readHumidity();
  float newTempC2 = dhtS2.readTemperature();

  if (isnan(newTempC1) || isnan(newHumi1)) dht1_ok = false;
  else { dht1_ok = true; tempC1 = newTempC1; humi1 = newHumi1; }

  if (isnan(newTempC2) || isnan(newHumi2)) dht2_ok = false;
  else { dht2_ok = true; tempC2 = newTempC2; humi2 = newHumi2; }

  Serial.print(" Kandang1: ");
  Serial.print(dht1_ok ? String(tempC1) + "C, " + String(humi1) + "%" : "Error");
  Serial.print(" | Kandang2: ");
  Serial.println(dht2_ok ? String(tempC2) + "C, " + String(humi2) + "%" : "Error");
}

// LOGIKA LAMPU

void lampu1() {
  DateTime now = rtc.now();
  int jam = now.hour();

  if (tempC1 >= 35) {
    digitalWrite(RELAY_CH3, LOW);
    Serial.println("Lampu 1 OFF (Suhu > 35C)");
  } else if ((jam >= 18 || jam < 6) && ldrValue < 1500) {
    digitalWrite(RELAY_CH3, HIGH);
  } else if (tempC1 < 28 && dht1_ok) {
    digitalWrite(RELAY_CH3, HIGH);
  } else {
    digitalWrite(RELAY_CH3, LOW);
  }
}

void lampu2() {
  DateTime now = rtc.now();
  int jam = now.hour();

  if (tempC2 >= 28) {
    digitalWrite(RELAY_CH2, LOW);
    Serial.println("Lampu 2 OFF (Suhu > 28C)");
  } else if ((jam >= 18 || jam < 6) && ldrValue < 1500) {
    digitalWrite(RELAY_CH2, HIGH);
  } else {
    digitalWrite(RELAY_CH2, LOW);
  }
}

void lampu3() {
  DateTime now = rtc.now();
  int jam = now.hour();

  if (tempC2 >= batasSuhu3 && dht2_ok) {
    digitalWrite(RELAY_CH1, LOW);
    Serial.println("Lampu 3 OFF (Suhu > batas)");
  } else if (jam >= 20 || jam < 8) {
    digitalWrite(RELAY_CH1, HIGH);
  } else {
    digitalWrite(RELAY_CH1, LOW);
  }
}

// DATA KE BLYNK

void dataBlynk() {
  if (wifiConnected) {
    if (dht1_ok) Blynk.virtualWrite(V0, tempC1);
    else Blynk.virtualWrite(V0, "error");

    if (dht2_ok) Blynk.virtualWrite(V2, tempC2);
    else Blynk.virtualWrite(V2, "error");

    Blynk.virtualWrite(V4, digitalRead(RELAY_CH1));
    Blynk.virtualWrite(V5, digitalRead(RELAY_CH2));
    Blynk.virtualWrite(V6, digitalRead(RELAY_CH3));
  }
}

// FUNGSI MANUAL (BLYNK SWITCH)

BLYNK_WRITE(V7) {
  int tombol = param.asInt();
  manual1 = true;
  digitalWrite(RELAY_CH3, tombol);
  Serial.println(tombol ? "Lampu 1 (anakan) ON" : "Lampu 1 (anakan) OFF");
}

BLYNK_WRITE(V8) {
  int tombol = param.asInt();
  manual2 = true;
  digitalWrite(RELAY_CH2, tombol);
  Serial.println(tombol ? "Lampu 2 (remaja) ON" : "Lampu 2 (remaja) OFF");
}

BLYNK_WRITE(V9) {
  int tombol = param.asInt();
  manual3 = true;
  digitalWrite(RELAY_CH1, tombol);
  Serial.println(tombol ? "Lampu 3 (dewasa) ON" : "Lampu 3 (dewasa) OFF");
}

BLYNK_WRITE(V11) {
  manual1 = manual2 = manual3 = false;
  Serial.println("Semua lampu kembali ke mode otomatis");
}
