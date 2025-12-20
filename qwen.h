#ifndef QWEN_H
#define QWEN_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "FS.h"
#include "SD.h"
#include "mbedtls/base64.h"

// QWEN API配置
#define QWEN_API_URL "https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions"
#define QWEN_API_KEY "sk-79361818913547559c64bc9804fb39d9"  // 需要替换为实际的API密钥
#define QWEN_MODEL "qwen-vl-max-latest"  // QWEN视觉理解模型

// 函数声明
void qwen_init();                                    // QWEN API初始化
String qwen_analyze_image(const char* imagePath, const String& question);  // 图片分析函数
String qwen_analyze_image_direct(const String& question);  // 直接从相机分析图片（跳过SD卡存储）
String encode_image_to_base64(const char* imagePath);  // 图片转Base64编码
bool isValidBase64(const String& base64Str);  // 验证Base64编码有效性
bool isValidJsonString(const String& jsonStr);  // 验证JSON字符串有效性
String create_qwen_json_request(const String& base64Image, const String& question);  // 构建JSON请求
String create_json_by_string_concat(const String& base64Image, const String& question);  // 字符串拼接方式构建JSON
bool create_json_to_sd_file(const char* imagePath, const String& question, const char* jsonFilePath);  // 直接将JSON写入SD卡文件
String send_qwen_request(const String& jsonPayload);  // 发送QWEN API请求
String send_qwen_request_from_file(const char* jsonFilePath);  // 从SD卡文件发送QWEN API请求
String send_qwen_request_stream(const char* jsonFilePath);  // 流式传输版本发送QWEN API请求

// 全局变量声明
extern HTTPClient qwen_http_client;
extern bool use_stream_transfer;  // 流式传输开关

#endif