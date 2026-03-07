#include "qwen.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include "FS.h"
#include "SD.h"
#include "mbedtls/base64.h"
#include "esp_camera.h"

// 全局变量定义
HTTPClient qwen_http_client;

// 流式传输配置常量
const size_t STREAM_BUFFER_SIZE = 8192;  // 8KB流式缓冲区
const int CONNECT_TIMEOUT = 5000;        // 5秒连接超时
const int SEND_TIMEOUT = 15000;          // 15秒发送超时
const int RECV_TIMEOUT = 20000;          // 20秒接收超时

// 流式传输开关（true=使用流式传输，false=使用原有HTTPClient方式）
bool use_stream_transfer = true;

// QWEN API初始化函数
void qwen_init() {
  Serial.println("🤖 QWEN API初始化...");

  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接，无法初始化QWEN API");
    return;
  }

  Serial.println("✅ QWEN API初始化完成");
}

// URL解析辅助函数
bool parse_qwen_url(String& host, String& path, int& port) {
  // 解析 "https://dashscope.aliyuncs.com/compatible-mode/v1"
  String url = QWEN_API_URL;
  if (!url.startsWith("https://")) {
    Serial.println("❌ URL格式错误：不是HTTPS协议");
    return false;
  }

  url = url.substring(8); // 移除 "https://"
  int pathIndex = url.indexOf('/');
  if (pathIndex == -1) {
    host = url;
    path = "/";
  } else {
    host = url.substring(0, pathIndex);
    path = url.substring(pathIndex);
  }
  port = 443; // HTTPS默认端口

  Serial.printf("🔗 解析URL: host=%s, path=%s, port=%d\n", host.c_str(), path.c_str(), port);
  return true;
}

// HTTP请求头构建函数
String buildHttpHeaders(const String& host, const String& path, size_t contentLength) {
  String headers = "POST " + path + " HTTP/1.1\r\n";
  headers += "Host: " + host + "\r\n";
  headers += "Content-Type: application/json\r\n";
  headers += "Authorization: Bearer " + String(QWEN_API_KEY) + "\r\n";
  headers += "Accept: application/json\r\n";
  headers += "Content-Length: " + String(contentLength) + "\r\n";
  headers += "Connection: close\r\n";
  headers += "\r\n";

  Serial.printf("📤 HTTP请求头构建完成，Content-Length: %d\n", contentLength);
  return headers;
}

// 流式数据传输函数
bool streamFileToClient(WiFiClientSecure& client, File& jsonFile, size_t fileSize) {
  uint8_t buffer[STREAM_BUFFER_SIZE];
  size_t totalSent = 0;
  unsigned long startTime = millis();

  Serial.printf("🚀 开始流式传输，文件大小: %d 字节\n", fileSize);

  while (jsonFile.available() && totalSent < fileSize) {
    size_t bytesToRead = min((size_t)STREAM_BUFFER_SIZE, fileSize - totalSent);
    size_t bytesRead = jsonFile.readBytes((char*)buffer, bytesToRead);

    if (bytesRead == 0) {
      Serial.println("⚠️ 文件读取结束或出错");
      break;
    }

    size_t bytesSent = client.write(buffer, bytesRead);
    if (bytesSent != bytesRead) {
      Serial.printf("❌ 发送数据失败: 期望%d，实际%d\n", bytesRead, bytesSent);
      return false;
    }

    totalSent += bytesSent;

    // 进度监控 - 每32KB显示进度
    if (totalSent % (32 * 1024) == 0 || totalSent == fileSize) {
      unsigned long elapsed = millis() - startTime;
      float speed = elapsed > 0 ? (float)totalSent / elapsed : 0; // KB/s
      Serial.printf("📊 传输进度: %.1f%% (%d/%d字节, 速度: %.1f KB/s)\n",
                    (float)totalSent / fileSize * 100.0, totalSent, fileSize, speed);
    }
  }

  unsigned long totalTime = millis() - startTime;
  float avgSpeed = totalTime > 0 ? (float)totalSent / totalTime : 0;
  Serial.printf("✅ 流式传输完成: %d字节，耗时%dms，平均速度%.1f KB/s\n",
                totalSent, totalTime, avgSpeed);

  return totalSent == fileSize;
}

// 图片转Base64编码函数 - 优化版本
String encode_image_to_base64(const char* imagePath) {
  // 打开图片文件
  File imageFile = SD.open(imagePath);
  if (!imageFile) {
    Serial.printf("❌ 无法打开图片文件: %s\n", imagePath);
    return "";
  }

  // 获取文件大小
  size_t fileSize = imageFile.size();

  // 检查文件大小限制（QWEN API建议图片不超过20MB）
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

  // 创建String对象并释放缓冲区
  String base64String = String(base64_buffer);
  free(base64_buffer);

  return base64String;
}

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
    if (c == 0) {
      Serial.printf("❌ JSON无效字符: 0x%02X 位置: %d\n", c, i);
      return false;
    }
  }
  return true;
}

// 使用字符串拼接方式构建QWEN JSON请求 - 节省内存
String create_json_by_string_concat(const String& base64Image, const String& question) {
  // 转义JSON字符串中的特殊字符
  String escapedQuestion = question;
  escapedQuestion.replace("\\", "\\\\");  // 转义反斜杠
  escapedQuestion.replace("\"", "\\\"");    // 转义双引号
  escapedQuestion.replace("\n", "\\n");      // 转义换行符
  escapedQuestion.replace("\r", "\\r");      // 转义回车符

  // 构建QWEN兼容模式的JSON字符串（类似OpenAI格式）
  String jsonStr = "{";
  jsonStr += "\"model\":\"" + String(QWEN_MODEL) + "\",";
  jsonStr += "\"messages\":[";

  // 添加用户消息
  jsonStr += "{\"role\":\"user\",\"content\":[";

  // 添加文本内容
  jsonStr += "{\"type\":\"text\",\"text\":\"" + escapedQuestion + "\"},";

  // 添加图片内容
  jsonStr += "{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/jpeg;base64,";

  // 预分配内存避免频繁重新分配
  size_t finalLength = jsonStr.length() + base64Image.length() + 100;
  jsonStr.reserve(finalLength);

  // 添加Base64图片数据
  jsonStr += base64Image;
  jsonStr += "\"}}]}],";

  // 添加参数
  jsonStr += "\"max_tokens\":1000";
  jsonStr += "}";

  return jsonStr;
}

// 构建QWEN API JSON请求
String create_qwen_json_request(const String& base64Image, const String& question) {
  Serial.println("📝 构建QWEN API JSON请求...");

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
  DynamicJsonDocument doc(docSize);

  // 设置基本参数（兼容模式格式）
  doc["model"] = QWEN_MODEL;

  // 创建messages数组
  JsonArray messages = doc.createNestedArray("messages");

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

  // 设置max_tokens参数
  doc["max_tokens"] = 1000;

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

// 发送QWEN API请求 - 优化版本
String send_qwen_request(const String& jsonPayload) {
  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    return "WiFi未连接";
  }

  // 初始化HTTP客户端
  qwen_http_client.setTimeout(25000);  // 25秒超时

  if (!qwen_http_client.begin(QWEN_API_URL)) {
    return "HTTP初始化失败";
  }

  // 设置请求头
  qwen_http_client.addHeader("Content-Type", "application/json");
  qwen_http_client.addHeader("Authorization", "Bearer " + String(QWEN_API_KEY));
  qwen_http_client.addHeader("Accept", "application/json");

  // 发送POST请求
  int httpCode = qwen_http_client.POST(jsonPayload);

  String result = "分析失败";

  if (httpCode == HTTP_CODE_OK || httpCode == 200) {
    String response = qwen_http_client.getString();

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
      // 提取分析结果 - QWEN兼容模式格式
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
    String errorResponse = qwen_http_client.getString();
    if (errorResponse.length() > 0) {
      Serial.printf("❌ 错误响应: %s\n", errorResponse.c_str());
    }
  }

  qwen_http_client.end();
  Serial.printf("🤖 分析结果: %s\n", result.c_str());

  return result;
}

// 直接将QWEN JSON写入SD卡文件的函数
bool create_json_to_sd_file(const char* imagePath, const String& question, const char* jsonFilePath) {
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
  escapedQuestion.replace("\\", "\\\\");
  escapedQuestion.replace("\"", "\\\"");
  escapedQuestion.replace("\n", "\\n");
  escapedQuestion.replace("\r", "\\r");
  escapedQuestion.replace("\t", "\\t");

  // 移除控制字符
  for (int i = 0; i < escapedQuestion.length(); i++) {
    char c = escapedQuestion.charAt(i);
    if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
      escapedQuestion.remove(i, 1);
      i--;
    }
  }

  // 写入QWEN兼容模式的JSON前缀
  jsonFile.print("{");
  jsonFile.print("\"model\":\"" + String(QWEN_MODEL) + "\",");
  jsonFile.print("\"messages\":[");
  jsonFile.print("{\"role\":\"user\",");
  jsonFile.print("\"content\":[{\"type\":\"text\",\"text\":\"" + escapedQuestion + "\"},");
  jsonFile.print("{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/jpeg;base64,");

  // 分块读取图片并直接编码写入JSON文件
  const size_t CHUNK_SIZE = 12288; // 12KB块
  const size_t BASE64_BUFFER_SIZE = 20480; // 20KB Base64缓冲区

  uint8_t* buffer = (uint8_t*)malloc(CHUNK_SIZE);
  unsigned char* base64_buffer = (unsigned char*)malloc(BASE64_BUFFER_SIZE);

  if (!buffer || !base64_buffer) {
    Serial.println("❌ 内存分配失败");
    if (buffer) free(buffer);
    if (base64_buffer) free(base64_buffer);
    imageFile.close();
    jsonFile.close();
    return false;
  }

  size_t totalBytesRead = 0;
  unsigned long startTime = millis();

  while (imageFile.available()) {
    size_t bytesRead = imageFile.readBytes((char*)buffer, CHUNK_SIZE);
    if (bytesRead == 0) break;

    totalBytesRead += bytesRead;

    // 计算Base64编码长度
    size_t base64_len = 0;
    mbedtls_base64_encode(NULL, 0, &base64_len, buffer, bytesRead);

    if (base64_len >= BASE64_BUFFER_SIZE) {
      Serial.printf("❌ Base64缓冲区不足: 需要%d，可用%d\n", base64_len, BASE64_BUFFER_SIZE);
      free(buffer);
      free(base64_buffer);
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
    jsonFile.print((char*)base64_buffer);

    // 显示处理进度
    if (totalBytesRead % (100 * 1024) == 0) {
      unsigned long elapsed = millis() - startTime;
      float speed = (float)totalBytesRead / elapsed;
      Serial.printf("处理进度: %.1f%% (速度: %.1f KB/s)\n",
                    (float)totalBytesRead / imageSize * 100.0, speed);
    }
  }

  free(buffer);
  free(base64_buffer);
  imageFile.close();

  unsigned long totalTime = millis() - startTime;
  float avgSpeed = (float)totalBytesRead / totalTime;
  Serial.printf("✅ Base64编码完成，总耗时: %lu ms，平均速度: %.1f KB/s\n", totalTime, avgSpeed);

  // 写入QWEN兼容模式的JSON后缀
  jsonFile.print("\"}}]}],");
  jsonFile.print("\"max_tokens\":1000");
  jsonFile.print("}");

  jsonFile.flush();
  size_t jsonFileSize = jsonFile.size();
  jsonFile.close();

  // 重新获取文件大小
  File checkFile = SD.open(jsonFilePath);
  if (checkFile) {
    jsonFileSize = checkFile.size();
    checkFile.close();
  }

  Serial.printf("✅ JSON文件创建完成: %s (大小: %d 字节)\n", jsonFilePath, jsonFileSize);

  return true;
}

// 从SD卡文件发送QWEN API请求
String send_qwen_request_from_file(const char* jsonFilePath) {
  Serial.println("🌐 从SD卡文件发送QWEN API请求...");
  Serial.printf("📄 JSON文件路径: %s\n", jsonFilePath);

  // 检查WiFi连接状态
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接，尝试重连...");
    WiFi.reconnect();

    int reconnectAttempts = 0;
    while (WiFi.status() != WL_CONNECTED && reconnectAttempts < 20) {
      delay(500);
      reconnectAttempts++;
      Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("❌ WiFi重连失败");
      return "WiFi连接失败";
    } else {
      Serial.println("✅ WiFi重连成功");
    }
  }

  // 显示网络信息
  Serial.printf("📶 WiFi信号强度: %d dBm\n", WiFi.RSSI());
  Serial.printf("🌐 IP地址: %s\n", WiFi.localIP().toString().c_str());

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
  Serial.printf("📄 JSON文件大小: %d 字节\n", fileSize);

  if (fileSize > 500000) {  // 500KB限制，适应图片Base64编码
    Serial.println("❌ JSON文件过大，无法发送");
    jsonFile.close();
    return "文件过大";
  }

  // 初始化HTTP客户端
  qwen_http_client.setTimeout(30000);  // 30秒超时

  if (!qwen_http_client.begin(QWEN_API_URL)) {
    Serial.println("❌ HTTP客户端初始化失败");
    jsonFile.close();
    return "HTTP初始化失败";
  }

  // 设置请求头
  qwen_http_client.addHeader("Content-Type", "application/json");
  qwen_http_client.addHeader("Authorization", "Bearer " + String(QWEN_API_KEY));
  qwen_http_client.addHeader("Accept", "application/json");
  qwen_http_client.addHeader("Content-Length", String(fileSize));

  // 分块读取JSON文件并构建请求体
  String jsonPayload = "";
  jsonPayload.reserve(fileSize + 100);

  const size_t READ_CHUNK_SIZE = 4096;
  char* readBuffer = (char*)malloc(READ_CHUNK_SIZE + 1);
  if (!readBuffer) {
    Serial.println("❌ 读取缓冲区分配失败");
    jsonFile.close();
    qwen_http_client.end();
    return "内存分配失败";
  }

  size_t totalRead = 0;
  unsigned long readStartTime = millis();

  while (jsonFile.available()) {
    size_t bytesRead = jsonFile.readBytes(readBuffer, READ_CHUNK_SIZE);
    if (bytesRead == 0) break;

    readBuffer[bytesRead] = '\0';
    jsonPayload += String(readBuffer);
    totalRead += bytesRead;

    if (totalRead % (50 * 1024) == 0) {
      unsigned long elapsed = millis() - readStartTime;
      float speed = (float)totalRead / elapsed;
      Serial.printf("读取进度: %.1f%% (速度: %.1f KB/s)\n",
                    (float)totalRead / fileSize * 100.0, speed);
    }

    if (ESP.getFreeHeap() < 10000) {
      Serial.println("⚠️ 内存不足，停止读取");
      break;
    }
  }

  free(readBuffer);
  jsonFile.close();

  unsigned long readTotalTime = millis() - readStartTime;
  float readAvgSpeed = (float)totalRead / readTotalTime;
  Serial.printf("✅ JSON文件读取完成，总耗时: %lu ms，平均速度: %.1f KB/s\n", readTotalTime, readAvgSpeed);

  // 发送HTTP POST请求
  int httpResponseCode = qwen_http_client.POST(jsonPayload);

  if (httpResponseCode <= 0) {
    String errorStr = qwen_http_client.errorToString(httpResponseCode);
    Serial.printf("❌ HTTP请求失败 (代码: %d): %s\n", httpResponseCode, errorStr.c_str());
  } else {
    Serial.printf("✅ HTTP请求成功，响应代码: %d\n", httpResponseCode);
  }

  String result = "分析失败";

  if (httpResponseCode > 0) {
    String response = qwen_http_client.getString();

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
        // 提取分析结果 - QWEN兼容模式格式（类似OpenAI）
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
    Serial.printf("❌ HTTP请求失败: %s\n", qwen_http_client.errorToString(httpResponseCode).c_str());
    result = "HTTP请求失败: " + qwen_http_client.errorToString(httpResponseCode);
  }

  qwen_http_client.end();

  // 删除临时JSON文件以节省SD卡空间
  if (SD.remove(jsonFilePath)) {
    Serial.printf("🗑️ 临时JSON文件已删除: %s\n", jsonFilePath);
  }

  return result;
}

// 流式传输版本的QWEN API请求函数
String send_qwen_request_stream(const char* jsonFilePath) {
  Serial.println("🚀 开始流式传输QWEN API请求...");
  unsigned long totalStartTime = millis();

  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return "WiFi连接错误";
  }

  Serial.printf("📡 WiFi信号强度: %d dBm\n", WiFi.RSSI());
  Serial.printf("🌐 本地IP: %s\n", WiFi.localIP().toString().c_str());

  // 检查JSON文件
  if (!SD.exists(jsonFilePath)) {
    Serial.printf("❌ JSON文件不存在: %s\n", jsonFilePath);
    return "JSON文件不存在";
  }

  File jsonFile = SD.open(jsonFilePath, FILE_READ);
  if (!jsonFile) {
    Serial.printf("❌ 无法打开JSON文件: %s\n", jsonFilePath);
    return "无法打开JSON文件";
  }

  size_t fileSize = jsonFile.size();
  Serial.printf("📄 JSON文件大小: %d 字节\n", fileSize);

  if (fileSize == 0) {
    jsonFile.close();
    Serial.println("❌ JSON文件为空");
    return "JSON文件为空";
  }

  if (fileSize > 200 * 1024) {
    jsonFile.close();
    Serial.printf("❌ JSON文件过大: %d字节 (限制200KB)\n", fileSize);
    return "JSON文件过大";
  }

  // 解析API URL
  String host, path;
  int port;
  if (!parse_qwen_url(host, path, port)) {
    jsonFile.close();
    return "URL解析失败";
  }

  // 创建HTTPS客户端
  WiFiClientSecure client;
  client.setInsecure();

  Serial.printf("🔗 连接到 %s:%d\n", host.c_str(), port);
  unsigned long connectStart = millis();

  if (!client.connect(host.c_str(), port)) {
    jsonFile.close();
    Serial.println("❌ HTTPS连接失败");
    return "HTTPS连接失败";
  }

  unsigned long connectTime = millis() - connectStart;
  Serial.printf("✅ HTTPS连接成功，耗时: %dms\n", connectTime);

  client.setTimeout(SEND_TIMEOUT);

  // 构建并发送HTTP请求头
  String headers = buildHttpHeaders(host, path, fileSize);
  unsigned long sendHeaderStart = millis();

  size_t headersSent = client.print(headers);
  if (headersSent != headers.length()) {
    client.stop();
    jsonFile.close();
    Serial.printf("❌ 发送请求头失败: 期望%d，实际%d\n", headers.length(), headersSent);
    return "发送请求头失败";
  }

  unsigned long sendHeaderTime = millis() - sendHeaderStart;
  Serial.printf("📤 请求头发送完成，耗时: %dms\n", sendHeaderTime);

  // 流式传输JSON文件内容
  unsigned long streamStart = millis();
  bool streamSuccess = streamFileToClient(client, jsonFile, fileSize);
  unsigned long streamTime = millis() - streamStart;

  jsonFile.close();

  if (!streamSuccess) {
    client.stop();
    Serial.println("❌ 流式传输失败");
    return "流式传输失败";
  }

  Serial.printf("📤 JSON数据流式传输完成，耗时: %dms\n", streamTime);

  // 接收HTTP响应
  Serial.println("📥 等待服务器响应...");
  unsigned long responseStart = millis();

  // 等待响应数据
  unsigned long timeout = millis() + RECV_TIMEOUT;
  while (!client.available() && millis() < timeout) {
    delay(10);
  }

  if (!client.available()) {
    client.stop();
    Serial.println("❌ 服务器响应超时");
    return "服务器响应超时";
  }

  // 读取HTTP响应
  String response = "";
  String statusLine = client.readStringUntil('\n');
  Serial.printf("📥 HTTP状态行: %s\n", statusLine.c_str());

  // 跳过响应头
  while (client.available()) {
    String line = client.readStringUntil('\n');
    if (line == "\r" || line.length() == 0) break;
  }

  // 读取响应体
  while (client.available()) {
    response += client.readString();
  }

  client.stop();
  unsigned long responseTime = millis() - responseStart;
  unsigned long totalTime = millis() - totalStartTime;

  Serial.printf("📥 响应接收完成，耗时: %dms\n", responseTime);
  Serial.printf("⏱️ 总耗时: %dms (连接:%dms + 请求头:%dms + 传输:%dms + 响应:%dms)\n",
                totalTime, connectTime, sendHeaderTime, streamTime, responseTime);

  // 解析HTTP状态码
  int httpCode = 0;
  if (statusLine.indexOf("HTTP/1.1") >= 0 || statusLine.indexOf("HTTP/1.0") >= 0) {
    int spaceIndex = statusLine.indexOf(' ');
    if (spaceIndex >= 0) {
      httpCode = statusLine.substring(spaceIndex + 1, spaceIndex + 4).toInt();
    }
  }

  Serial.printf("📊 HTTP状态码: %d\n", httpCode);
  Serial.printf("📄 响应长度: %d字节\n", response.length());

  String result = "流式传输请求失败";

  if (httpCode == 200) {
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
      // 提取分析结果 - QWEN兼容模式格式
      else if (responseDoc.containsKey("choices") && responseDoc["choices"].size() > 0) {
        JsonObject choice = responseDoc["choices"][0];
        if (choice.containsKey("message") && choice["message"].containsKey("content")) {
          result = choice["message"]["content"].as<String>();
          Serial.println("✅ 流式传输图片分析成功");
        }
      }
    } else {
      Serial.printf("❌ JSON解析失败: %s\n", error.c_str());
      Serial.printf("❌ 原始响应: %s\n", response.c_str());
      result = "JSON解析失败";
    }
  } else {
    Serial.printf("❌ HTTP错误: %d\n", httpCode);
    Serial.printf("❌ 错误响应: %s\n", response.c_str());
    result = "HTTP错误: " + String(httpCode);
  }

  // 删除临时JSON文件
  if (SD.exists(jsonFilePath)) {
    SD.remove(jsonFilePath);
    Serial.printf("🗑️ 已删除临时JSON文件: %s\n", jsonFilePath);
  }

  return result;
}

// 图片分析主函数（使用SD卡缓存方案）
String qwen_analyze_image(const char* imagePath, const String& question) {
  Serial.println("🤖 开始QWEN图片分析（SD卡缓存方案）...");
  Serial.printf("📷 图片路径: %s\n", imagePath);
  Serial.printf("❓ 用户问题: %s\n", question.c_str());

  // 检查内存状况
  if (ESP.getFreeHeap() < 50000) {
    Serial.println("⚠️ 内存不足，可能影响处理");
  }

  // 生成临时JSON文件名
  char jsonFilePath[64];
  sprintf(jsonFilePath, "/temp_qwen_request_%lu.json", millis());

  // 步骤1: 直接将JSON写入SD卡文件
  if (!create_json_to_sd_file(imagePath, question, jsonFilePath)) {
    Serial.println("❌ JSON文件创建失败");
    return "JSON文件创建失败";
  }

  // 步骤2: 从SD卡文件发送API请求
  String result;
  if (use_stream_transfer) {
    Serial.println("🚀 使用流式传输方式发送请求");
    result = send_qwen_request_stream(jsonFilePath);
  } else {
    Serial.println("📤 使用传统HTTPClient方式发送请求");
    result = send_qwen_request_from_file(jsonFilePath);
  }

  Serial.println("🤖 QWEN图片分析完成");

  return result;
}

// 直接从相机分析图片（跳过SD卡存储）- 节省1-2秒
String qwen_analyze_image_direct(const String& question) {
  Serial.println("🚀 开始QWEN直接图片分析（跳过SD卡）...");
  Serial.printf("❓ 用户问题: %s\n", question.c_str());

  // 检查内存状况
  size_t freeHeap = ESP.getFreeHeap();
  Serial.printf("💾 可用内存: %d 字节\n", freeHeap);

  if (freeHeap < 150000) {
    Serial.println("❌ 内存不足，无法进行直接分析");
    return "内存不足";
  }

  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return "WiFi未连接";
  }

  // 从相机获取图片数据
  Serial.println("📷 从相机获取图片数据...");
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("❌ 获取摄像头帧缓冲区失败");
    return "相机获取失败";
  }

  Serial.printf("📷 图片获取成功，大小: %u 字节\n", fb->len);

  // 检查图片大小限制
  if (fb->len > 20 * 1024 * 1024) {
    Serial.println("❌ 图片文件过大，超过20MB限制");
    esp_camera_fb_return(fb);
    return "图片过大";
  }

  // 直接对图片数据进行Base64编码
  Serial.println("🔄 开始Base64编码...");

  // 计算Base64编码后的长度
  size_t base64_len = 0;
  mbedtls_base64_encode(NULL, 0, &base64_len, fb->buf, fb->len);

  // 分配Base64编码缓冲区
  char* base64_buffer = (char*)malloc(base64_len + 1);
  if (!base64_buffer) {
    Serial.println("❌ Base64缓冲区内存分配失败");
    esp_camera_fb_return(fb);
    return "内存分配失败";
  }

  // 执行Base64编码
  size_t actual_len = 0;
  int ret = mbedtls_base64_encode((unsigned char*)base64_buffer, base64_len, &actual_len, fb->buf, fb->len);

  // 释放相机帧缓冲区
  esp_camera_fb_return(fb);

  if (ret != 0) {
    Serial.printf("❌ Base64编码失败，错误代码: %d\n", ret);
    free(base64_buffer);
    return "Base64编码失败";
  }

  // 添加字符串结束符
  base64_buffer[actual_len] = '\0';
  String base64String = String(base64_buffer);
  free(base64_buffer);

  Serial.printf("✅ Base64编码完成，长度: %d 字节\n", base64String.length());

  // 构建JSON请求
  Serial.println("📝 构建JSON请求...");
  String jsonPayload = create_json_by_string_concat(base64String, question);

  if (jsonPayload.length() == 0) {
    Serial.println("❌ JSON构建失败");
    return "JSON构建失败";
  }

  Serial.printf("📤 JSON请求大小: %d 字节\n", jsonPayload.length());

  // 直接发送API请求
  Serial.println("🌐 发送QWEN API请求...");
  String result = send_qwen_request(jsonPayload);

  Serial.println("🚀 QWEN直接图片分析完成");
  return result;
}