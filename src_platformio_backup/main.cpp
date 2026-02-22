#include <DallasTemperature.h>
#include <LittleFS.h>
#include <OneWire.h>
#include <WebServer.h>
#include <WiFi.h>

// ═══════════════════════════════════════════════
//  Wi-Fi Credentials — UPDATE THESE
// ═══════════════════════════════════════════════
const char *ssid = "T5-015";
const char *password = "t5015@123";

WebServer server(80);

// ═══════════════════════════════════════════════
//  CD4051 Multiplexer Pins
// ═══════════════════════════════════════════════
#define MUX_S0 16
#define MUX_S1 17
#define MUX_S2 18
#define MUX_COM 36 // Single analog pin reading all 7 sensors

// ═══════════════════════════════════════════════
//  DS18B20 Temperature Sensor
// ═══════════════════════════════════════════════
#define ONE_WIRE_BUS 4
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature tempSensor(&oneWire);

// Variables for timing the Serial Monitor output
unsigned long previousMillis = 0;
const long interval = 2000; // Print to Serial every 2 seconds

// ═══════════════════════════════════════════════
//  Helper: serve a file from LittleFS with MIME type
// ═══════════════════════════════════════════════
void serveFile(const char *path, const char *mimeType) {
  File file = LittleFS.open(path, "r");
  if (file) {
    server.streamFile(file, mimeType);
    file.close();
  } else {
    server.send(404, "text/plain", String("File not found: ") + path);
  }
}

// ═══════════════════════════════════════════════
//  Read a specific channel (0-7) on the CD4051
// ═══════════════════════════════════════════════
int readMux(int channel) {
  digitalWrite(MUX_S0, bitRead(channel, 0));
  digitalWrite(MUX_S1, bitRead(channel, 1));
  digitalWrite(MUX_S2, bitRead(channel, 2));

  delayMicroseconds(10); // Let the multiplexer settle

  return analogRead(MUX_COM);
}

// ═══════════════════════════════════════════════
//  Sensor Calibration Functions
//  Convert raw 12-bit ADC values (0–4095) to
//  real-world units using datasheet formulas.
//  Fine-tune offsets/Ro after testing with known
//  reference solutions for best accuracy.
// ═══════════════════════════════════════════════

// ── pH Sensor (linear voltage-to-pH) ──
float calibratePH(int raw) {
  float voltage = raw * (3.3 / 4095.0);
  // Generic slope/offset: pH 7.0 ≈ 2.0V, slope ≈ 3.5 pH/V
  float ph = 7.0 + (2.0 - voltage) * 3.5;
  return constrain(ph, 0.0, 14.0);
}

// ── TDS Sensor (temperature-compensated) ──
float calibrateTDS(int raw, float tempC) {
  float voltage = raw * (3.3 / 4095.0);
  float compensationCoeff = 1.0 + 0.02 * (tempC - 25.0);
  float compVoltage = voltage / compensationCoeff;
  float tds = (133.42 * compVoltage * compVoltage * compVoltage -
               255.86 * compVoltage * compVoltage + 857.39 * compVoltage) *
              0.5;
  return max(tds, 0.0f);
}

// ── Turbidity Sensor (voltage-to-NTU curve) ──
float calibrateTurbidity(int raw) {
  float voltage = raw * (3.3 / 4095.0);
  float ntu;
  if (voltage < 2.5) {
    ntu = 3000.0; // Very turbid / sensor saturated
  } else {
    ntu = -1120.4 * voltage * voltage + 5742.3 * voltage - 4352.9;
  }
  return constrain(ntu, 0.0, 3000.0);
}

// ── MQ-135 (Air Quality — CO₂ / NH₃) ──
float calibrateMQ135(int raw) {
  if (raw == 0)
    return 0.0;
  float voltage = raw * (3.3 / 4095.0);
  float rs = ((3.3 * 10.0) / voltage) - 10.0; // 10kΩ load resistor
  if (rs <= 0)
    return 5000.0;  // Sensor saturated
  float ro = 76.63; // Clean-air baseline (calibrate yours!)
  float ratio = rs / ro;
  if (ratio < 0.01)
    return 5000.0; // Guard against overflow
  float ppm = 116.602 * pow(ratio, -2.769);
  return constrain(ppm, 0.0, 5000.0);
}

// ── MQ-7 (Carbon Monoxide) ──
float calibrateMQ7(int raw) {
  if (raw == 0)
    return 0.0;
  float voltage = raw * (3.3 / 4095.0);
  float rs = ((3.3 * 10.0) / voltage) - 10.0;
  if (rs <= 0)
    return 2000.0; // Sensor saturated
  float ro = 27.0; // Clean-air baseline (calibrate yours!)
  float ratio = rs / ro;
  if (ratio < 0.01)
    return 2000.0; // Guard against overflow
  float ppm = 99.042 * pow(ratio, -1.518);
  return constrain(ppm, 0.0, 2000.0);
}

// ── Soil Moisture (inverted linear → percentage) ──
float soilToPercent(int raw) {
  float clamped = constrain(raw, 0, 4095);
  return ((4095.0 - clamped) / 4095.0) * 100.0;
}

// ═══════════════════════════════════════════════
//  Handle /data request — returns calibrated JSON
// ═══════════════════════════════════════════════
void handleDataRequest() {
  tempSensor.requestTemperatures();
  float tempC = tempSensor.getTempCByIndex(0);

  // Read raw values
  int rawPH = readMux(0);
  int rawTDS = readMux(1);
  int rawTurb = readMux(2);
  int rawMQ135 = readMux(3);
  int rawMQ7 = readMux(4);
  int rawSoil1 = readMux(5);
  int rawSoil2 = readMux(6);

  // Calibrate
  float ph = calibratePH(rawPH);
  float tds = calibrateTDS(rawTDS, tempC);
  float turb = calibrateTurbidity(rawTurb);
  float mq135 = calibrateMQ135(rawMQ135);
  float mq7 = calibrateMQ7(rawMQ7);
  float soil1 = soilToPercent(rawSoil1);
  float soil2 = soilToPercent(rawSoil2);

  // Build JSON with calibrated values
  String json = "{";
  json += "\"temp\":" + String(tempC, 1) + ",";
  json += "\"ph\":" + String(ph, 2) + ",";
  json += "\"tds\":" + String(tds, 1) + ",";
  json += "\"turbidity\":" + String(turb, 1) + ",";
  json += "\"mq135\":" + String(mq135, 1) + ",";
  json += "\"mq7\":" + String(mq7, 1) + ",";
  json += "\"soil1\":" + String(soil1, 1) + ",";
  json += "\"soil2\":" + String(soil2, 1);
  json += "}";

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

// ═══════════════════════════════════════════════
//  Print calibrated sensor data to Serial Monitor
// ═══════════════════════════════════════════════
void printToSerialMonitor() {
  tempSensor.requestTemperatures();
  float tempC = tempSensor.getTempCByIndex(0);

  int rawPH = readMux(0);
  int rawTDS = readMux(1);
  int rawTurb = readMux(2);
  int rawMQ135 = readMux(3);
  int rawMQ7 = readMux(4);
  int rawSoil1 = readMux(5);
  int rawSoil2 = readMux(6);

  Serial.println("═══ TerraLab — Live Readings ═══");
  Serial.printf("Temperature:  %.1f °C\n", tempC);
  Serial.printf("pH:           %.2f\n", calibratePH(rawPH));
  Serial.printf("TDS:          %.1f ppm\n", calibrateTDS(rawTDS, tempC));
  Serial.printf("Turbidity:    %.1f NTU\n", calibrateTurbidity(rawTurb));
  Serial.printf("MQ-135 (Air): %.1f ppm\n", calibrateMQ135(rawMQ135));
  Serial.printf("MQ-7 (CO):    %.1f ppm\n", calibrateMQ7(rawMQ7));
  Serial.printf("Soil 1:       %.1f %%\n", soilToPercent(rawSoil1));
  Serial.printf("Soil 2:       %.1f %%\n", soilToPercent(rawSoil2));
  Serial.println("════════════════════════════════\n");
}

// ═══════════════════════════════════════════════
//  SETUP
// ═══════════════════════════════════════════════
void setup() {
  Serial.begin(115200);

  // Initialize Multiplexer control pins
  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);

  // Start the temperature sensor
  tempSensor.begin();

  // ── Mount LittleFS (holds dashboard files) ──
  if (!LittleFS.begin(true)) { // true = format on first use
    Serial.println("ERROR: LittleFS mount failed!");
    return;
  }
  Serial.println("LittleFS mounted successfully.");

  // ── List files on LittleFS (debug) ──
  Serial.println("Files on LittleFS:");
  File root = LittleFS.open("/");
  File f = root.openNextFile();
  while (f) {
    Serial.printf("  %s  (%d bytes)\n", f.name(), f.size());
    f = root.openNextFile();
  }

  // ── Connect to Wi-Fi ──
  Serial.println("\n--- TerraLab Prototype Booting ---");
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected successfully!");
    Serial.print("Dashboard URL:      http://");
    Serial.println(WiFi.localIP());
    Serial.print("Webpage API Address: http://");
    Serial.print(WiFi.localIP());
    Serial.println("/data");
  } else {
    // Fallback: start as Access Point so the dashboard still works
    Serial.println("\nWiFi failed! Starting Access Point...");
    WiFi.softAP("TerraLab", "science123");
    Serial.print("AP Dashboard URL: http://");
    Serial.println(WiFi.softAPIP());
  }
  Serial.println("----------------------------------");

  // ── Serve dashboard static files from LittleFS ──
  server.on("/", HTTP_GET, []() { serveFile("/index.html", "text/html"); });
  server.on("/index.html", HTTP_GET,
            []() { serveFile("/index.html", "text/html"); });
  server.on("/style.css", HTTP_GET,
            []() { serveFile("/style.css", "text/css"); });
  server.on("/app.js", HTTP_GET,
            []() { serveFile("/app.js", "application/javascript"); });
  server.on("/chart.min.js", HTTP_GET,
            []() { serveFile("/chart.min.js", "application/javascript"); });

  // ── API endpoint: sensor data as JSON ──
  server.on("/data", HTTP_GET, handleDataRequest);

  // Start server
  server.begin();
  Serial.println("Web server started!");
}

// ═══════════════════════════════════════════════
//  LOOP
// ═══════════════════════════════════════════════
void loop() {
  // 1. Keep the web server listening for dashboard requests
  server.handleClient();

  // 2. Print to Serial Monitor every 2 seconds for hardware testing
  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    printToSerialMonitor();
  }
}
