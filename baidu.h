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
#include <ArduinoWebsockets.h>

// WebSocket实时语音识别系统 - 解决6秒延迟问题
// HTTP版本作为稳定备份

// 百度WebSocket API认证信息（需要从控制台获取）
#define BAIDU_WS_URL "ws://vop.baidu.com/realtime_asr"  // 🔑 关键修复：官方demo使用ws://
#define BAIDU_APP_ID "120089733"  // ←需要用户提供真实的AppID  
#define BAIDU_API_KEY "k1qQDHVr9374NCzRxxYQMSWj" // ←需要用户提供真实的APIKey

// WebSocket实时识别类
class BaiduWebSocketASR {
private:
    websockets::WebsocketsClient websocket;
    bool connected;
    String latest_result;
    unsigned long connect_start_time;
    
public:
    BaiduWebSocketASR();
    bool init();
    bool connect_to_baidu();
    bool send_start_frame();
    bool send_audio_frame(uint8_t* audio_data, size_t length);
    bool send_finish_frame();
    String get_latest_result();
    void poll_messages();        // 🔑 主动处理WebSocket消息
    void disconnect();
    bool is_connected();
};

// 双模式API函数
void speechinit();                         // 初始化语音识别系统（HTTP+WebSocket）
String speech_use_websocket_test();       // 🧪 WebSocket协议测试（合成音频）
String speech_use_websocket();            // 🚀 WebSocket实时识别（主要方案）
String speech_use_http();                 // 📡 HTTP识别（备用方案）
String speech_use();                      // 智能选择最佳方案
void save_wav_file(const char* mode);     // 保存WAV文件（调试用）

// 全局变量声明
extern HTTPClient http_client;
extern BaiduWebSocketASR ws_asr;

#endif