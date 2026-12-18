/* ============================================================================
   CABECALHOS FALSOS - compila o firmware do ATO no PC, sem placa

   Isto nao emula o ESP32: so declara o suficiente para o g++ aceitar o
   main.cpp e apontar erro de verdade - printf com argumento trocado, variavel
   usada dentro de um #if que nao compila, funcao com assinatura errada.

   Uso:
     cd stub && bash combos.sh
   ============================================================================ */
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <string>
#include <functional>

/* ---------------------------------------------------------------- Arduino */
#define PROGMEM
#define IRAM_ATTR
#define F(x) (x)
#define HIGH 1
#define LOW  0
#define INPUT        0x01
#define OUTPUT       0x02
#define INPUT_PULLUP 0x05
#define RISING  1
#define FALLING 2
#define ADC_11db 3

#define ESP_ARDUINO_VERSION_MAJOR 2

typedef uint8_t byte;

unsigned long millis();
unsigned long micros();
void delay(unsigned long);
void delayMicroseconds(unsigned int);
void pinMode(uint8_t, uint8_t);
void digitalWrite(uint8_t, uint8_t);
int  digitalRead(uint8_t);
int  analogRead(uint8_t);
void analogSetPinAttenuation(uint8_t, int);
void analogReadResolution(int);
unsigned long pulseIn(uint8_t, uint8_t, unsigned long);
uint8_t digitalPinToInterrupt(uint8_t);
void attachInterrupt(uint8_t, void (*)(void), int);
void noInterrupts();
void interrupts();

template <class T> constexpr T min(T a, T b) { return a < b ? a : b; }
template <class T> constexpr T max(T a, T b) { return a > b ? a : b; }

template <class T, class A, class B>
constexpr T constrain(T v, A lo, B hi) {
  return v < (T)lo ? (T)lo : (v > (T)hi ? (T)hi : v);
}

/* --------------------------------------------------------------- FreeRTOS */
#define pdMS_TO_TICKS(x) (x)
void vTaskDelay(uint32_t);
void xTaskCreatePinnedToCore(void (*)(void*), const char*, uint32_t, void*,
                             int, void*, int);

/* ------------------------------------------------------------- watchdog */
struct esp_task_wdt_config_t {
  uint32_t timeout_ms;
  int      idle_core_mask;
  bool     trigger_panic;
};
void esp_task_wdt_init(const esp_task_wdt_config_t*);
void esp_task_wdt_init(uint32_t, bool);
void esp_task_wdt_add(void*);
void esp_task_wdt_reset();

/* ----------------------------------------------------------------- String */
class String {
 public:
  std::string s;
  String() {}
  String(const char* p) : s(p ? p : "") {}
  String(const std::string& p) : s(p) {}
  bool operator==(const char* p) const { return s == (p ? p : ""); }
  bool operator==(const String& o) const { return s == o.s; }
  const char* c_str() const { return s.c_str(); }
  int    toInt()   const { return atoi(s.c_str()); }
  float  toFloat() const { return (float)atof(s.c_str()); }
  size_t length()  const { return s.size(); }
};

/* -------------------------------------------------------------- Serial */
class HardwareSerial {
 public:
  void begin(unsigned long) {}
  void print(const char*) {}
  void print(int) {}
  void println(const char*) {}
  void println() {}
  int  printf(const char*, ...) { return 0; }
};
extern HardwareSerial Serial;

/* ----------------------------------------------------------------- Wire */
class TwoWire {
 public:
  void begin(int, int) {}
};
extern TwoWire Wire;

/* ------------------------------------------------------------ IPAddress */
class IPAddress {
 public:
  String toString() const { return String("0.0.0.0"); }
};

/* ----------------------------------------------------------------- WiFi */
#define WL_CONNECTED 3
#define WIFI_STA 1
#define WIFI_AP  2
class WiFiClass {
 public:
  void mode(int) {}
  void setHostname(const char*) {}
  void begin(const char*, const char*) {}
  int  status() { return WL_CONNECTED; }
  IPAddress localIP() { return IPAddress(); }
  bool softAP(const char*, const char*) { return true; }
  IPAddress softAPIP() { return IPAddress(); }
};
extern WiFiClass WiFi;

/* ---------------------------------------------------------------- mDNS */
class MDNSResponder {
 public:
  bool begin(const char*) { return true; }
  void addService(const char*, const char*, uint16_t) {}
};
extern MDNSResponder MDNS;

/* ----------------------------------------------------------------- OTA */
class ArduinoOTAClass {
 public:
  void setHostname(const char*) {}
  void setPassword(const char*) {}
  ArduinoOTAClass& onStart(std::function<void()>) { return *this; }
  void begin() {}
  void handle() {}
};
extern ArduinoOTAClass ArduinoOTA;

/* ----------------------------------------------------------------- ESP */
class EspClass {
 public:
  uint32_t getFreeHeap() { return 200000; }
};
extern EspClass ESP;

/* --------------------------------------------------------- Preferences */
class Preferences {
 public:
  bool begin(const char*, bool = false) { return true; }
  void end() {}
  void clear() {}
  void     putUChar(const char*, uint8_t) {}
  void     putUShort(const char*, uint16_t) {}
  void     putShort(const char*, int16_t) {}
  uint8_t  getUChar(const char*, uint8_t d = 0) { return d; }
  uint16_t getUShort(const char*, uint16_t d = 0) { return d; }
  int16_t  getShort(const char*, int16_t d = 0) { return d; }
};

/* --------------------------------------------------------------- OLED */
#define SSD1306_WHITE 1
#define SSD1306_BLACK 0
#define SSD1306_SWITCHCAPVCC 2
class Adafruit_SSD1306 {
 public:
  Adafruit_SSD1306(int, int, TwoWire*, int) {}
  bool begin(int, uint8_t) { return true; }
  void clearDisplay() {}
  void display() {}
  void setTextColor(int) {}
  void setTextSize(int) {}
  void setCursor(int, int) {}
  void print(const char*) {}
  void print(int) {}
  void print(const String& v) { (void)v; }
  void drawPixel(int, int, int) {}
  void drawRect(int, int, int, int, int) {}
  void fillRect(int, int, int, int, int) {}
  void drawFastHLine(int, int, int, int) {}
  void drawFastVLine(int, int, int, int) {}
  void fillTriangle(int, int, int, int, int, int, int) {}
};

/* ------------------------------------------------------------- 1-Wire */
class OneWire {
 public:
  OneWire(uint8_t) {}
};
class DallasTemperature {
 public:
  DallasTemperature(OneWire*) {}
  void  begin() {}
  void  setResolution(int) {}
  void  setWaitForConversion(bool) {}
  void  requestTemperatures() {}
  float getTempCByIndex(int) { return 25.0f; }
};

/* ------------------------------------------------------- servidor web */
#define HTTP_GET  1
#define HTTP_POST 2
class AsyncWebParameter {
 public:
  String value() const { return String("0"); }
};
class AsyncWebServerRequest {
 public:
  bool hasParam(const char*, bool = false) { return false; }
  AsyncWebParameter* getParam(const char*, bool = false) {
    static AsyncWebParameter p;
    return &p;
  }
  void send(int, const char*, const char*) {}
};
class AsyncWebServer {
 public:
  AsyncWebServer(uint16_t) {}
  void on(const char*, int, std::function<void(AsyncWebServerRequest*)>) {}
  void onNotFound(std::function<void(AsyncWebServerRequest*)>) {}
  void begin() {}
};

/* ------------------------------------------------------------- TLS/HTTP */
class WiFiClientSecure {
 public:
  void setCACert(const char*) {}
  void setInsecure() {}
  void setTimeout(uint32_t) {}
  int  connect(const char*, uint16_t) { return 1; }
  bool connected() { return true; }
  int  available() { return 0; }
  int  read() { return -1; }
  void print(const char*) {}
  void stop() {}
  String readStringUntil(char) { return String(""); }
};

#define HTTPC_FORCE_FOLLOW_REDIRECTS 1
class HTTPClient {
 public:
  bool begin(WiFiClientSecure&, const char*) { return true; }
  bool begin(const char*) { return true; }
  void addHeader(const char*, const char*) {}
  void setTimeout(uint32_t) {}
  void setConnectTimeout(uint32_t) {}
  void setFollowRedirects(int) {}
  int  POST(uint8_t*, size_t) { return 200; }
  void end() {}
};
