#ifndef BAIDU_H
#define BAIDU_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "driver/i2s.h"
#include "FS.h"
#include "SD.h"
#include "SPI.h"

// 简化的HTTP语音识别系统
// 保留内存优化成果，移除复杂的WebSocket架构

// 核心API函数
void speechinit();                    // 初始化语音识别系统
String speech_use();                  // 优化的HTTP语音识别
void save_wav_file(const char* mode); // 保存WAV文件（调试用）

// 全局变量声明
extern HTTPClient http_client;

#endif