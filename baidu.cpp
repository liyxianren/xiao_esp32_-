#include "baidu.h"
#include <Arduino.h>
#include "base64.h"
#include "cJSON.h"
#include <I2S.h>
#include <ArduinoJson.h>

// 全局变量定义
const int buttonPin = 1;
// LED引脚已移除，避免硬件冲突
HTTPClient http_client;
#define data_len 16000
uint16_t adc_data[data_len];
uint8_t adc_start_flag = 0;
uint8_t adc_complete_flag = 0;
char data_json[45000];

// 语音初始化函数
void speechinit() {
  Serial.println("🎤 语音系统初始化...");
  
  // 初始化I2S
  I2S.setAllPins(-1, 42, 41, -1, -1);
  if (!I2S.begin(PDM_MONO_MODE, 16000, 16)) {
    I2S.end();
    delay(100);
    if (!I2S.begin(ADC_DAC_MODE, 16000, 16)) {
      I2S.end();
      delay(100);
      I2S.setAllPins(14, 42, 41, -1, 15);
      if (!I2S.begin(I2S_PHILIPS_MODE, 16000, 16)) {
        Serial.println("❌ I2S初始化失败");
        while (1);
      }
    }
  }
  Serial.println("✅ 语音系统初始化完成");
}

// 语音识别函数  
String speech_use() {
  Serial.println("🎤 开始录音...");
  
  // 重置标志
  adc_start_flag = 1;
  adc_complete_flag = 0;
  
  // 音频数据采集
  for (int i = 0; i < data_len; i++) {
    while (!I2S.available()) {
      delayMicroseconds(10);
    }
    adc_data[i] = I2S.read();
  }
  
  // 标记采集完成
  adc_start_flag = 0;
  adc_complete_flag = 1;
  Serial.println("🎤 录音完成，开始识别...");
  
  // Base64编码
  String base64Data = base64::encode((uint8_t*)adc_data, data_len * 2);
  
  // 构建JSON请求
  sprintf(data_json, 
    "{"
    "\"format\":\"pcm\","
    "\"rate\":16000,"
    "\"channel\":1,"
    "\"cuid\":\"ESP32\","
    "\"token\":\"24.6c5e1ff107f0e8bcf8fcd62e79b4a6a8.2592000.1633104000.282335-25000000\","
    "\"speech\":\"%s\","
    "\"len\":%d"
    "}",
    base64Data.c_str(), 
    base64Data.length()
  );
  
  // 发送HTTP请求
  http_client.begin("http://vop.baidu.com/server_api");
  http_client.addHeader("Content-Type", "application/json");
  
  int httpCode = http_client.POST(data_json);
  String result = "识别失败";
  
  if (httpCode == 200) {
    String response = http_client.getString();
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, response);
    
    if (!error && doc.containsKey("result")) {
      JsonArray resultArray = doc["result"];
      if (resultArray.size() > 0) {
        result = resultArray[0].as<String>();
      }
    }
  }
  
  http_client.end();
  Serial.printf("🗣️ 识别结果: %s\n", result.c_str());
  return result;
}