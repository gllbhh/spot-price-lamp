#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include <Adafruit_NeoPixel.h>

// ---------------- WiFi ----------------
const char* ssid     = "WIFI-NAME";
const char* password = "WIFI-PASS";

// ---------------- API -----------------
const char* API_URL  = "https://api.porssisahko.net/v2/price.json"; // single-value endpoint

// ------------- Timezone ---------------
const char* TZ_HELSINKI = "EET-2EEST,M3.5.0/3,M10.5.0/4";

// ------------- NeoPixels --------------
#define NEOPIXEL_PIN     16          // GPIO for data line
#define N_PIXELS         4          // number of LEDs
#define NEOPIXEL_BRIGHT  255         // 0..255 brightness
Adafruit_NeoPixel strip(N_PIXELS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

// ----------- User thresholds ----------
const float PRICE_GREEN_C = 0.0f;   // <= this => pure green
const float PRICE_RED_C   = 16.0f;  // >= this => pure red

// ----------- Scheduling ---------------
time_t nextFetchEpoch = 0;

// -------------- Helpers ---------------
static void isoUtcNow(char out[25]) {
  time_t now = time(nullptr);
  struct tm g; gmtime_r(&now, &g);
  strftime(out, 25, "%Y-%m-%dT%H:%M:%SZ", &g); // "YYYY-MM-DDTHH:MM:SSZ"
}

static time_t nextQuarterHour(time_t t) {
  return ((t / 900) + 1) * 900 + 2; // 15 min + small margin
}

// Map 0..1 to green->red, then gamma correct
static uint32_t colorGradient01(float x01) {
  if (x01 < 0) x01 = 0; if (x01 > 1) x01 = 1;
  uint8_t r = (uint8_t)roundf(255.0f * x01);
  uint8_t g = (uint8_t)roundf(255.0f * (1.0f - x01));
  return strip.gamma32(strip.Color(r, g, 0));
}

// Always light all pixels with the color determined by price
static void showPriceColor(float price_cents) {
  // Normalize price to 0..1 across [PRICE_GREEN_C .. PRICE_RED_C]
  float x01;
  if (PRICE_RED_C <= PRICE_GREEN_C) {
    x01 = 1.0f; // avoid div-by-zero; default to red range
  } else {
    x01 = (price_cents - PRICE_GREEN_C) / (PRICE_RED_C - PRICE_GREEN_C);
  }
  if (x01 < 0) x01 = 0; if (x01 > 1) x01 = 1;

  uint32_t col = colorGradient01(x01);
  for (int i = 0; i < N_PIXELS; ++i) strip.setPixelColor(i, col);
  strip.show();
}

// Error color (keeps pixels lit)
static void showErrorPixels() {
  uint32_t blue = strip.gamma32(strip.Color(0, 0, 255));
  for (int i = 0; i < N_PIXELS; ++i) strip.setPixelColor(i, blue);
  strip.show();
}

void fetchAndPrintCurrent() {
  time_t nowUtc = time(nullptr);

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    showErrorPixels();
    nextFetchEpoch = nowUtc + 30;
    return;
  }

  char iso[25]; isoUtcNow(iso);
  String url = String(API_URL) + "?date=" + iso;

  WiFiClientSecure client;
  client.setInsecure();                   // simplest TLS for ESP32
  HTTPClient http;
  http.setTimeout(10000);
  http.useHTTP10(true);                   // avoid chunked transfers
  http.addHeader("Accept-Encoding", "identity");
  http.addHeader("User-Agent", "ESP32-PriceClient/1.2");

  if (!http.begin(client, url)) {
    Serial.println("HTTP begin() failed");
    showErrorPixels();
    nextFetchEpoch = nowUtc + 60;
    return;
  }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("HTTP GET failed: %d\n", code);
    http.end();
    showErrorPixels();
    nextFetchEpoch = nowUtc + 60;
    return;
  }

  String payload = http.getString();
  http.end();

  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.printf("JSON error: %s\n", err.c_str());
    showErrorPixels();
    nextFetchEpoch = nowUtc + 60;
    return;
  }

  float price = doc["price"] | NAN;

  // Print local Helsinki time + price
  struct tm lt; localtime_r(&nowUtc, &lt);
  char whenLocal[32]; strftime(whenLocal, sizeof(whenLocal), "%Y-%m-%d %H:%M", &lt);

  if (!isnan(price)) {
    Serial.printf("[%s Helsinki] Current price: %.2f c/kWh (green<=%.2f, red>=%.2f)\n",
                  whenLocal, price, PRICE_GREEN_C, PRICE_RED_C);
    showPriceColor(price);
  } else {
    Serial.printf("[%s Helsinki] Current price: (missing)\n", whenLocal);
    showErrorPixels();
  }

  nextFetchEpoch = nextQuarterHour(nowUtc);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  // LEDs first so status is visible
  strip.begin();
  strip.setBrightness(NEOPIXEL_BRIGHT);
  for (int i = 0; i < N_PIXELS; ++i) strip.setPixelColor(i, 0);
  strip.show();

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) { delay(350); Serial.print("."); }
  Serial.println("\nWiFi connected");

  // NTP + timezone (Europe/Helsinki)
  configTzTime(TZ_HELSINKI, "pool.ntp.org", "time.nist.gov");
  Serial.print("Syncing time");
  while (time(nullptr) < 1700000000) { delay(250); Serial.print("."); } // wait for sane clock
  Serial.println();

  fetchAndPrintCurrent(); // immediate first fetch
}

void loop() {
  time_t now = time(nullptr);
  if (nextFetchEpoch == 0 || now >= nextFetchEpoch) {
    fetchAndPrintCurrent();
  }
  delay(200);
}
