/*
  TRI NETRA - ESP32 Smart Detection & Alert Car
  Features: Bluetooth motor control, MQ-2 gas, Hall sensor, metal sensor,
  DHT11 temperature, GPS location, SIM800L SMS alerts, ThingSpeak upload.

  IMPORTANT:
  1. Edit config.h with your own Wi-Fi, ThingSpeak Write API Key and phone number.
  2. Verify sensor output polarity and thresholds for your exact modules.
  3. F = forward, B = backward (standardized controls).
*/

#include <BluetoothSerial.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <DHT.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "config.h"

BluetoothSerial SerialBT;
TinyGPSPlus gps;

HardwareSerial SIM800L(1);
HardwareSerial GPSSerial(2);

#define IN1 14
#define IN2 27
#define IN3 26
#define IN4 25

#define MQ2_PIN   32
#define HALL_PIN  33
#define METAL_PIN 13

#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

#define SIM800L_RX 19
#define SIM800L_TX 18
#define GPS_RX 16
#define GPS_TX 17

const int MQ2_THRESHOLD = 2800;
const int HALL_THRESHOLD = 2000;
const float TEMP_THRESHOLD = 40.0;

const float DEFAULT_LAT = 18.5204;  // Pune fallback; replace if appropriate
const float DEFAULT_LNG = 73.8567;

const unsigned long SENSOR_INTERVAL_MS = 1000;
const unsigned long THINGSPEAK_INTERVAL_MS = 15000;

unsigned long lastSensorRead = 0;
unsigned long lastThingSpeak = 0;
bool alertSent = false;

void stopCar();
void forward();
void backward();
void left();
void right();
void sendSMS(const String &message);
void connectWiFi();
void readGPS();
void uploadThingSpeak(int mq2, int hall, int metal, float temperature,
                      float latitude, float longitude);

void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(METAL_PIN, INPUT);
  stopCar();

  analogReadResolution(12); // ESP32 ADC range is normally 0-4095

  SerialBT.begin("TRI_NETRA");
  Serial.println("Bluetooth device: TRI_NETRA");
  Serial.println("Commands: F=Forward, B=Backward, L=Left, R=Right, S=Stop");

  SIM800L.begin(9600, SERIAL_8N1, SIM800L_RX, SIM800L_TX);
  GPSSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  dht.begin();

  connectWiFi();

  // Basic SIM800L initialization
  SIM800L.println("AT");
  delay(500);
  SIM800L.println("AT+CMGF=1");
  delay(500);

  Serial.println("TRI NETRA system ready.");
}

void loop() {
  // Handle all available Bluetooth commands
  while (SerialBT.available()) {
    char cmd = SerialBT.read();
    switch (cmd) {
      case 'F': case 'f': forward();  break;
      case 'B': case 'b': backward(); break;
      case 'L': case 'l': left();     break;
      case 'R': case 'r': right();    break;
      case 'S': case 's': stopCar();  break;
      default: break;
    }
  }

  readGPS();

  const unsigned long now = millis();
  if (now - lastSensorRead < SENSOR_INTERVAL_MS) return;
  lastSensorRead = now;

  const int mq2Value = analogRead(MQ2_PIN);
  const int hallValue = analogRead(HALL_PIN);
  const int metalState = digitalRead(METAL_PIN);
  const float temperature = dht.readTemperature();

  // These polarities follow the final code supplied by the user.
  const bool gasDetected = mq2Value > MQ2_THRESHOLD;
  const bool magnetDetected = hallValue < HALL_THRESHOLD;
  const bool metalDetected = (metalState == HIGH);
  const bool tempHigh = (!isnan(temperature) && temperature > TEMP_THRESHOLD);

  const bool gpsValid = gps.location.isValid() && gps.location.age() < 10000;
  const float latitude = gpsValid ? gps.location.lat() : DEFAULT_LAT;
  const float longitude = gpsValid ? gps.location.lng() : DEFAULT_LNG;

  Serial.println("===== TRI NETRA SENSOR STATUS =====");
  Serial.printf("MQ-2: %d | Hall: %d | Metal: %d | Temperature: ", mq2Value, hallValue, metalState);
  if (isnan(temperature)) Serial.println("DHT read failed");
  else Serial.printf("%.1f C\n", temperature);
  Serial.printf("GPS: %.6f, %.6f%s\n", latitude, longitude,
                gpsValid ? " (live)" : " (fallback location)");

  // Upload at ThingSpeak's typical free-channel minimum interval.
  if (now - lastThingSpeak >= THINGSPEAK_INTERVAL_MS) {
    if (WiFi.status() != WL_CONNECTED) connectWiFi();
    if (WiFi.status() == WL_CONNECTED) {
      uploadThingSpeak(mq2Value, hallValue, metalState, temperature, latitude, longitude);
    }
    lastThingSpeak = now;
  }

  const bool anyAlert = gasDetected || magnetDetected || metalDetected || tempHigh;
  if (anyAlert && !alertSent) {
    stopCar();

    String message = "TRI NETRA ALERT\n";
    if (gasDetected) message += "Gas detected (MQ-2)!\n";
    if (magnetDetected) message += "Magnet detected!\n";
    if (metalDetected) message += "Metal detected!\n";
    if (tempHigh) message += "High temperature: " + String(temperature, 1) + " C\n";

    message += gpsValid ? "Live GPS location:\n" : "GPS unavailable; fallback location:\n";
    message += "https://maps.google.com/?q=";
    message += String(latitude, 6) + "," + String(longitude, 6);

    sendSMS(message);
    alertSent = true;
  } else if (!anyAlert) {
    alertSent = false;
  }
}

void readGPS() {
  while (GPSSerial.available()) {
    gps.encode(GPSSerial.read());
  }
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.printf("Connecting to Wi-Fi: %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  const unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi connection timed out. Will retry later.");
  }
}

void uploadThingSpeak(int mq2, int hall, int metal, float temperature,
                      float latitude, float longitude) {
  if (String(THINGSPEAK_WRITE_API_KEY).length() == 0 ||
      String(THINGSPEAK_WRITE_API_KEY) == "YOUR_THINGSPEAK_WRITE_API_KEY") {
    Serial.println("ThingSpeak key not configured; upload skipped.");
    return;
  }

  HTTPClient http;
  String url = "http://api.thingspeak.com/update?api_key=";
  url += THINGSPEAK_WRITE_API_KEY;
  url += "&field1=" + String(mq2);
  url += "&field2=" + String(hall);
  url += "&field3=" + String(metal);
  url += "&field4=" + (isnan(temperature) ? String("") : String(temperature, 1));
  url += "&field5=" + String(latitude, 6);
  url += "&field6=" + String(longitude, 6);

  http.begin(url);
  http.setTimeout(5000);
  int code = http.GET();
  Serial.printf("ThingSpeak HTTP response: %d\n", code);
  http.end();
}

void sendSMS(const String &message) {
  if (String(ALERT_PHONE_NUMBER).length() < 8 ||
      String(ALERT_PHONE_NUMBER) == "+COUNTRYCODEXXXXXXXXXX") {
    Serial.println("SMS phone number not configured; SMS skipped.");
    return;
  }

  Serial.println("Sending SMS...");
  SIM800L.println("AT+CMGF=1");
  delay(400);
  SIM800L.print("AT+CMGS=\"");
  SIM800L.print(ALERT_PHONE_NUMBER);
  SIM800L.println("\"");
  delay(700);
  SIM800L.print(message);
  delay(200);
  SIM800L.write(26); // Ctrl+Z sends the SMS
  delay(5000);
  Serial.println("SMS command completed. Check SIM800L/network for delivery status.");
}

void forward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}
void backward() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}
void right() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}
void left() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}
void stopCar() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}
