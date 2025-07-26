#ifndef BAIDU_H
#define BAIDU_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <I2S.h>
#include <ArduinoJson.h>

// 函数声明
void speechinit();        // 语音初始化函数
String speech_use();      // 语音采集及百度转文字函数

// 全局变量声明
extern const int buttonPin;
extern const int ledPin;
extern HTTPClient http_client;
extern const char* ssid;
extern const char* password;
extern uint16_t adc_data[];
extern uint8_t adc_start_flag;
extern uint8_t adc_complete_flag;
extern char data_json[];

#endif