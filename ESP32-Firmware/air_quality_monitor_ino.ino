#include <air_quality_monitor_inferencing.h>
#include <DHT.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ============================================
// CONFIGURATION
// ============================================

const char* WIFI_SSID     = "Redmi6G";
const char* WIFI_PASSWORD = "yassine2000";
const char* TS_API_KEY    = "PJN4390K4KQ21IZ0";
const char* TELEGRAM_TOKEN   = "8950107196:AAGq3EVq8L8zvKfJ7b2Nktf4jdI082jkCEc";
const char* TELEGRAM_CHAT_ID = "6059443122";

const unsigned long ALERT_INTERVAL = 300000;
unsigned long lastAlertSent = 0;
int lastAlertClass = 0;

const unsigned long TS_INTERVAL = 20000;
const unsigned long WARMUP_MS   = 120000;

// ============================================
// PINS
// ============================================

#define PIN_DHT_DATA   4
#define PIN_MQ2_AOUT   34
#define PIN_LED_GREEN  27
#define PIN_LED_YELLOW 26
#define PIN_LED_RED    25
#define DHT_TYPE DHT22

// ============================================
// VARIABLES GLOBALES
// ============================================

DHT dht(PIN_DHT_DATA, DHT_TYPE);

unsigned long lastThingSpeak = 0;

float valMQ2  = 0;
float valTemp = 0;
float valHum  = 0;
String qualite = "unknown";
float MQ2_BASELINE = 0;

#define NB_ECH 10
float bufMQ2[NB_ECH];
int idxMQ2 = 0;

unsigned long lastBlinkUpdate = 0;
bool blinkPhase = false;

// ============================================
// FEATURES TINYML
// ============================================

#define FEATURE_COUNT EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE
static float inference_features[FEATURE_COUNT];

// ============================================
// LEDs
// ============================================

void eteindreLEDs() {
  digitalWrite(PIN_LED_GREEN,  LOW);
  digitalWrite(PIN_LED_YELLOW, LOW);
  digitalWrite(PIN_LED_RED,    LOW);
}

void initLEDs() {
  pinMode(PIN_LED_GREEN,  OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED,    OUTPUT);
  eteindreLEDs();
}

void testLEDs() {
  Serial.println("[TEST] LEDs...");
  digitalWrite(PIN_LED_GREEN,  HIGH); delay(300);
  digitalWrite(PIN_LED_YELLOW, HIGH); delay(300);
  digitalWrite(PIN_LED_RED,    HIGH); delay(300);
  eteindreLEDs();
  Serial.println("[TEST] LEDs OK");
}

void setLEDs(String q) {
  unsigned long now = millis();
  eteindreLEDs();

  if (q == "excellent") {
    digitalWrite(PIN_LED_GREEN, HIGH);
  }
  else if (q == "bon") {
    if (now - lastBlinkUpdate >= 600) {
      lastBlinkUpdate = now;
      blinkPhase = !blinkPhase;
    }
    digitalWrite(PIN_LED_GREEN, blinkPhase ? HIGH : LOW);
  }
  else if (q == "modere") {
    digitalWrite(PIN_LED_YELLOW, HIGH);
  }
  else if (q == "poor") {
    if (now - lastBlinkUpdate >= 400) {
      lastBlinkUpdate = now;
      blinkPhase = !blinkPhase;
    }
    digitalWrite(PIN_LED_YELLOW, blinkPhase ? HIGH : LOW);
    digitalWrite(PIN_LED_RED,    blinkPhase ? HIGH : LOW);
  }
  else if (q == "dangereux") {
    digitalWrite(PIN_LED_RED, HIGH);
  }
}

// ============================================
// CONVERSION
// ============================================

int qualiteToCode(String q) {
  if (q == "excellent") return 1;
  if (q == "bon")       return 2;
  if (q == "modere")    return 3;
  if (q == "poor")      return 4;
  if (q == "dangereux") return 5;
  return 0;
}

String normalizeLabel(String label) {
  label.toLowerCase();
  if (label == "excellent")                              return "excellent";
  if (label == "bon"  || label == "good")                return "bon";
  if (label == "modere" || label == "modéré"
                        || label == "moderate")          return "modere";
  if (label == "poor" || label == "mauvais")             return "poor";
  if (label == "dangereux" || label == "dangerous")      return "dangereux";
  return label;
}

// ============================================
// CALLBACK EDGE IMPULSE
// ============================================

static int get_feature_data(size_t offset, size_t length, float *out_ptr) {
  for (size_t i = 0; i < length; i++) {
    out_ptr[i] = inference_features[offset + i];
  }
  return 0;
}

// ============================================
// PREPARATION DES FEATURES
// ============================================

void prepareFeatures(float mq2_delta, float temp, float hum) {
  for (int i = 0; i < FEATURE_COUNT; i++) {
    int pos = i % 3;
    if      (pos == 0) inference_features[i] = mq2_delta;
    else if (pos == 1) inference_features[i] = temp;
    else               inference_features[i] = hum;
  }
}

// ============================================
// CLASSIFICATION TINYML UNIQUEMENT
// ============================================

String classifyWithTinyML(float mq2_delta, float temp, float hum) {
  prepareFeatures(mq2_delta, temp, hum);

  ei::signal_t signal;
  signal.total_length = FEATURE_COUNT;
  signal.get_data = &get_feature_data;

  ei_impulse_result_t result = {0};

  EI_IMPULSE_ERROR err = run_classifier(&signal, &result, false);

  if (err != EI_IMPULSE_OK) {
    Serial.print("[TinyML] Erreur run_classifier: ");
    Serial.println(err);
    return "unknown";
  }

  int   best_index = 0;
  float best_prob  = result.classification[0].value;

  for (int i = 1; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (result.classification[i].value > best_prob) {
      best_prob  = result.classification[i].value;
      best_index = i;
    }
  }

  String label = normalizeLabel(String(result.classification[best_index].label));

  Serial.printf("[TinyML] Prediction: %s (confiance: %.2f)\n",
                label.c_str(), best_prob);

  return label;
}

// ============================================
// CAPTEURS
// ============================================

float lireMQ2() {
  bufMQ2[idxMQ2] = analogRead(PIN_MQ2_AOUT);
  idxMQ2 = (idxMQ2 + 1) % NB_ECH;
  float s = 0;
  for (int i = 0; i < NB_ECH; i++) s += bufMQ2[i];
  return s / NB_ECH;
}

void initBufferMQ2() {
  float v = analogRead(PIN_MQ2_AOUT);
  for (int i = 0; i < NB_ECH; i++) bufMQ2[i] = v;
}

void measureBaseline() {
  Serial.println("Mesure baseline...");
  float sum = 0;
  for (int i = 0; i < 20; i++) {
    sum += analogRead(PIN_MQ2_AOUT);
    delay(200);
  }
  MQ2_BASELINE = sum / 20.0;
  Serial.print("Baseline = ");
  Serial.println(MQ2_BASELINE);
}

// ============================================
// THINGSPEAK
// ============================================

void envoiThingSpeak(float mq2, float temp, float hum, String lbl) {
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  String url = "http://api.thingspeak.com/update?api_key=" + String(TS_API_KEY)
             + "&field1=" + String(mq2,  1)
             + "&field2=" + String(temp, 1)
             + "&field3=" + String(hum,  1)
             + "&field4=" + String(qualiteToCode(lbl));

  http.begin(url);
  http.setTimeout(5000);
  int code = http.GET();
  Serial.println(code > 0 ? "[TS] Envoi OK" : "[TS] Erreur");
  http.end();
}

// ============================================
// TELEGRAM
// ============================================

String urlEncode(const String& str) {
  String encoded = "";
  for (int i = 0; i < str.length(); i++) {
    char c = str[i];
    if      (c == ' ')  encoded += "+";
    else if (c == '\n') encoded += "%0A";
    else if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
      encoded += c;
    else {
      encoded += "%";
      encoded += String((c >> 4) & 0xF, HEX);
      encoded += String(c & 0xF, HEX);
    }
  }
  return encoded;
}

void sendTelegram(String message) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;

  String url = "https://api.telegram.org/bot" + String(TELEGRAM_TOKEN)
             + "/sendMessage?chat_id=" + String(TELEGRAM_CHAT_ID)
             + "&text=" + urlEncode(message);

  http.begin(client, url);
  int code = http.GET();
  Serial.println(code == 200 ? "[Telegram] OK"
                              : "[Telegram] Erreur: " + String(code));
  http.end();
}

void checkAndSendAlert(int classe, float mq2, float temp, float hum) {
  unsigned long now = millis();
  if (classe < 4) return;
  if (now - lastAlertSent < ALERT_INTERVAL && lastAlertClass == classe) return;

  String niveau = (classe == 5) ? "DANGER" : "MAUVAIS";
  String msg = niveau + " - Qualite Air\n"
             + "Classe: " + String(classe) + "/5\n"
             + "MQ-2: "  + String((int)mq2) + "\n"
             + "Temp: "  + String(temp, 1) + " C\n"
             + "Hum: "   + String(hum,  1) + "%\n"
             + "Lieu: Classe MLAIM";

  sendTelegram(msg);
  lastAlertSent  = now;
  lastAlertClass = classe;
  Serial.println("[ALERT] Alerte envoyee - classe " + String(classe));
}

// ============================================
// AFFICHAGE
// ============================================

void afficherQualite(String q) {
  if      (q == "excellent") Serial.println("Qual:  EXCELLENT  (Vert fixe)");
  else if (q == "bon")       Serial.println("Qual:  BON        (Vert clignote)");
  else if (q == "modere")    Serial.println("Qual:  MODERE     (Jaune fixe)");
  else if (q == "poor")      Serial.println("Qual:  MAUVAIS    (Jaune+Rouge clignote)");
  else if (q == "dangereux") Serial.println("Qual:  DANGEREUX  (Rouge fixe)");
  else                       Serial.println("Qual:  UNKNOWN");
}

// ============================================
// SETUP
// ============================================

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);

  Serial.println("\n============================");
  Serial.println("     AIRGUARD ESP32");
  Serial.println("   TinyML Only - No Seuils");
  Serial.println("============================\n");

  initLEDs();
  testLEDs();

  dht.begin();
  delay(1000);

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h))
    Serial.println("[WARN] DHT22 non detecte !");
  else
    Serial.println("[INIT] DHT22 OK");

  initBufferMQ2();

  Serial.print("[INIT] Prechauffage MQ-2 [");
  for (int i = 0; i < 20; i++) {
    lireMQ2();
    delay(WARMUP_MS / 20);
    Serial.print("=");
  }
  Serial.println("] OK");

  measureBaseline();

  Serial.print("[INIT] WiFi ");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int tentatives = 0;
  while (WiFi.status() != WL_CONNECTED && tentatives++ < 30) {
    delay(500);
    Serial.print(".");
    digitalWrite(PIN_LED_YELLOW, !digitalRead(PIN_LED_YELLOW));
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED)
    Serial.println("[INIT] WiFi: " + WiFi.localIP().toString());
  else
    Serial.println("[INIT] WiFi offline");

  eteindreLEDs();
  digitalWrite(PIN_LED_GREEN, HIGH);
  Serial.println("\n>>> SYSTEME PRET <<<\n");
}

// ============================================
// LOOP
// ============================================

void loop() {
  unsigned long now = millis();

  valMQ2  = lireMQ2();
  valTemp = dht.readTemperature();
  valHum  = dht.readHumidity();

  if (isnan(valTemp) || isnan(valHum)) {
    Serial.println("[ERR] DHT22 erreur");
    delay(2000);
    return;
  }

  float mq2_delta = valMQ2 - MQ2_BASELINE;

  Serial.printf("Baseline: %.0f | MQ-2: %.0f | Delta: %.0f\n",
                MQ2_BASELINE, valMQ2, mq2_delta);

  qualite = classifyWithTinyML(mq2_delta, valTemp, valHum);

  int classeCode = qualiteToCode(qualite);
  checkAndSendAlert(classeCode, valMQ2, valTemp, valHum);

  Serial.println("------------------------");
  Serial.printf("MQ-2:  %.0f\n", valMQ2);
  Serial.printf("Delta: %.0f\n", mq2_delta);
  Serial.printf("Temp:  %.1f C\n", valTemp);
  Serial.printf("Hum:   %.1f %%\n", valHum);
  afficherQualite(qualite);
  setLEDs(qualite);

  if (now - lastThingSpeak >= TS_INTERVAL) {
    envoiThingSpeak(valMQ2, valTemp, valHum, qualite);
    lastThingSpeak = now;
  }

  Serial.println("------------------------\n");
  delay(1000);
}