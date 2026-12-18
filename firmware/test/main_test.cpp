#include "stubs.h"
HardwareSerial Serial;
TwoWire Wire;
WiFiClass WiFi;
MDNSResponder MDNS;
ArduinoOTAClass ArduinoOTA;
EspClass ESP;
unsigned long millis(){return 0;}
unsigned long micros(){return 0;}
void delay(unsigned long){}
void delayMicroseconds(unsigned int){}
void pinMode(uint8_t,uint8_t){}
void digitalWrite(uint8_t,uint8_t){}
int digitalRead(uint8_t){return 0;}
int analogRead(uint8_t){return 0;}
void analogSetPinAttenuation(uint8_t,int){}
void analogReadResolution(int){}
unsigned long pulseIn(uint8_t,uint8_t,unsigned long){return 0;}
uint8_t digitalPinToInterrupt(uint8_t p){return p;}
void attachInterrupt(uint8_t,void(*)(void),int){}
void vTaskDelay(uint32_t){}
void xTaskCreatePinnedToCore(void(*)(void*),const char*,uint32_t,void*,int,void*,int){}
void esp_task_wdt_init(const esp_task_wdt_config_t*){}
void esp_task_wdt_init(uint32_t,bool){}
void esp_task_wdt_add(void*){}
void esp_task_wdt_reset(){}
void noInterrupts(){}
void interrupts(){}

#include "../src/main.cpp"
