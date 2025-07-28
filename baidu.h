#ifndef BAIDU_H
#define BAIDU_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "driver/i2s.h"

// 函数声明
void speechinit();        // 语音初始化函数（使用ESP-IDF原生驱动）
String speech_use();      // 语音采集及百度转文字函数（使用16kHz PCM直传）
void start_recording_to_wav();  // 录音并保存为WAV文件函数
void start_recording_to_wav_optimized();  // 优化录音并保存为WAV文件函数
void save_wav_file(const char* mode);  // 保存WAV文件函数

// 全局变量声明
extern const int buttonPin;
// ledPin 已移除，避免硬件冲突
extern HTTPClient http_client;
extern const char* ssid;
extern const char* password;

#endif