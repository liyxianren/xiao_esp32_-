#ifndef BAIDU_H
#define BAIDU_H

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoWebsockets.h>
#include <ArduinoJson.h>
#include "driver/i2s.h"

// WebSocket实时语音识别架构
using namespace websockets;

// 音频流式缓冲区结构（消除160KB静态数组）
typedef struct {
  uint16_t buffer[2560];    // 160ms音频缓冲区 = 5120字节 = 2560样本
  size_t write_pos;         // 写入位置
  size_t samples_count;     // 当前样本数
  bool ready_to_send;       // 是否准备发送
  unsigned long last_send;  // 上次发送时间
} audio_stream_t;

// WebSocket连接状态
typedef enum {
  WS_DISCONNECTED = 0,
  WS_CONNECTING,
  WS_CONNECTED,
  WS_STREAMING,
  WS_FINISHED,
  WS_ERROR
} ws_state_t;

// 识别结果类型
typedef enum {
  RESULT_NONE = 0,
  RESULT_MID_TEXT,     // 临时结果
  RESULT_FIN_TEXT,     // 最终结果
  RESULT_ERROR         // 错误
} result_type_t;

// 识别结果结构
typedef struct {
  result_type_t type;
  String text;
  int start_time;
  int end_time;
  int err_no;
  String err_msg;
} recognition_result_t;

// 新的简化API（消除所有重复函数）
class BaiduStreamASR {
private:
  WebsocketsClient websocket;
  audio_stream_t audio_stream;
  ws_state_t current_state;
  String latest_result;
  recognition_result_t last_result;
  
  // WebSocket回调函数
  void onConnectionOpened();
  void onMessageReceived(WebsocketsMessage message);
  void onConnectionClosed(WebsocketsClose_Code code, const char* reason);
  
  // 内部实现
  bool sendStartFrame();
  bool sendAudioFrame();
  bool sendFinishFrame();
  void parseRecognitionResult(const String& json_str);

public:
  // 构造函数
  BaiduStreamASR();
  
  // 核心API（单一职责）
  bool init();                                    // 初始化I2S和WebSocket
  bool connect();                                 // 连接百度WebSocket
  bool startRecording();                          // 开始实时录音识别
  bool processAudioStream();                      // 处理音频流（在loop中调用）
  String getLatestResult();                       // 获取最新识别结果
  recognition_result_t getDetailedResult();       // 获取详细结果
  bool stopRecording();                           // 停止录音
  void cleanup();                                 // 清理资源
  
  // 状态查询
  ws_state_t getState() { return current_state; }
  bool isConnected() { return current_state >= WS_CONNECTED; }
  bool isRecording() { return current_state == WS_STREAMING; }
  
  // 调试功能
  void enableDebug(bool enable);
  size_t getMemoryUsage();                        // 获取内存使用情况
};

// 全局实例（向后兼容）
extern BaiduStreamASR baidu_asr;

// 向后兼容函数（简化版）
void speechinit();                    // 初始化语音识别
String speech_use();                  // 启动语音识别并获取结果
void save_wav_file(const char* mode); // 保存WAV文件（调试用）

#endif