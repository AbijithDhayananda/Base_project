#define BLYNK_TEMPLATE_ID "TMPL3aEMIRRYm"
#define BLYNK_TEMPLATE_NAME "ESP32"
#define BLYNK_AUTH_TOKEN "5hV1_M1lxy97jTqfipDbF_Tb8CuhfD_X"

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <ESP32Servo.h>

// -------- WiFi Credentials --------
char ssid[] = "KK";
char pass[] = "123456789";

// -------- Pin Config --------
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ✅ Moved to a more stable ADC pin
#define SOIL_PIN 32   // Soil moisture (analog input, more stable than 34)
#define LDR_PIN 35    // LDR (analog input)
#define RELAY_PIN 5   // Pump relay control (active LOW)
#define SERVO_PIN 18  // Servo control pin

Servo shadeServo;
BlynkTimer timer;

// -------- Variables --------
bool autoMode = true;
int soilThreshold = 55;     // Ideal ~55%
int lightThreshold = 650;   // Lux threshold
static int lastLux = 0;

// -------- Helper Functions --------

// ✅ Smoothed analog reading for noise reduction
int readAnalogAverage(int pin, int samples = 10) {
  long sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogRead(pin);
    delay(5);
  }
  return sum / samples;
}

void pumpControl(bool state) {
  digitalWrite(RELAY_PIN, state ? LOW : HIGH); // Active LOW
  Serial.printf("Pump %s\n", state ? "ON" : "OFF");
}

void shadeControl(bool closed) {
  shadeServo.write(closed ? 180 : 0);
  Serial.printf("Shade %s\n", closed ? "Closed" : "Open");
}

// -------- Blynk Handlers --------
BLYNK_WRITE(V4) { if (!autoMode) pumpControl(param.asInt()); }
BLYNK_WRITE(V5) { if (!autoMode) shadeControl(param.asInt()); }
BLYNK_WRITE(V6) { autoMode = param.asInt(); }
BLYNK_WRITE(V7) { soilThreshold = param.asInt(); }
BLYNK_WRITE(V8) { lightThreshold = param.asInt(); }

// -------- Sensor Reading --------
void readSensors() {
  // --- DHT11 ---
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    Blynk.virtualWrite(V0, t);
    Blynk.virtualWrite(V1, h);
  }

  // --- Soil Moisture ---
  int soilVal = readAnalogAverage(SOIL_PIN);

  // ⚙️ Calibrate these after testing your sensor
  const int SOIL_DRY = 800;   // Raw value when DRY
  const int SOIL_WET = 2800;  // Raw value when WET

  // Make sure values stay in range
  soilVal = constrain(soilVal, SOIL_DRY, SOIL_WET);

  // ✅ Most capacitive sensors give higher voltage when WET → map accordingly
  int soilPercent = map(soilVal, SOIL_DRY, SOIL_WET, 0, 100);
  soilPercent = constrain(soilPercent, 0, 100);

  Blynk.virtualWrite(V2, soilPercent);
  Serial.printf("Soil Moisture: %d%% (Raw: %d | Dry=%d | Wet=%d)\n",
                soilPercent, soilVal, SOIL_DRY, SOIL_WET);

  // --- LDR ---
  int ldrVal = readAnalogAverage(LDR_PIN);
  int lux = map(ldrVal, 0, 4095, 1000, 0);
  Blynk.virtualWrite(V3, lux);

  // --- Automation ---
  if (autoMode) {
    bool pumpState = (soilPercent < soilThreshold);
    pumpControl(pumpState);

    bool shadeState = (lux > lightThreshold);
    shadeControl(shadeState);
  }
}

// -------- Setup --------
void setup() {
  Serial.begin(115200);
  dht.begin();

  // ✅ Set ADC attenuation for full 0–3.3V range
  analogSetPinAttenuation(SOIL_PIN, ADC_11db);
  analogSetPinAttenuation(LDR_PIN, ADC_11db);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);  // Default OFF (active LOW)

  shadeServo.attach(SERVO_PIN);
  shadeServo.write(0);  // Start open

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
  timer.setInterval(5000L, readSensors);

  Serial.println("System Ready...");
  Serial.println("Tip: Add 0.1µF cap + 10kΩ resistor from AO→GND if readings fluctuate.");
}

// -------- Loop --------
void loop() {
  Blynk.run();
  timer.run();
}
