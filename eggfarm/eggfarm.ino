#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "DHT.h"
#include "HX711.h"
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <time.h>

// ------------------ USER CONFIG ------------------
const char* WIFI_SSID = "Dialog 4G 803";
const char* WIFI_PASS = "9DAe1RrE";

const char* FIREBASE_DB_URL  = "https://smart-egg-farm-system-default-rtdb.asia-southeast1.firebasedatabase.app";
const char* FIREBASE_DB_AUTH = "4i67jbcpVnb7QJYaaPXHGQUvZiI0wNRPrZsjtEgU";

// ------------------ THRESHOLDS ------------------
const float TEMP_ON_C   = 28.0;
const float TEMP_OFF_C  = 27.0;
const float HUM_ON_PCT  = 70.0;
const float HUM_OFF_PCT = 67.0;

const float NH3_ON_PPM  = 25.0;
const float NH3_OFF_PPM = 20.0;

const int FEED_EMPTY_THRESH_G = 200;
const int WATER_PRESENT_LEVEL = HIGH;

const unsigned long SENSOR_PUSH_MS    = 5000;
const unsigned long CONTROLS_POLL_MS = 3000; // Faster polling for better response

// ------------------ PINS ------------------
#define DHT_PIN     4
#define DHT_TYPE    DHT11
#define MQ135_PIN   34
#define LDR_PIN     35
#define WATER_PIN   27

#define RELAY1_PIN  16   // Temp/Humidity Fans (IN1)
#define RELAY2_PIN  17   // Same Fans as IN1 (IN2) 
#define RELAY3_PIN  5    // Water Pump (IN3)
#define RELAY4_PIN  18   // Light

#define HX711_DOUT  21
#define HX711_SCK   22

// ------------------ OBJECTS ------------------
DHT dht(DHT_PIN, DHT_TYPE);
HX711 scale;

// ------------------ STATE ------------------
unsigned long lastSensorMillis = 0;
unsigned long lastControlsPoll = 0;

bool fanTHState   = false;
bool fanNH3State  = false;
bool pumpState    = false;
bool lightState   = false;

bool alertNoWaterSent = false;
bool alertNoFeedSent  = false;

float calibration_factor = 2280.0f;
long zero_offset = 0;

// ------------------ NTP ------------------
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 19800, 60000); // IST +5:30

// ------------------ CONTROL STRUCT ------------------
struct Ctrl {
  String mode;
  bool state;
};
Ctrl ctrlExhaust = {"auto", false};
Ctrl ctrlFanNH3  = {"auto", false};
Ctrl ctrlPump    = {"auto", false};
Ctrl ctrlLight   = {"auto", false};

// ------------------ FIREBASE HELPERS ------------------
String firebasePath(const String &path) {
  String url = String(FIREBASE_DB_URL) + path + ".json";
  if (strlen(FIREBASE_DB_AUTH) > 0) url += "?auth=" + String(FIREBASE_DB_AUTH);
  return url;
}

bool firebasePut(const String &path, const String &jsonPayload) {
  HTTPClient http;
  http.begin(firebasePath(path));
  http.addHeader("Content-Type", "application/json");
  int code = http.PUT(jsonPayload);
  http.end();
  return (code >= 200 && code < 300);
}

bool firebasePost(const String &path, const String &jsonPayload) {
  HTTPClient http;
  http.begin(firebasePath(path));
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(jsonPayload);
  http.end();
  return (code >= 200 && code < 300);
}

void sendAlert(const String &msg, const String &level = "warning") {
  StaticJsonDocument<256> doc;
  doc["message"] = msg;
  doc["level"] = level;
  doc["timestamp"] = timeClient.getEpochTime();
  String out;
  serializeJson(doc, out);
  firebasePost("/alerts", out);
}

// ------------------ RELAY HELPERS ------------------
inline void setRelay(int pin, bool on) { 
  digitalWrite(pin, on ? LOW : HIGH); 
  Serial.printf("Relay %d: %s\n", pin, on ? "ON" : "OFF");
}
void setFanTH(bool on)   { 
  setRelay(RELAY1_PIN, on);  // IN1 controls temp/humidity fans
  setRelay(RELAY2_PIN, on);  // IN2 controls same fans
  fanTHState = on; 
  Serial.printf("FanTH set to: %s\n", on ? "ON" : "OFF");
}
void setFanNH3(bool on)  { 
  // Note: Both fans work together, so this just updates the state
  fanNH3State = on; 
  Serial.printf("FanNH3 state set to: %s\n", on ? "ON" : "OFF");
}
void setPump(bool on)    { 
  setRelay(RELAY3_PIN, on); 
  pumpState = on; 
  Serial.printf("Pump set to: %s\n", on ? "ON" : "OFF");
}
void setLight(bool on)   { 
  setRelay(RELAY4_PIN, on); 
  lightState = on; 
  Serial.printf("Light set to: %s\n", on ? "ON" : "OFF");
}

// ------------------ SENSORS ------------------
float readMQ135NH3ppm() {
  int adc = analogRead(MQ135_PIN);
  float vrl = (adc * 3.3f) / 4095.0f;
  if (vrl <= 0.0f) vrl = 0.0001f;
  float rs_kohm = ((3.3f - vrl) / vrl) * 10.0;
  float ratio = rs_kohm / 30.0;
  float ppm = 1.10 * powf(ratio, -0.45);
  if (!isfinite(ppm) || ppm < 0) ppm = 0;
  return ppm;
}

float readWeightG() {
  if (!scale.is_ready()) {
    Serial.println("HX711 not ready!");
    return 0.0f;
  }
  
  // Read multiple samples for stability
  float weight = (float)scale.get_units(10);
  
  // Handle negative values and calibration issues
  if (weight < 0) {
    weight = 0.0f; // Set negative weights to 0
  }
  
  // Apply calibration factor if needed
  weight = weight * calibration_factor;
  
  // Ensure weight is reasonable (0-1000g range)
  if (weight > 1000.0f) {
    weight = 1000.0f;
  }
  
  return weight;
}

// ------------------ CONTROLS ------------------
void readControls() {
  String payload;
  HTTPClient http;
  http.begin(firebasePath("/controls"));
  int code = http.GET();
  if (code >= 200 && code < 300) {
    payload = http.getString();
    Serial.println("Controls payload: " + payload);
    StaticJsonDocument<512> doc;
    if (!deserializeJson(doc, payload)) {
      // Read exhaust control (prioritize exhaust over fanTH)
      if (doc["exhaust"]["mode"])  ctrlExhaust.mode  = (const char*)doc["exhaust"]["mode"];
      if (doc["exhaust"]["state"]) ctrlExhaust.state = doc["exhaust"]["state"];
      
      // Only use fanTH if exhaust is not available (backward compatibility)
      if (!doc["exhaust"]["mode"] && doc["fanTH"]["mode"])  ctrlExhaust.mode  = (const char*)doc["fanTH"]["mode"];
      if (!doc["exhaust"]["state"] && doc["fanTH"]["state"]) ctrlExhaust.state = doc["fanTH"]["state"];

      // Read fanNH3 control
      if (doc["fanNH3"]["mode"])  ctrlFanNH3.mode  = (const char*)doc["fanNH3"]["mode"];
      if (doc["fanNH3"]["state"]) ctrlFanNH3.state = doc["fanNH3"]["state"];

      // Read pump control
      if (doc["pump"]["mode"])  ctrlPump.mode  = (const char*)doc["pump"]["mode"];
      if (doc["pump"]["state"]) ctrlPump.state = doc["pump"]["state"];

      // Read light control
      if (doc["light"]["mode"])  ctrlLight.mode  = (const char*)doc["light"]["mode"];
      if (doc["light"]["state"]) ctrlLight.state = doc["light"]["state"];

      // Debug output
      Serial.printf("Controls updated - Exhaust: %s/%s, FanNH3: %s/%s, Pump: %s/%s, Light: %s/%s\n",
                    ctrlExhaust.mode.c_str(), ctrlExhaust.state ? "ON" : "OFF",
                    ctrlFanNH3.mode.c_str(), ctrlFanNH3.state ? "ON" : "OFF",
                    ctrlPump.mode.c_str(), ctrlPump.state ? "ON" : "OFF",
                    ctrlLight.mode.c_str(), ctrlLight.state ? "ON" : "OFF");
    } else {
      Serial.println("Failed to parse controls JSON");
    }
  } else {
    Serial.println("Failed to fetch controls, HTTP code: " + String(code));
  }
  http.end();
}

// ------------------ PUSH HISTORICAL DATA ------------------
void pushSensors(float temp, float hum, float nh3ppm, int ldr, float weight, int water) {
  timeClient.update();
  time_t epochTime = timeClient.getEpochTime();
  struct tm *ptm = gmtime((time_t *)&epochTime);

  char dateStr[11];
  sprintf(dateStr, "%04d-%02d-%02d", ptm->tm_year + 1900, ptm->tm_mon + 1, ptm->tm_mday);
  char timeStr[9];
  sprintf(timeStr, "%02d-%02d-%02d", ptm->tm_hour, ptm->tm_min, ptm->tm_sec);

  String yearMonthDay = String(dateStr);
  String hhmmss = String(timeStr);

  String path = "/history/" + yearMonthDay + "/" + hhmmss;

  StaticJsonDocument<512> doc;
  doc["temperature_c"] = temp;
  doc["humidity_pct"]  = hum;
  doc["nh3_ppm"]       = nh3ppm;
  doc["ldr_raw"]       = ldr;
  doc["feed_weight_g"] = weight;
  doc["water_level"]   = water;
  doc["fanTH"]         = fanTHState;  // Keep for backward compatibility
  doc["fanNH3"]        = fanNH3State;
  doc["light"]         = lightState;
  doc["pump"]          = pumpState;

  String out;
  serializeJson(doc, out);
  firebasePut(path, out);
}

// ------------------ SETUP ------------------
void setupPins() {
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(RELAY3_PIN, OUTPUT);
  pinMode(RELAY4_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, HIGH);
  digitalWrite(RELAY2_PIN, HIGH);
  digitalWrite(RELAY3_PIN, HIGH);
  digitalWrite(RELAY4_PIN, HIGH);

  pinMode(WATER_PIN, INPUT_PULLUP);
  pinMode(LDR_PIN, INPUT);
}

void setup() {
  Serial.begin(115200);
  delay(100);
  setupPins();

  Serial.println("Connecting WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.print("\nWiFi OK. IP: ");
  Serial.println(WiFi.localIP());

  dht.begin();
  
  // Initialize load cell
  scale.begin(HX711_DOUT, HX711_SCK);
  scale.set_scale(calibration_factor);
  scale.tare();
  zero_offset = scale.read_average();
  
  Serial.println("Load cell calibration:");
  Serial.printf("Calibration factor: %.2f\n", calibration_factor);
  Serial.printf("Zero offset: %ld\n", zero_offset);
  Serial.println("Place known weight on scale for calibration...");
  delay(2000);
  
  // Test load cell reading
  float testWeight = readWeightG();
  Serial.printf("Initial weight reading: %.2f g\n", testWeight);

  timeClient.begin();
  Serial.println("Setup complete. Starting sensor loop...");
}

// ------------------ LOOP ------------------
void loop() {
  unsigned long now = millis();

  // Check for control updates more frequently
  if (now - lastControlsPoll >= CONTROLS_POLL_MS) {
    readControls();
    lastControlsPoll = now;
  }

  if (now - lastSensorMillis >= SENSOR_PUSH_MS) {
    lastSensorMillis = now;

    float temp = dht.readTemperature();
    float hum  = dht.readHumidity();
    float nh3ppm = readMQ135NH3ppm();
    int ldr = digitalRead(LDR_PIN);
    int water = digitalRead(WATER_PIN);
    float weight = readWeightG();

    // --- Fan Control Logic ---
    bool shouldTurnOnFans = false;
    bool shouldTurnOffFans = false;
    
    // Check if either exhaust or NH3 fan should be on
    bool exhaustShouldBeOn = false;
    bool nh3ShouldBeOn = false;
    
    // Exhaust fan logic (temp/humidity)
    if (ctrlExhaust.mode == "auto") {
      if (temp >= TEMP_ON_C || hum >= HUM_ON_PCT) {
        exhaustShouldBeOn = true;
        Serial.printf("Exhaust fan AUTO triggered - Temp: %.1fC (>=%.1f) OR Hum: %.1f%% (>=%.1f)\n", 
                     temp, TEMP_ON_C, hum, HUM_ON_PCT);
      } else if (temp <= TEMP_OFF_C && hum <= HUM_OFF_PCT) {
        exhaustShouldBeOn = false;
        Serial.printf("Exhaust fan AUTO can turn off - Temp: %.1fC (<=%.1f) AND Hum: %.1f%% (<=%.1f)\n", 
                     temp, TEMP_OFF_C, hum, HUM_OFF_PCT);
      }
    } else {
      // Manual mode - use dashboard control
      exhaustShouldBeOn = ctrlExhaust.state;
      Serial.printf("Exhaust fan MANUAL: %s\n", ctrlExhaust.state ? "ON" : "OFF");
    }
    
    // NH3 fan logic
    if (ctrlFanNH3.mode == "auto") {
      if (nh3ppm >= NH3_ON_PPM) {
        nh3ShouldBeOn = true;
        Serial.printf("NH3 fan AUTO triggered - NH3: %.1fppm (>=%.1f)\n", nh3ppm, NH3_ON_PPM);
      } else if (nh3ppm <= NH3_OFF_PPM) {
        nh3ShouldBeOn = false;
        Serial.printf("NH3 fan AUTO can turn off - NH3: %.1fppm (<=%.1f)\n", nh3ppm, NH3_OFF_PPM);
      }
    } else {
      // Manual mode - use dashboard control
      nh3ShouldBeOn = ctrlFanNH3.state;
      Serial.printf("NH3 fan MANUAL: %s\n", ctrlFanNH3.state ? "ON" : "OFF");
    }
    
    // Determine if fans should be on (either exhaust OR NH3)
    shouldTurnOnFans = exhaustShouldBeOn || nh3ShouldBeOn;
    
    // Determine if fans should be off (both exhaust AND NH3 should be off)
    shouldTurnOffFans = !exhaustShouldBeOn && !nh3ShouldBeOn;
    
    // Control both fans together (IN1 & IN2)
    if (shouldTurnOnFans && !fanTHState) {
      setFanTH(true);
      Serial.println("Fans ON - Exhaust or NH3 triggered");
    } else if (shouldTurnOffFans && fanTHState) {
      setFanTH(false);
      Serial.println("Fans OFF - All conditions normal");
    }
    
    // Update individual states for display
    fanNH3State = fanTHState; // Both fans work together

    // --- Pump ---
    if (ctrlPump.mode == "auto") {
      bool hasWater = (water == WATER_PRESENT_LEVEL);
      setPump(!hasWater);
      if (!hasWater && !alertNoWaterSent) { sendAlert("Water low! Pump ON"); alertNoWaterSent = true; }
      if (hasWater && alertNoWaterSent) { sendAlert("Water OK", "info"); alertNoWaterSent = false; }
    } else {
      // Manual mode - use dashboard control
      setPump(ctrlPump.state);
      Serial.println("Pump MANUAL: " + String(ctrlPump.state ? "ON" : "OFF"));
    }

    // --- Light ---
    if (ctrlLight.mode == "auto") {
      setLight(ldr == 0);
    } else {
      // Manual mode - use dashboard control
      setLight(ctrlLight.state);
      Serial.println("Light MANUAL: " + String(ctrlLight.state ? "ON" : "OFF"));
    }

    // --- Feed alert ---
    if (weight <= FEED_EMPTY_THRESH_G && !alertNoFeedSent) { sendAlert("Feed container empty! Please refill"); alertNoFeedSent = true; }
    if (weight > FEED_EMPTY_THRESH_G && alertNoFeedSent) { sendAlert("Feed OK", "info"); alertNoFeedSent = false; }

    // --- Debug ---
    Serial.printf("=== SENSOR READINGS ===\n");
    Serial.printf("Temp: %.1fC (ON:%.1f, OFF:%.1f) | Hum: %.1f%% (ON:%.1f, OFF:%.1f)\n", 
                  temp, TEMP_ON_C, TEMP_OFF_C, hum, HUM_ON_PCT, HUM_OFF_PCT);
    Serial.printf("NH3: %.1fppm (ON:%.1f, OFF:%.1f) | LDR:%d | Feed:%.1fg | Water:%d\n",
                  nh3ppm, NH3_ON_PPM, NH3_OFF_PPM, ldr, weight, water);
    Serial.printf("=== CONTROL STATES ===\n");
    Serial.printf("Exhaust: %s/%s | FanNH3: %s/%s | Pump: %s/%s | Light: %s/%s\n",
                  ctrlExhaust.mode.c_str(), ctrlExhaust.state ? "ON" : "OFF",
                  ctrlFanNH3.mode.c_str(), ctrlFanNH3.state ? "ON" : "OFF",
                  ctrlPump.mode.c_str(), ctrlPump.state ? "ON" : "OFF",
                  ctrlLight.mode.c_str(), ctrlLight.state ? "ON" : "OFF");
    Serial.printf("=== ACTUAL OUTPUTS ===\n");
    Serial.printf("Pump:%d | Fans:%d | Light:%d\n", pumpState, fanTHState, lightState);
    Serial.printf("=======================\n");

    // --- Push historical data ---
    pushSensors(temp, hum, nh3ppm, ldr, weight, water);
  }

  delay(5);
}
