#ifndef DOUBAO_H
#define DOUBAO_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "FS.h"
#include "SD.h"
#include "mbedtls/base64.h"

// 豆包API配置
#define DOUBAO_API_URL "https://ark.cn-beijing.volces.com/api/v3/chat/completions"
#define DOUBAO_API_KEY "a7ce8af1-5b59-467b-984e-4d0934976e80"  // 需要替换为实际的API密钥
#define DOUBAO_MODEL "doubao-1-5-vision-pro-32k-250115"  // 豆包视觉理解模型

// 函数声明
void doubao_init();                                    // 豆包API初始化
String doubao_analyze_image(const char* imagePath, const String& question);  // 图片分析函数
String encode_image_to_base64(const char* imagePath);  // 图片转Base64编码
bool isValidBase64(const String& base64Str);  // 验证Base64编码有效性
bool isValidJsonString(const String& jsonStr);  // 验证JSON字符串有效性
String create_doubao_json_request(const String& base64Image, const String& question);  // 构建JSON请求
String create_json_by_string_concat(const String& base64Image, const String& question);  // 字符串拼接方式构建JSON
bool create_json_to_sd_file(const char* imagePath, const String& question, const char* jsonFilePath);  // 直接将JSON写入SD卡文件
String send_doubao_request(const String& jsonPayload);  // 发送豆包API请求
String send_doubao_request_from_file(const char* jsonFilePath);  // 从SD卡文件发送豆包API请求
String send_doubao_request_stream(const char* jsonFilePath);  // 流式传输版本发送豆包API请求

// 全局变量声明
extern HTTPClient doubao_http_client;
extern bool use_stream_transfer;  // 流式传输开关

#endif