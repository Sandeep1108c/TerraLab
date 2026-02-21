#include <DallasTemperature.h>
#include <LittleFS.h>
#include <OneWire.h>
#include <WebServer.h>
#include <WiFi.h>

// ═══════════════════════════════════════════════
//  Wi-Fi Credentials — UPDATE THESE
// ═══════════════════════════════════════════════
const char *ssid = "YOUR_WIFI_SSID";
const char *password = "YOUR_WIFI_PASSWORD";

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
//  Handle /data request — returns sensor JSON
// ═══════════════════════════════════════════════
void handleDataRequest() {
  tempSensor.requestTemperatures();
  float tempC = tempSensor.getTempCByIndex(0);

  String json = "{";
  json += "\"temp\":" + String(tempC) + ",";
  json += "\"ph\":" + String(readMux(0)) + ",";        // Channel 0
  json += "\"tds\":" + String(readMux(1)) + ",";       // Channel 1
  json += "\"turbidity\":" + String(readMux(2)) + ","; // Channel 2
  json += "\"mq135\":" + String(readMux(3)) + ",";     // Channel 3
  json += "\"mq7\":" + String(readMux(4)) + ",";       // Channel 4
  json += "\"soil1\":" + String(readMux(5)) + ",";     // Channel 5
  json += "\"soil2\":" + String(readMux(6));           // Channel 6
  json += "}";

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

// ═══════════════════════════════════════════════
//  Print sensor data to Serial Monitor for testing
// ═══════════════════════════════════════════════
void printToSerialMonitor() {
  tempSensor.requestTemperatures();
  float tempC = tempSensor.getTempCByIndex(0);

  Serial.println("--- Live Sensor Data ---");
  Serial.print("Temperature: ");
  Serial.print(tempC);
  Serial.println(" C");
  Serial.print("pH Raw:      ");
  Serial.println(readMux(0));
  Serial.print("TDS Raw:     ");
  Serial.println(readMux(1));
  Serial.print("Turbidity:   ");
  Serial.println(readMux(2));
  Serial.print("MQ-135 Raw:  ");
  Serial.println(readMux(3));
  Serial.print("MQ-7 Raw:    ");
  Serial.println(readMux(4));
  Serial.print("Soil 1 Raw:  ");
  Serial.println(readMux(5));
  Serial.print("Soil 2 Raw:  ");
  Serial.println(readMux(6));
  Serial.println("------------------------\n");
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
