#include "doubao.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include "FS.h"
#include "SD.h"
#include "mbedtls/base64.h"

// 全局变量定义
HTTPClient doubao_http_client;

// 豆包API初始化函数
void doubao_init() {
  Serial.println("🤖 豆包API初始化...");
  
  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接，无法初始化豆包API");
    return;
  }
  
  Serial.println("✅ 豆包API初始化完成");
}

// 图片转Base64编码函数
String encode_image_to_base64(const char* imagePath) {
  Serial.printf("📷 开始编码图片: %s\n", imagePath);
  
  // 检查SD卡是否可用
  if (!SD.begin()) {
    Serial.println("❌ SD卡未初始化");
    return "";
  }
  
  // 打开图片文件
  File imageFile = SD.open(imagePath);
  if (!imageFile) {
    Serial.printf("❌ 无法打开图片文件: %s\n", imagePath);
    return "";
  }
  
  // 获取文件大小
  size_t fileSize = imageFile.size();
  // 检查图片文件大小
  
  // 检查文件大小限制（豆包API建议图片不超过20MB）
  if (fileSize > 20 * 1024 * 1024) {
    Serial.println("❌ 图片文件过大，超过20MB限制");
    imageFile.close();
    return "";
  }
  
  // 分配内存读取图片数据
  uint8_t* imageData = (uint8_t*)malloc(fileSize);
  if (!imageData) {
    Serial.println("❌ 内存分配失败");
    imageFile.close();
    return "";
  }
  
  // 读取图片数据
  size_t bytesRead = imageFile.readBytes((char*)imageData, fileSize);
  imageFile.close();
  
  if (bytesRead != fileSize) {
    Serial.printf("❌ 图片读取不完整: %d/%d 字节\n", bytesRead, fileSize);
    free(imageData);
    return "";
  }
  
  Serial.printf("✅ 图片读取完成: %d 字节\n", bytesRead);
  
  // 计算Base64编码后的长度
  size_t base64_len = 0;
  mbedtls_base64_encode(NULL, 0, &base64_len, imageData, fileSize);
  
  // 分配Base64编码缓冲区
  char* base64_buffer = (char*)malloc(base64_len + 1);
  if (!base64_buffer) {
    Serial.println("❌ Base64缓冲区内存分配失败");
    free(imageData);
    return "";
  }
  
  // 执行Base64编码
  size_t actual_len = 0;
  int ret = mbedtls_base64_encode((unsigned char*)base64_buffer, base64_len, &actual_len, imageData, fileSize);
  
  // 释放原始图片数据内存
  free(imageData);
  
  if (ret != 0) {
    Serial.printf("❌ Base64编码失败，错误代码: %d\n", ret);
    free(base64_buffer);
    return "";
  }
  
  // 添加字符串结束符
  base64_buffer[actual_len] = '\0';
  
  // Base64编码完成
  
  // 检查Base64缓冲区是否包含空字符
  for (size_t i = 0; i < actual_len; i++) {
    if (base64_buffer[i] == '\0') {
      Serial.printf("❌ Base64缓冲区在位置 %d 包含空字符\n", i);
      free(base64_buffer);
      return "";
    }
  }
  
  // 创建String对象并释放缓冲区
  String base64String = String(base64_buffer);
  free(base64_buffer);
  
  // 再次检查String对象是否包含空字符
  for (int i = 0; i < base64String.length(); i++) {
    if (base64String.charAt(i) == '\0') {
      Serial.printf("❌ Base64字符串在位置 %d 包含空字符\n", i);
      return "";
    }
  }
  
  return base64String;
}

// 使用字符串拼接方式构建JSON请求 - 节省内存
// 验证Base64字符串是否有效
bool isValidBase64(const String& base64Str) {
  for (int i = 0; i < base64Str.length(); i++) {
    char c = base64Str.charAt(i);
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || 
          (c >= '0' && c <= '9') || c == '+' || c == '/' || c == '=')) {
      Serial.printf("❌ Base64无效字符: '%c' (ASCII: %d) 位置: %d\n", c, (int)c, i);
      return false;
    }
  }
  return true;
}

// 验证JSON字符串是否包含有效字符
bool isValidJsonString(const String& jsonStr) {
  for (int i = 0; i < jsonStr.length(); i++) {
    unsigned char c = jsonStr.charAt(i);
    // 只检查明确的无效字符（空字符）
    // 移除过于严格的UTF-8字符检查，因为中文字符的UTF-8编码范围更广
    if (c == 0) {
      Serial.printf("❌ JSON无效字符: 0x%02X 位置: %d\n", c, i);
      return false;
    }
  }
  return true;
}

String create_json_by_string_concat(const String& base64Image, const String& question) {
  // 验证Base64编码
  if (!isValidBase64(base64Image)) {
    Serial.println("❌ Base64编码包含无效字符");
    return "";
  }
  
  // 转义JSON字符串中的特殊字符
  String escapedQuestion = question;
  escapedQuestion.replace("\\", "\\\\");  // 转义反斜杠
  escapedQuestion.replace("\"", "\\\"");    // 转义双引号
  escapedQuestion.replace("\n", "\\n");      // 转义换行符
  escapedQuestion.replace("\r", "\\r");      // 转义回车符
  escapedQuestion.replace("\t", "\\t");      // 转义制表符
  escapedQuestion.replace("\b", "\\b");      // 转义退格符
  escapedQuestion.replace("\f", "\\f");      // 转义换页符
  
  // 移除或转义其他控制字符
  for (int i = 0; i < escapedQuestion.length(); i++) {
    char c = escapedQuestion.charAt(i);
    if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
      escapedQuestion.remove(i, 1);
      i--;
    }
  }
  
  // 注释掉过于严格的UTF-8字符清理逻辑，保留原始字符串
  // 中文UTF-8字符编码范围较广，不应被过滤
  // String cleanedQuestion = "";
  // for (int i = 0; i < escapedQuestion.length(); i++) {
  //   unsigned char c = escapedQuestion.charAt(i);
  //   // 只保留有效的ASCII字符和基本UTF-8字符
  //   if (c < 128 || (c >= 194 && c <= 244)) {
  //     cleanedQuestion += (char)c;
  //   } else {
  //     Serial.printf("⚠️ 移除无效字符: 0x%02X 位置: %d\n", c, i);
  //   }
  // }
  // escapedQuestion = cleanedQuestion;
  
  // 保留原始转义后的字符串，不进行UTF-8字符过滤
  
  // 构建JSON字符串 - 分段拼接以减少内存峰值
  String jsonStr = "{";
  jsonStr += "\"model\":\"" + String(DOUBAO_MODEL) + "\",";
  jsonStr += "\"max_tokens\":1000,";
  jsonStr += "\"temperature\":0.7,";
  jsonStr += "\"messages\":[";
  
  // 添加系统提示词
  jsonStr += "{\"role\":\"system\",\"content\":\"你是一个盲人智能助手，以盲人的视角清晰的回答他的问题\"},";
  
  // 添加用户消息
  jsonStr += "{\"role\":\"user\",\"content\":[";
  
  // 添加文本内容
  jsonStr += "{\"type\":\"text\",\"text\":\"" + escapedQuestion + "\"},";
  
  // 添加图片内容 - 分段处理避免内存峰值
  jsonStr += "{\"type\":\"image_url\",\"image_url\":{";
  jsonStr += "\"url\":\"data:image/jpeg;base64,";
  
  // 检查内存状况
  if (ESP.getFreeHeap() < 20000) {
    Serial.println("⚠️ 内存不足，可能影响JSON构建");
  }
  
  // 添加Base64图片数据 - 使用reserve预分配内存避免频繁重新分配
  size_t finalLength = jsonStr.length() + base64Image.length() + 50; // 50为后缀长度
  jsonStr.reserve(finalLength);
  
  // 分批添加Base64数据，避免一次性拼接过大字符串
  const int chunkSize = 8192; // 8KB块大小
  for (int i = 0; i < base64Image.length(); i += chunkSize) {
    int endPos = min(i + chunkSize, (int)base64Image.length());
    String chunk = base64Image.substring(i, endPos);
    jsonStr += chunk;
    
    // 检查是否引入了空字符
    for (int j = jsonStr.length() - chunk.length(); j < jsonStr.length(); j++) {
      if (jsonStr.charAt(j) == '\0') {
        Serial.printf("❌ JSON拼接在位置 %d 引入空字符\n", j);
        return "";
      }
    }
  }
  
  jsonStr += "\",\"detail\":\"high\"}}]}}";
  
  // 验证JSON字符串有效性
  if (!isValidJsonString(jsonStr)) {
    Serial.println("❌ JSON包含无效字符，构建失败");
    return "";
  }
  
  // 检查JSON是否过大
  if (jsonStr.length() > 200000) {  // 如果JSON超过200KB
    Serial.println("⚠️ JSON过大，可能导致发送失败");
  }
  
  return jsonStr;
}

// 构建豆包API JSON请求 - 使用流式处理避免内存溢出
String create_doubao_json_request(const String& base64Image, const String& question) {
  Serial.println("📝 构建豆包API JSON请求...");
  
  // 检查Base64图片数据是否有效
  if (base64Image.length() == 0) {
    Serial.println("❌ Base64图片数据为空");
    return "";
  }
  
  // 检查内存状况
  if (ESP.getFreeHeap() < 20000) {
    Serial.println("⚠️ 内存不足，可能影响JSON构建");
  }
  
  // 检查内存是否足够，如果不够则使用字符串拼接方式
  size_t requiredMemory = base64Image.length() + 2048;  // 估算所需内存
  size_t availableMemory = ESP.getFreeHeap();
  
  if (requiredMemory > availableMemory * 0.8) {  // 如果需要超过80%可用内存
    Serial.println("⚠️ 内存不足，使用字符串拼接方式构建JSON");
    return create_json_by_string_concat(base64Image, question);
  }
  
  // 使用较小的JSON文档内存分配
  size_t docSize = min((size_t)32768, availableMemory / 3);  // 限制最大32KB或可用内存的1/3
  // 分配JSON文档内存
  DynamicJsonDocument doc(docSize);
  
  // 设置基本参数
  doc["model"] = DOUBAO_MODEL;
  doc["max_tokens"] = 1000;
  doc["temperature"] = 0.7;
  
  // 创建messages数组
  JsonArray messages = doc.createNestedArray("messages");
  
  // 添加系统提示词
  JsonObject systemMessage = messages.createNestedObject();
  systemMessage["role"] = "system";
  systemMessage["content"] = "你是一个盲人智能助手，查看图片后以盲人的视角清晰的回答他的问题";
  
  // 创建用户消息
  JsonObject userMessage = messages.createNestedObject();
  userMessage["role"] = "user";
  
  // 创建content数组
  JsonArray content = userMessage.createNestedArray("content");
  
  // 添加文本内容
  JsonObject textContent = content.createNestedObject();
  textContent["type"] = "text";
  textContent["text"] = question;
  
  // 添加图片内容
  JsonObject imageContent = content.createNestedObject();
  imageContent["type"] = "image_url";
  
  JsonObject imageUrl = imageContent.createNestedObject("image_url");
  String imageDataUrl = "data:image/jpeg;base64," + base64Image;
  imageUrl["url"] = imageDataUrl;
  imageUrl["detail"] = "high";  // 高精度分析
  
  // 检查JSON文档是否溢出
  if (doc.overflowed()) {
    Serial.println("❌ JSON文档内存溢出");
    return "";
  }
  
  // 序列化JSON
  String jsonString;
  size_t jsonSize = serializeJson(doc, jsonString);
  
  if (jsonSize == 0) {
    Serial.println("❌ JSON序列化失败");
    return "";
  }
  
  return jsonString;
}

// 发送豆包API请求
String send_doubao_request(const String& jsonPayload) {
  Serial.println("🌐 发送豆包API请求...");
  
  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return "WiFi未连接";
  }
  
  // 初始化HTTP客户端
  doubao_http_client.setTimeout(30000);  // 30秒超时
  
  if (!doubao_http_client.begin(DOUBAO_API_URL)) {
    Serial.println("❌ HTTP客户端初始化失败");
    return "HTTP初始化失败";
  }
  
  // 设置请求头
  doubao_http_client.addHeader("Content-Type", "application/json");
  doubao_http_client.addHeader("Authorization", "Bearer " + String(DOUBAO_API_KEY));
  doubao_http_client.addHeader("Accept", "application/json");
  
  // 发送JSON数据
  
  // 发送POST请求
  int httpCode = doubao_http_client.POST(jsonPayload);
  
  String result = "分析失败";
  
  Serial.printf("📡 HTTP响应代码: %d\n", httpCode);
  
  if (httpCode == HTTP_CODE_OK || httpCode == 200) {
    String response = doubao_http_client.getString();
    // 处理API响应
    
    // 解析JSON响应
    DynamicJsonDocument responseDoc(4096);
    DeserializationError error = deserializeJson(responseDoc, response);
    
    if (!error) {
      // 检查是否有错误
      if (responseDoc.containsKey("error")) {
        String errorMsg = responseDoc["error"]["message"].as<String>();
        Serial.printf("❌ API错误: %s\n", errorMsg.c_str());
        result = "API错误: " + errorMsg;
      }
      // 提取分析结果
      else if (responseDoc.containsKey("choices") && responseDoc["choices"].size() > 0) {
        JsonObject choice = responseDoc["choices"][0];
        if (choice.containsKey("message") && choice["message"].containsKey("content")) {
          result = choice["message"]["content"].as<String>();
          Serial.println("✅ 图片分析成功");
        }
      }
    } else {
      Serial.printf("❌ JSON解析失败: %s\n", error.c_str());
      Serial.printf("❌ 原始响应: %s\n", response.c_str());
    }
  } else {
    Serial.printf("❌ HTTP请求失败，错误代码: %d\n", httpCode);
    String errorResponse = doubao_http_client.getString();
    if (errorResponse.length() > 0) {
      Serial.printf("❌ 错误响应: %s\n", errorResponse.c_str());
    }
  }
  
  doubao_http_client.end();
  Serial.printf("🤖 分析结果: %s\n", result.c_str());
  
  return result;
}

// 直接将JSON写入SD卡文件的函数
bool create_json_to_sd_file(const char* imagePath, const String& question, const char* jsonFilePath) {
  // 开始将JSON直接写入SD卡文件
  Serial.printf("📷 图片路径: %s\n", imagePath);
  Serial.printf("📄 JSON文件路径: %s\n", jsonFilePath);
  
  // 检查SD卡是否可用
  if (!SD.begin()) {
    Serial.println("❌ SD卡未初始化");
    return false;
  }
  
  // 打开图片文件检查大小
  File imageFile = SD.open(imagePath);
  if (!imageFile) {
    Serial.printf("❌ 无法打开图片文件: %s\n", imagePath);
    return false;
  }
  
  size_t imageSize = imageFile.size();
  // 检查图片文件大小
  
  // 检查文件大小限制
  if (imageSize > 20 * 1024 * 1024) {
    Serial.println("❌ 图片文件过大，超过20MB限制");
    imageFile.close();
    return false;
  }
  
  // 创建JSON文件
  File jsonFile = SD.open(jsonFilePath, FILE_WRITE);
  if (!jsonFile) {
    Serial.printf("❌ 无法创建JSON文件: %s\n", jsonFilePath);
    imageFile.close();
    return false;
  }
  
  // 转义问题文本
  String escapedQuestion = question;
  escapedQuestion.replace("\\", "\\\\");  // 转义反斜杠
  escapedQuestion.replace("\"", "\\\"");    // 转义双引号
  escapedQuestion.replace("\n", "\\n");      // 转义换行符
  escapedQuestion.replace("\r", "\\r");      // 转义回车符
  escapedQuestion.replace("\t", "\\t");      // 转义制表符
  
  // 移除控制字符
  for (int i = 0; i < escapedQuestion.length(); i++) {
    char c = escapedQuestion.charAt(i);
    if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
      escapedQuestion.remove(i, 1);
      i--;
    }
  }
  
  // 写入JSON前缀
  jsonFile.print("{");
  jsonFile.print("\"model\":\"" + String(DOUBAO_MODEL) + "\",");
  jsonFile.print("\"max_tokens\":1000,");
  jsonFile.print("\"temperature\":0.7,");
  jsonFile.print("\"messages\":[");
  
  // 添加系统提示词
  jsonFile.print("{\"role\":\"system\",\"content\":\"你是一个盲人智能助手，查看图片后以盲人的视角清晰的回答他的问题\"},");
  
  // 添加用户消息
  jsonFile.print("{\"role\":\"user\",");
  jsonFile.print("\"content\":[{\"type\":\"text\",\"text\":\"" + escapedQuestion + "\"},");
  jsonFile.print("{\"type\":\"image_url\",\"image_url\":{");
  jsonFile.print("\"url\":\"data:image/jpeg;base64,");
  
  // JSON前缀写入完成，开始Base64编码
  
  // 分块读取图片并直接编码写入JSON文件
  const size_t CHUNK_SIZE = 3072; // 3KB块，Base64编码后为4KB
  uint8_t* buffer = (uint8_t*)malloc(CHUNK_SIZE);
  if (!buffer) {
    Serial.println("❌ 内存分配失败");
    imageFile.close();
    jsonFile.close();
    return false;
  }
  
  size_t totalBytesRead = 0;
  while (imageFile.available()) {
    size_t bytesRead = imageFile.readBytes((char*)buffer, CHUNK_SIZE);
    if (bytesRead == 0) break;
    
    totalBytesRead += bytesRead;
    
    // 计算Base64编码长度
    size_t base64_len = 0;
    mbedtls_base64_encode(NULL, 0, &base64_len, buffer, bytesRead);
    
    // 分配Base64编码缓冲区
    unsigned char* base64_buffer = (unsigned char*)malloc(base64_len + 1);
    if (!base64_buffer) {
      Serial.println("❌ Base64缓冲区分配失败");
      free(buffer);
      imageFile.close();
      jsonFile.close();
      return false;
    }
    
    // 执行Base64编码
    size_t actual_len = 0;
    int ret = mbedtls_base64_encode(base64_buffer, base64_len, &actual_len, buffer, bytesRead);
    if (ret != 0) {
      Serial.printf("❌ Base64编码失败，错误代码: %d\n", ret);
      free(buffer);
      free(base64_buffer);
      imageFile.close();
      jsonFile.close();
      return false;
    }
    
    base64_buffer[actual_len] = '\0';
    
    // 直接写入Base64数据到JSON文件
    jsonFile.print((char*)base64_buffer);
    
    free(base64_buffer);
    
    // 显示处理进度（每处理较大块时）
    if (totalBytesRead % (50 * CHUNK_SIZE) == 0) {
      Serial.printf("处理进度: %.1f%%\n", 
                    (float)totalBytesRead / imageSize * 100.0);
    }
  }
  
  free(buffer);
  imageFile.close();
  
  // 写入JSON后缀
  jsonFile.print("\",\"detail\":\"high\"}}");
  jsonFile.print("]}");
  jsonFile.print("]}");
  
  // 刷新缓冲区确保数据写入SD卡
  jsonFile.flush();
  size_t jsonFileSize = jsonFile.size();
  jsonFile.close();
  
  // 重新打开文件获取准确的文件大小
  File checkFile = SD.open(jsonFilePath);
  if (checkFile) {
    jsonFileSize = checkFile.size();
    checkFile.close();
  }
  
  Serial.printf("✅ JSON文件创建完成: %s (大小: %d 字节)\n", jsonFilePath, jsonFileSize);
  
  return true;
}

// 从SD卡文件发送豆包API请求
String send_doubao_request_from_file(const char* jsonFilePath) {
  Serial.println("🌐 从SD卡文件发送豆包API请求...");
  Serial.printf("📄 JSON文件路径: %s\n", jsonFilePath);
  
  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return "WiFi未连接";
  }
  
  // 检查JSON文件是否存在
  if (!SD.exists(jsonFilePath)) {
    Serial.printf("❌ JSON文件不存在: %s\n", jsonFilePath);
    return "JSON文件不存在";
  }
  
  File jsonFile = SD.open(jsonFilePath);
  if (!jsonFile) {
    Serial.printf("❌ 无法打开JSON文件: %s\n", jsonFilePath);
    return "无法打开JSON文件";
  }
  
  size_t fileSize = jsonFile.size();
  // 检查JSON文件大小
  
  // 初始化HTTP客户端
  doubao_http_client.setTimeout(30000);  // 30秒超时
  
  if (!doubao_http_client.begin(DOUBAO_API_URL)) {
    Serial.println("❌ HTTP客户端初始化失败");
    jsonFile.close();
    return "HTTP初始化失败";
  }
  
  // 设置请求头
  doubao_http_client.addHeader("Content-Type", "application/json");
  doubao_http_client.addHeader("Authorization", "Bearer " + String(DOUBAO_API_KEY));
  doubao_http_client.addHeader("Accept", "application/json");
  doubao_http_client.addHeader("Content-Length", String(fileSize));
  
  // 开始发送JSON数据
  
  // 分块读取JSON文件并构建请求体
  String jsonPayload = "";
  jsonPayload.reserve(fileSize + 100); // 预分配内存
  
  const size_t READ_CHUNK_SIZE = 1024; // 1KB读取块
  char* readBuffer = (char*)malloc(READ_CHUNK_SIZE + 1);
  if (!readBuffer) {
    Serial.println("❌ 读取缓冲区分配失败");
    jsonFile.close();
    doubao_http_client.end();
    return "内存分配失败";
  }
  
  size_t totalRead = 0;
  while (jsonFile.available()) {
    size_t bytesRead = jsonFile.readBytes(readBuffer, READ_CHUNK_SIZE);
    if (bytesRead == 0) break;
    
    readBuffer[bytesRead] = '\0'; // 确保字符串结束
    jsonPayload += String(readBuffer);
    totalRead += bytesRead;
    
    // 显示读取进度（每读取较大块时）
    if (totalRead % (50 * READ_CHUNK_SIZE) == 0) {
      Serial.printf("读取进度: %.1f%%\n", 
                    (float)totalRead / fileSize * 100.0);
    }
    
    // 检查内存使用情况
    if (ESP.getFreeHeap() < 10000) {
      Serial.println("⚠️ 内存不足，停止读取");
      break;
    }
  }
  
  free(readBuffer);
  jsonFile.close();
  
  // JSON数据读取完成
  
  // 发送HTTP POST请求
  // 发送HTTP POST请求
  int httpResponseCode = doubao_http_client.POST(jsonPayload);
  
  String result = "分析失败";
  
  if (httpResponseCode > 0) {
    String response = doubao_http_client.getString();
    
    if (httpResponseCode == 200) {
      // 解析JSON响应
      DynamicJsonDocument responseDoc(4096);
      DeserializationError error = deserializeJson(responseDoc, response);
      
      if (!error) {
        // 检查是否有错误
        if (responseDoc.containsKey("error")) {
          String errorMsg = responseDoc["error"]["message"].as<String>();
          Serial.printf("❌ API错误: %s\n", errorMsg.c_str());
          result = "API错误: " + errorMsg;
        }
        // 提取分析结果
        else if (responseDoc.containsKey("choices") && responseDoc["choices"].size() > 0) {
          JsonObject choice = responseDoc["choices"][0];
          if (choice.containsKey("message") && choice["message"].containsKey("content")) {
            result = choice["message"]["content"].as<String>();
            Serial.println("✅ 图片分析成功");
          }
        }
      } else {
        Serial.printf("❌ JSON解析失败: %s\n", error.c_str());
        Serial.printf("❌ 原始响应: %s\n", response.c_str());
      }
    } else {
      Serial.printf("❌ HTTP错误: %d\n", httpResponseCode);
      Serial.printf("❌ 错误响应: %s\n", response.c_str());
      result = "HTTP错误: " + String(httpResponseCode);
    }
  } else {
    Serial.printf("❌ HTTP请求失败: %s\n", doubao_http_client.errorToString(httpResponseCode).c_str());
    result = "HTTP请求失败: " + doubao_http_client.errorToString(httpResponseCode);
  }
  
  doubao_http_client.end();
  
  // 删除临时JSON文件以节省SD卡空间
  if (SD.remove(jsonFilePath)) {
    Serial.printf("🗑️ 临时JSON文件已删除: %s\n", jsonFilePath);
  }
  
  return result;
}

// 图片分析主函数（使用SD卡缓存方案）
String doubao_analyze_image(const char* imagePath, const String& question) {
  Serial.println("🤖 开始豆包图片分析（SD卡缓存方案）...");
  Serial.printf("📷 图片路径: %s\n", imagePath);
  Serial.printf("❓ 用户问题: %s\n", question.c_str());
  
  // 检查内存状况
  if (ESP.getFreeHeap() < 50000) {
    Serial.println("⚠️ 内存不足，可能影响处理");
  }
  
  // 生成临时JSON文件名
  char jsonFilePath[64];
  sprintf(jsonFilePath, "/temp_request_%lu.json", millis());
  
  // 步骤1: 直接将JSON写入SD卡文件
  if (!create_json_to_sd_file(imagePath, question, jsonFilePath)) {
    Serial.println("❌ JSON文件创建失败");
    return "JSON文件创建失败";
  }
  
  // JSON文件创建完成
  
  // 步骤2: 从SD卡文件发送API请求
  String result = send_doubao_request_from_file(jsonFilePath);
  
  // 请求处理完成
  Serial.println("🤖 豆包图片分析完成");
  
  return result;
}