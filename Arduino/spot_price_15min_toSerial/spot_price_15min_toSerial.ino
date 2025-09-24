#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>

const char* ssid     = "WIFI-SSID";
const char* password = "WIFI-PASSWORD";

// Single-value endpoint: give it an ISO8601 UTC time, get the price for that moment
const char* API_URL  = "https://api.porssisahko.net/v2/price.json";

// Europe/Helsinki incl. DST
const char* TZ_HELSINKI = "EET-2EEST,M3.5.0/3,M10.5.0/4";

time_t nextFetchEpoch = 0;

// --- helpers ---
static void isoUtcNow(char out[25]) {
  time_t now = time(nullptr);
  struct tm g; gmtime_r(&now, &g);
  // "YYYY-MM-DDTHH:MM:SSZ" => 20 chars + NUL
  strftime(out, 25, "%Y-%m-%dT%H:%M:%SZ", &g);
}

static time_t nextQuarterHour(time_t t) {
  return ((t / 900) + 1) * 900 + 2; // +2s margin
}

void fetchAndPrintCurrent() {
  time_t nowUtc = time(nullptr);

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    nextFetchEpoch = nowUtc + 30;
    return;
  }

  char iso[25]; isoUtcNow(iso);
  String url = String(API_URL) + "?date=" + iso;

  WiFiClientSecure client;
  client.setInsecure();                // for simplicity
  HTTPClient http;
  http.setTimeout(10000);
  http.useHTTP10(true);                // avoid chunked transfers
  http.addHeader("Accept-Encoding", "identity"); // ask for plain JSON (no gzip)
  http.addHeader("User-Agent", "ESP32-PriceClient/1.0");

  if (!http.begin(client, url)) {
    Serial.println("HTTP begin() failed");
    nextFetchEpoch = nowUtc + 60;
    return;
  }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("HTTP GET failed: %d\n", code);
    http.end();
    nextFetchEpoch = nowUtc + 60;
    return;
  }

  String payload = http.getString();
  http.end();

  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.printf("JSON error: %s\n", err.c_str());
    nextFetchEpoch = nowUtc + 60;
    return;
  }

  float price = doc["price"] | NAN;

  // Print local Helsinki time + price
  struct tm lt; localtime_r(&nowUtc, &lt);
  char whenLocal[32]; strftime(whenLocal, sizeof(whenLocal), "%Y-%m-%d %H:%M", &lt);
  if (!isnan(price)) {
    Serial.printf("[%s Helsinki] Current price: %.2f c/kWh\n", whenLocal, price);
  } else {
    Serial.printf("[%s Helsinki] Current price: (missing)\n", whenLocal);
  }

  nextFetchEpoch = nextQuarterHour(nowUtc);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) { delay(350); Serial.print("."); }
  Serial.println("\nWiFi connected");

  // NTP + timezone so localtime() prints Helsinki time
  configTzTime(TZ_HELSINKI, "pool.ntp.org", "time.nist.gov");
  Serial.print("Syncing time");
  while (time(nullptr) < 1700000000) { delay(250); Serial.print("."); } // wait for sane clock
  Serial.println();

  fetchAndPrintCurrent(); // do an immediate fetch
}

void loop() {
  time_t now = time(nullptr);
  if (nextFetchEpoch == 0 || now >= nextFetchEpoch) {
    fetchAndPrintCurrent();
  }
  delay(200);
}
