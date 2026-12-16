// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// All network work runs in its own task on core 0, so it does not stall the
// 200 Hz control loop on core 1.
#include "net/wireless.h"
#include "common/config.h"
#include <ArduinoOTA.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>
#include <freertos/task.h>

#if __has_include("net/wifi_secrets.h")
#include "net/wifi_secrets.h"
#else
#error "copy src/net/wifi_secrets.example.h to src/net/wifi_secrets.h and fill it in"
#endif

static const char* HOSTNAME = "mip-robot";

ConsoleStream Console;

static StreamBufferHandle_t txBuf, rxBuf;
static WiFiServer server(23);
static volatile bool updating = false;
static volatile bool lostClient = false;
static const char* firmwareName = "";

int ConsoleStream::available() {
  int n = Serial.available();
  if (rxBuf) n += xStreamBufferBytesAvailable(rxBuf);
  return n;
}

int ConsoleStream::read() {
  if (Serial.available()) return Serial.read();
  uint8_t b;
  if (rxBuf && xStreamBufferReceive(rxBuf, &b, 1, 0) == 1) return b;
  return -1;
}

int ConsoleStream::peek() { return Serial.peek(); }

size_t ConsoleStream::write(uint8_t b) { return write(&b, 1); }

size_t ConsoleStream::write(const uint8_t* data, size_t len) {
  Serial.write(data, len);
  if (txBuf) xStreamBufferSend(txBuf, data, len, 0);
  return len;
}

static bool joinHomeWifi() {
  if (!HOME_SSID[0]) return false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(HOME_SSID, HOME_PASS);
  for (int i = 0; i < 100 && WiFi.status() != WL_CONNECTED; i++) vTaskDelay(pdMS_TO_TICKS(100));
  return WiFi.status() == WL_CONNECTED;
}

static void netTask(void*) {
  WiFi.setHostname(HOSTNAME);
  bool home = joinHomeWifi();
  if (!home) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
  }
  WiFi.setSleep(false);

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() {
    updating = true;
    digitalWrite(PIN_MOTOR_STBY, LOW);  // flash writes freeze the loop, so cut the driver
  });
  ArduinoOTA.onError([](ota_error_t) { ESP.restart(); });
  ArduinoOTA.begin();
  server.begin();

  WiFiClient client;
  uint8_t chunk[256];
  for (;;) {
    ArduinoOTA.handle();

    WiFiClient incoming = server.accept();
    if (incoming) {                     // newest connection wins
      if (client) { client.stop(); lostClient = true; }
      client = incoming;
      client.printf("# connected to %s, running the %s firmware\n", HOSTNAME, firmwareName);
    }

    bool linkUp = home ? WiFi.status() == WL_CONNECTED : WiFi.softAPgetStationNum() > 0;
    if (client && (!linkUp || !client.connected())) {
      client.stop();
      lostClient = true;
    }

    while (client && client.available()) {
      int n = client.read(chunk, sizeof(chunk));
      if (n <= 0) break;
      xStreamBufferSend(rxBuf, chunk, n, 0);
    }

    size_t n = xStreamBufferReceive(txBuf, chunk, sizeof(chunk), 0);
    if (n && client) client.write(chunk, n);

    vTaskDelay(pdMS_TO_TICKS(n == sizeof(chunk) ? 1 : 5));
  }
}

void wirelessInit(const char* firmware) {
  firmwareName = firmware;
  txBuf = xStreamBufferCreate(8192, 1);
  rxBuf = xStreamBufferCreate(256, 1);
  xTaskCreatePinnedToCore(netTask, "net", 8192, nullptr, 1, nullptr, 0);
}

bool wirelessUpdating() { return updating; }

bool wirelessLostClient() {
  if (!lostClient) return false;
  lostClient = false;
  return true;
}
