#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <BH1750.h>
#include <DHT.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <Wire.h>

// =====================================================
//                    WIFI DETAILS
// =====================================================
// Create firmware/esp32/arduino_secrets.h (gitignored) from
// arduino_secrets.h.example, or replace the fallback values below.

#if __has_include("arduino_secrets.h")
#include "arduino_secrets.h"
#endif

#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID "YOUR_WIFI_SSID"
#endif

#ifndef SECRET_WIFI_PASSWORD
#define SECRET_WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif

const char *ssid = SECRET_WIFI_SSID;
const char *password = SECRET_WIFI_PASSWORD;

// =====================================================
//                  BACKEND DETAILS
// =====================================================

const char *SERVER_URL =
    "https://smartagri-o2gw.onrender.com/api/ingest/sensor";

const char *DEVICE_ID = "ESP32-001";

const char *DEVICE_SECRET = "";

// =====================================================
//                    PIN DEFINITIONS
// =====================================================

#define DHT_PIN 4
#define DHT_TYPE DHT22

#define SOIL_MOISTURE_PIN 34
#define RAIN_PIN 35

#define SOIL_TEMP_PIN 15

#define I2C_SDA 21
#define I2C_SCL 22

// =====================================================
//                    SENSOR OBJECTS
// =====================================================

DHT dht(DHT_PIN, DHT_TYPE);

BH1750 lightMeter;

OneWire oneWire(SOIL_TEMP_PIN);

DallasTemperature soilTempSensor(&oneWire);

// =====================================================
//              SOIL MOISTURE CALIBRATION
// =====================================================

const int SOIL_DRY_VALUE = 3200;
const int SOIL_WET_VALUE = 1200;

const int SOIL_SAMPLES = 10;

// =====================================================
//                    RAIN CALIBRATION
// =====================================================

// Higher raw value = Dry
// Lower raw value = More Rain

const int RAIN_THRESHOLD = 2000;

const int RAIN_DRY_VALUE = 4095;
const int RAIN_WET_VALUE = 1000;

// =====================================================
//                       TIMING
// =====================================================

unsigned long lastSendTime = 0;

const unsigned long SEND_INTERVAL = 5000;

// =====================================================
//                  BH1750 STATUS
// =====================================================

bool bh1750Available = false;

byte bh1750Address = 0;

// =====================================================
//                    I2C SCANNER
// =====================================================

void scanI2C() {

  Serial.println();
  Serial.println("========================================");
  Serial.println("              I2C SCANNER");
  Serial.println("========================================");

  int devicesFound = 0;

  for (int address = 1; address < 127; address++) {

    Wire.beginTransmission(address);

    byte error = Wire.endTransmission();

    if (error == 0) {

      Serial.print("I2C device found at 0x");

      if (address < 16)
        Serial.print("0");

      Serial.println(address, HEX);

      devicesFound++;
    }
  }

  if (devicesFound == 0) {

    Serial.println("No I2C device found!");

  } else {

    Serial.print("Total I2C devices: ");

    Serial.println(devicesFound);
  }

  Serial.println("========================================");
}

// =====================================================
//                  INITIALIZE BH1750
// =====================================================

bool initBH1750() {

  Serial.println();
  Serial.println("Initializing BH1750...");

  if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE, 0x23, &Wire)) {

    bh1750Address = 0x23;

    bh1750Available = true;

    Serial.println("BH1750: OK at 0x23");

    return true;
  }

  if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE, 0x5C, &Wire)) {

    bh1750Address = 0x5C;

    bh1750Available = true;

    Serial.println("BH1750: OK at 0x5C");

    return true;
  }

  bh1750Address = 0;

  bh1750Available = false;

  Serial.println("BH1750: NOT FOUND");

  return false;
}

// =====================================================
//                  CONNECT WIFI
// =====================================================

void connectWiFi() {

  Serial.println();
  Serial.println("========================================");
  Serial.println("       CONNECTING TO WIFI");
  Serial.println("========================================");

  WiFi.mode(WIFI_STA);

  WiFi.setSleep(false);

  WiFi.disconnect(true);

  delay(500);

  WiFi.begin(ssid, password);

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED && attempts < 30) {

    delay(500);

    Serial.print(".");

    attempts++;
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WIFI CONNECTED");

    Serial.print("SSID       : ");
    Serial.println(WiFi.SSID());

    Serial.print("IP Address : ");
    Serial.println(WiFi.localIP());

    Serial.print("RSSI       : ");
    Serial.print(WiFi.RSSI());

    Serial.println(" dBm");

  } else {

    Serial.println("WiFi connection failed!");
  }

  Serial.println("========================================");
}

// =====================================================
//                 WIFI RECONNECT
// =====================================================

void checkWiFi() {

  if (WiFi.status() == WL_CONNECTED)
    return;

  Serial.println();

  Serial.println("WiFi disconnected. Reconnecting...");

  WiFi.disconnect();

  WiFi.begin(ssid, password);

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED && attempts < 20) {

    delay(500);

    Serial.print(".");

    attempts++;
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi reconnected!");

    Serial.print("IP Address: ");

    Serial.println(WiFi.localIP());

  } else {

    Serial.println("WiFi reconnect failed.");
  }
}

// =====================================================
//             READ SOIL RAW (AVERAGED)
// =====================================================

int readSoilRaw() {

  long total = 0;

  for (int i = 0; i < SOIL_SAMPLES; i++) {

    total += analogRead(SOIL_MOISTURE_PIN);

    delay(5);
  }

  return (int)(total / SOIL_SAMPLES);
}

// =====================================================
//             SOIL MOISTURE PERCENT
// =====================================================

int rawToSoilMoisture(int rawValue) {

  if (SOIL_DRY_VALUE == SOIL_WET_VALUE) {

    return 0;
  }

  long moisture = map(rawValue, SOIL_DRY_VALUE, SOIL_WET_VALUE, 0, 100);

  return constrain((int)moisture, 0, 100);
}

// =====================================================
//                  RAIN SENSOR
// =====================================================

bool isRaining(int rawValue) { return rawValue < RAIN_THRESHOLD; }

// =====================================================
//                  RAIN INTENSITY
// =====================================================

int calculateRainIntensity(int rawValue) {

  long intensity = map(rawValue, RAIN_DRY_VALUE, RAIN_WET_VALUE, 0, 100);

  return constrain((int)intensity, 0, 100);
}

// =====================================================
//                  BH1750 READING
// =====================================================

float readLightIntensity() {

  if (!bh1750Available) {

    return 0.0f;
  }

  float lux = lightMeter.readLightLevel();

  if (lux < 0.0f || isnan(lux)) {

    Serial.println("BH1750 invalid reading.");

    return 0.0f;
  }

  return lux;
}

// =====================================================
//              SEND DATA TO BACKEND
// =====================================================

void sendDataToBackend(

    float airTemperature, float humidity,

    int soilMoisture, int soilRaw,

    float soilTemperature,

    float lightIntensity,

    bool rainDetected, int rainRaw, int rainIntensity

) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("Cannot send data - WiFi disconnected.");

    return;
  }

  if (isnan(airTemperature) || isnan(humidity)) {

    Serial.println("DHT22 invalid. Data not uploaded.");

    return;
  }

  if (soilTemperature == DEVICE_DISCONNECTED_C || isnan(soilTemperature)) {

    Serial.println("DS18B20 invalid. Data not uploaded.");

    return;
  }

  soilMoisture = constrain(soilMoisture, 0, 100);

  rainIntensity = constrain(rainIntensity, 0, 100);

  WiFiClientSecure client;

  client.setInsecure();

  HTTPClient http;

  Serial.println();
  Serial.println("========================================");
  Serial.println("       SENDING DATA TO BACKEND");
  Serial.println("========================================");

  if (!http.begin(client, SERVER_URL)) {

    Serial.println("HTTP begin failed!");

    return;
  }

  http.setTimeout(15000);

  http.addHeader("Content-Type", "application/json");

  if (strlen(DEVICE_SECRET) > 0) {

    http.addHeader("X-Device-Key", DEVICE_SECRET);
  }

  // ---------------- JSON DATA ----------------

  String jsonData = "{";

  jsonData += "\"deviceId\":\"";
  jsonData += DEVICE_ID;
  jsonData += "\",";

  jsonData += "\"soilMoisture\":";
  jsonData += String(soilMoisture);
  jsonData += ",";

  jsonData += "\"soilMoistureRaw\":";
  jsonData += String(soilRaw);
  jsonData += ",";

  jsonData += "\"soilTemperature\":";
  jsonData += String(soilTemperature, 2);
  jsonData += ",";

  jsonData += "\"airTemperature\":";
  jsonData += String(airTemperature, 2);
  jsonData += ",";

  jsonData += "\"humidity\":";
  jsonData += String(humidity, 2);
  jsonData += ",";

  jsonData += "\"lightIntensity\":";
  jsonData += String(lightIntensity, 2);
  jsonData += ",";

  jsonData += "\"rainDetected\":";
  jsonData += rainDetected ? "true" : "false";
  jsonData += ",";

  jsonData += "\"rainRaw\":";
  jsonData += String(rainRaw);
  jsonData += ",";

  jsonData += "\"rainIntensity\":";
  jsonData += String(rainIntensity);

  jsonData += "}";

  // ---------------- PRINT JSON ----------------

  Serial.println("JSON DATA:");

  Serial.println(jsonData);

  // ---------------- HTTP POST ----------------

  int responseCode = http.POST(jsonData);

  Serial.print("HTTP Response Code: ");

  Serial.println(responseCode);

  if (responseCode > 0) {

    String response = http.getString();

    Serial.println("Backend Response:");

    Serial.println(response);

    if (responseCode >= 200 && responseCode < 300) {

      Serial.println("DATA SENT SUCCESSFULLY");

    } else {

      Serial.println("BACKEND ERROR");
    }

  } else {

    Serial.print("HTTP POST FAILED: ");

    Serial.println(http.errorToString(responseCode));
  }

  http.end();

  Serial.println("========================================");
}

// =====================================================
//                       SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(1500);

  Serial.println();

  Serial.println("========================================");

  Serial.println("          SMART AGRI ESP32");

  Serial.println("========================================");

  // ---------------- I2C ----------------

  Serial.println("Initializing I2C...");

  Wire.begin(I2C_SDA, I2C_SCL);

  delay(300);

  scanI2C();

  initBH1750();

  // ---------------- DHT22 ----------------

  Serial.println();

  Serial.println("Initializing DHT22...");

  dht.begin();

  delay(2000);

  float testHumidity = dht.readHumidity();

  float testTemperature = dht.readTemperature();

  if (!isnan(testHumidity) && !isnan(testTemperature)) {

    Serial.println("DHT22: OK");

  } else {

    Serial.println("DHT22: ERROR");
  }

  // ---------------- SOIL ----------------

  Serial.println();

  Serial.println("Initializing Soil Moisture...");

  pinMode(SOIL_MOISTURE_PIN, INPUT);

  analogReadResolution(12);

  Serial.print("GPIO: ");

  Serial.println(SOIL_MOISTURE_PIN);

  Serial.print("Initial Raw: ");

  Serial.println(readSoilRaw());

  Serial.print("Calibration DRY: ");

  Serial.println(SOIL_DRY_VALUE);

  Serial.print("Calibration WET: ");

  Serial.println(SOIL_WET_VALUE);

  // ---------------- RAIN ----------------

  Serial.println();

  Serial.println("Initializing Rain Sensor...");

  pinMode(RAIN_PIN, INPUT);

  Serial.print("GPIO: ");

  Serial.println(RAIN_PIN);

  Serial.print("Initial Raw: ");

  Serial.println(analogRead(RAIN_PIN));

  Serial.print("Rain Dry Calibration: ");

  Serial.println(RAIN_DRY_VALUE);

  Serial.print("Rain Wet Calibration: ");

  Serial.println(RAIN_WET_VALUE);

  // ---------------- DS18B20 ----------------

  Serial.println();

  Serial.println("Initializing DS18B20...");

  soilTempSensor.begin();

  int deviceCount = soilTempSensor.getDeviceCount();

  Serial.print("DS18B20 sensors found: ");

  Serial.println(deviceCount);

  if (deviceCount > 0) {

    Serial.println("DS18B20: OK");

  } else {

    Serial.println("DS18B20: NOT FOUND");

    Serial.println("Check DATA + 4.7K resistor.");
  }

  // ---------------- WIFI ----------------

  connectWiFi();

  // ---------------- READY ----------------

  Serial.println();

  Serial.println("========================================");

  Serial.println("         SMART AGRI SYSTEM READY");

  Serial.println("========================================");

  Serial.print("Device ID: ");

  Serial.println(DEVICE_ID);

  Serial.println("Backend upload interval: 5 seconds");

  Serial.println("Rain Intensity Monitoring: ENABLED");

  Serial.println("========================================");
}

// =====================================================
//                        LOOP
// =====================================================

void loop() {

  checkWiFi();

  // ---------------- DHT22 ----------------

  float airHumidity = dht.readHumidity();

  float airTemperature = dht.readTemperature();

  // ---------------- SOIL ----------------

  int soilRaw = readSoilRaw();

  int soilMoisture = rawToSoilMoisture(soilRaw);

  // ---------------- RAIN ----------------

  int rainRaw = analogRead(RAIN_PIN);

  bool rainDetected = isRaining(rainRaw);

  int rainIntensity = calculateRainIntensity(rainRaw);

  // ---------------- BH1750 ----------------

  float lightIntensity = readLightIntensity();

  // ---------------- DS18B20 ----------------

  soilTempSensor.requestTemperatures();

  float soilTemperature = soilTempSensor.getTempCByIndex(0);

  // ---------------- SERIAL MONITOR ----------------

  Serial.println();

  Serial.println("========================================");

  Serial.println("             SENSOR DATA");

  Serial.println("========================================");

  Serial.print("Air Temperature : ");

  if (isnan(airTemperature)) {

    Serial.println("ERROR");

  } else {

    Serial.print(airTemperature, 2);

    Serial.println(" °C");
  }

  Serial.print("Humidity        : ");

  if (isnan(airHumidity)) {

    Serial.println("ERROR");

  } else {

    Serial.print(airHumidity, 2);

    Serial.println(" %");
  }

  Serial.print("Soil Raw Value  : ");

  Serial.println(soilRaw);

  Serial.print("Soil Moisture   : ");

  Serial.print(soilMoisture);

  Serial.println(" %");

  Serial.print("Soil Temperature: ");

  if (soilTemperature == DEVICE_DISCONNECTED_C || isnan(soilTemperature)) {

    Serial.println("DS18B20 NOT FOUND");

  } else {

    Serial.print(soilTemperature, 2);

    Serial.println(" °C");
  }

  Serial.print("Light Intensity : ");

  Serial.print(lightIntensity, 2);

  Serial.println(" lux");

  Serial.print("Rain Raw Value  : ");

  Serial.println(rainRaw);

  Serial.print("Rain Detected   : ");

  Serial.println(rainDetected ? "YES" : "NO");

  Serial.print("Rain Intensity  : ");

  Serial.print(rainIntensity);

  Serial.println(" %");

  Serial.print("WiFi Status     : ");

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("CONNECTED");

    Serial.print("IP Address      : ");

    Serial.println(WiFi.localIP());

  } else {

    Serial.println("DISCONNECTED");
  }

  Serial.println("========================================");

  // ---------------- BACKEND ----------------

  if (millis() - lastSendTime >= SEND_INTERVAL) {

    lastSendTime = millis();

    if (isnan(airTemperature) || isnan(airHumidity)) {

      Serial.println("DHT22 invalid. Data not uploaded.");

    } else if (soilTemperature == DEVICE_DISCONNECTED_C ||
               isnan(soilTemperature)) {

      Serial.println("DS18B20 invalid. Data not uploaded.");

    } else {

      sendDataToBackend(

          airTemperature, airHumidity,

          soilMoisture, soilRaw,

          soilTemperature,

          lightIntensity,

          rainDetected, rainRaw, rainIntensity

      );
    }
  }

  delay(1000);
}