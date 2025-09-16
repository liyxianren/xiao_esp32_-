#include "baidu.h"

// 百度WebSocket实时语音识别配置
#define BAIDU_WS_URL "wss://vop.baidu.com/realtime_asr"
#define BAIDU_APP_ID 10598517  // 替换为你的AppID
#define BAIDU_API_KEY "UA4oPSxxxxkGOuFbb6"  // 替换为你的API Key
#define BAIDU_DEV_PID 15372   // 中文普通话加强标点
#define BAIDU_CUID "ESP32_XIAO_SENSE"

// I2S音频配置（优化后的参数）
#define I2S_PORT I2S_NUM_0
#define SAMPLE_RATE 16000
#define SAMPLE_BITS 16
#define AUDIO_FRAME_SIZE 2560     // 160ms = 2560样本 = 5120字节
#define FRAME_DURATION_MS 160     // 百度推荐的帧间隔

// DMA缓冲区配置（小而高效）
#define I2S_DMA_BUF_COUNT 2
#define I2S_DMA_BUF_LEN 512

// 全局实例
BaiduStreamASR baidu_asr;
static bool debug_enabled = false;

//=============================================================================
// BaiduStreamASR类实现
//=============================================================================

BaiduStreamASR::BaiduStreamASR() {
  current_state = WS_DISCONNECTED;
  memset(&audio_stream, 0, sizeof(audio_stream));
  memset(&last_result, 0, sizeof(last_result));
  latest_result = "";
}

bool BaiduStreamASR::init() {
  Serial.println("🎤 初始化WebSocket流式语音识别系统...");
  
  // I2S配置（针对XIAO ESP32S3 Sense优化）
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = I2S_DMA_BUF_COUNT,
    .dma_buf_len = I2S_DMA_BUF_LEN,
    .use_apll = true,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };
  
  // I2S引脚配置（XIAO ESP32S3 Sense）
  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_PIN_NO_CHANGE,
    .ws_io_num = 42,                // 时钟引脚
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = 41               // 数据引脚
  };
  
  // 安装I2S驱动
  esp_err_t result = i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  if (result != ESP_OK) {
    Serial.printf("❌ I2S驱动安装失败: %d\n", result);
    return false;
  }
  
  // 设置引脚
  result = i2s_set_pin(I2S_PORT, &pin_config);
  if (result != ESP_OK) {
    Serial.printf("❌ I2S引脚设置失败: %d\n", result);
    return false;
  }
  
  // 清空DMA缓冲区
  i2s_zero_dma_buffer(I2S_PORT);
  
  // 初始化音频流缓冲区
  memset(&audio_stream, 0, sizeof(audio_stream));
  
  Serial.printf("✅ I2S初始化完成 - 内存使用: %d bytes\n", sizeof(audio_stream));
  Serial.printf("📊 可用内存: %d bytes (节省了 %d bytes)\n", 
                ESP.getFreeHeap(), 160000 - sizeof(audio_stream));
  
  return true;
}

bool BaiduStreamASR::connect() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return false;
  }
  
  // 生成唯一的会话ID
  String session_id = String(WiFi.macAddress()) + "-" + String(millis());
  session_id.replace(":", "");
  
  String ws_url = String(BAIDU_WS_URL) + "?sn=" + session_id;
  
  Serial.printf("🌐 连接WebSocket: %s\n", ws_url.c_str());
  current_state = WS_CONNECTING;
  
  // 设置WebSocket回调
  websocket.onMessage([this](WebsocketsMessage message) {
    this->onMessageReceived(message);
  });
  
  websocket.onEvent([this](WebsocketsEvent event, String data) {
    if (event == WebsocketsEvent::ConnectionOpened) {
      this->onConnectionOpened();
    } else if (event == WebsocketsEvent::ConnectionClosed) {
      this->onConnectionClosed(WebsocketsClose_Code::NormalClosure, data.c_str());
    }
  });
  
  // 连接WebSocket
  bool connected = websocket.connect(ws_url);
  if (!connected) {
    Serial.println("❌ WebSocket连接失败");
    current_state = WS_ERROR;
    return false;
  }
  
  return true;
}

void BaiduStreamASR::onConnectionOpened() {
  Serial.println("✅ WebSocket连接成功");
  current_state = WS_CONNECTED;
  
  // 立即发送START帧
  if (sendStartFrame()) {
    Serial.println("📤 START帧发送成功");
  } else {
    Serial.println("❌ START帧发送失败");
    current_state = WS_ERROR;
  }
}

bool BaiduStreamASR::sendStartFrame() {
  // 构建START帧JSON
  DynamicJsonDocument start_frame(512);
  start_frame["type"] = "START";
  
  JsonObject data = start_frame.createNestedObject("data");
  data["appid"] = BAIDU_APP_ID;
  data["appkey"] = BAIDU_API_KEY;
  data["dev_pid"] = BAIDU_DEV_PID;
  data["cuid"] = BAIDU_CUID;
  data["format"] = "pcm";
  data["sample"] = SAMPLE_RATE;
  
  String json_str;
  serializeJson(start_frame, json_str);
  
  if (debug_enabled) {
    Serial.printf("📤 发送START帧: %s\n", json_str.c_str());
  }
  
  return websocket.send(json_str);
}

bool BaiduStreamASR::startRecording() {
  if (current_state != WS_CONNECTED) {
    Serial.println("❌ WebSocket未连接，无法开始录音");
    return false;
  }
  
  Serial.println("🎤 开始实时录音识别...");
  current_state = WS_STREAMING;
  
  // 重置音频缓冲区
  memset(&audio_stream, 0, sizeof(audio_stream));
  audio_stream.last_send = millis();
  
  return true;
}

bool BaiduStreamASR::processAudioStream() {
  if (current_state != WS_STREAMING) {
    return false;
  }
  
  // 检查WebSocket连接
  if (!websocket.available()) {
    Serial.println("❌ WebSocket连接丢失");
    current_state = WS_ERROR;
    return false;
  }
  
  // 处理WebSocket消息
  websocket.poll();
  
  // 采集音频数据
  size_t bytes_to_read = (AUDIO_FRAME_SIZE - audio_stream.samples_count) * sizeof(uint16_t);
  if (bytes_to_read > 0) {
    size_t bytes_read = 0;
    esp_err_t result = i2s_read(I2S_PORT, 
                               &audio_stream.buffer[audio_stream.samples_count],
                               bytes_to_read,
                               &bytes_read,
                               10);  // 10ms超时
    
    if (result == ESP_OK && bytes_read > 0) {
      size_t new_samples = bytes_read / sizeof(uint16_t);
      audio_stream.samples_count += new_samples;
      
      if (debug_enabled && (audio_stream.samples_count % 1000 == 0)) {
        Serial.printf("🎵 已采集 %d 样本\n", audio_stream.samples_count);
      }
    }
  }
  
  // 检查是否需要发送音频帧
  unsigned long now = millis();
  if (audio_stream.samples_count >= AUDIO_FRAME_SIZE || 
      (now - audio_stream.last_send) >= FRAME_DURATION_MS) {
    
    if (sendAudioFrame()) {
      audio_stream.last_send = now;
    } else {
      Serial.println("❌ 音频帧发送失败");
      current_state = WS_ERROR;
      return false;
    }
  }
  
  return true;
}

bool BaiduStreamASR::sendAudioFrame() {
  if (audio_stream.samples_count == 0) {
    return true; // 没有数据，不发送
  }
  
  // 发送二进制音频数据
  size_t bytes_to_send = audio_stream.samples_count * sizeof(uint16_t);
  bool sent = websocket.sendBinary((char*)audio_stream.buffer, bytes_to_send);
  
  if (sent) {
    if (debug_enabled) {
      Serial.printf("📤 发送音频帧: %d 字节 (%d 样本)\n", 
                    bytes_to_send, audio_stream.samples_count);
    }
    
    // 重置缓冲区
    memset(&audio_stream.buffer, 0, sizeof(audio_stream.buffer));
    audio_stream.samples_count = 0;
  }
  
  return sent;
}

void BaiduStreamASR::onMessageReceived(WebsocketsMessage message) {
  if (message.isText()) {
    String json_str = message.data();
    
    if (debug_enabled) {
      Serial.printf("📥 收到消息: %s\n", json_str.c_str());
    }
    
    parseRecognitionResult(json_str);
  }
}

void BaiduStreamASR::parseRecognitionResult(const String& json_str) {
  DynamicJsonDocument doc(1024);
  DeserializationError error = deserializeJson(doc, json_str);
  
  if (error) {
    Serial.printf("❌ JSON解析失败: %s\n", error.c_str());
    return;
  }
  
  // 检查心跳帧
  if (doc["type"] == "HEARTBEAT") {
    return; // 忽略心跳帧
  }
  
  // 解析识别结果
  last_result.err_no = doc["err_no"] | -1;
  last_result.err_msg = doc["err_msg"].as<String>();
  
  if (last_result.err_no != 0) {
    Serial.printf("❌ 识别错误 %d: %s\n", last_result.err_no, last_result.err_msg.c_str());
    last_result.type = RESULT_ERROR;
    return;
  }
  
  String type_str = doc["type"].as<String>();
  String result_text = doc["result"].as<String>();
  
  if (type_str == "MID_TEXT") {
    last_result.type = RESULT_MID_TEXT;
    last_result.text = result_text;
    latest_result = result_text;
    
    Serial.printf("🟡 临时结果: %s\n", result_text.c_str());
    
  } else if (type_str == "FIN_TEXT") {
    last_result.type = RESULT_FIN_TEXT;
    last_result.text = result_text;
    last_result.start_time = doc["start_time"] | 0;
    last_result.end_time = doc["end_time"] | 0;
    latest_result = result_text;
    
    Serial.printf("✅ 最终结果: %s (%dms-%dms)\n", 
                  result_text.c_str(), last_result.start_time, last_result.end_time);
  }
}

bool BaiduStreamASR::stopRecording() {
  if (current_state != WS_STREAMING) {
    return false;
  }
  
  Serial.println("🛑 停止录音识别...");
  
  // 发送最后的音频数据
  if (audio_stream.samples_count > 0) {
    sendAudioFrame();
  }
  
  // 发送FINISH帧
  bool finished = sendFinishFrame();
  current_state = finished ? WS_FINISHED : WS_ERROR;
  
  return finished;
}

bool BaiduStreamASR::sendFinishFrame() {
  DynamicJsonDocument finish_frame(128);
  finish_frame["type"] = "FINISH";
  
  String json_str;
  serializeJson(finish_frame, json_str);
  
  if (debug_enabled) {
    Serial.printf("📤 发送FINISH帧: %s\n", json_str.c_str());
  }
  
  return websocket.send(json_str);
}

String BaiduStreamASR::getLatestResult() {
  return latest_result;
}

recognition_result_t BaiduStreamASR::getDetailedResult() {
  return last_result;
}

void BaiduStreamASR::onConnectionClosed(WebsocketsClose_Code code, const char* reason) {
  Serial.printf("🔌 WebSocket连接关闭: %d - %s\n", (int)code, reason);
  current_state = WS_DISCONNECTED;
}

void BaiduStreamASR::cleanup() {
  if (current_state == WS_STREAMING) {
    stopRecording();
  }
  
  if (websocket.available()) {
    websocket.close();
  }
  
  // 清理I2S
  i2s_driver_uninstall(I2S_PORT);
  
  current_state = WS_DISCONNECTED;
  Serial.println("🧹 资源清理完成");
}

void BaiduStreamASR::enableDebug(bool enable) {
  debug_enabled = enable;
}

size_t BaiduStreamASR::getMemoryUsage() {
  return sizeof(audio_stream) + sizeof(*this);
}

//=============================================================================
// 向后兼容API实现
//=============================================================================

void speechinit() {
  baidu_asr.init();
}

String speech_use() {
  Serial.println("🎤 启动流式语音识别...");
  
  if (!baidu_asr.connect()) {
    return "连接失败";
  }
  
  if (!baidu_asr.startRecording()) {
    return "录音启动失败";
  }
  
  // 录音5秒（实时处理）
  unsigned long start_time = millis();
  const unsigned long recording_duration = 5000; // 5秒
  
  while (millis() - start_time < recording_duration) {
    if (!baidu_asr.processAudioStream()) {
      Serial.println("❌ 音频流处理失败");
      break;
    }
    
    // 检查是否有新结果
    static String last_shown = "";
    String current_result = baidu_asr.getLatestResult();
    if (current_result != last_shown && current_result.length() > 0) {
      Serial.printf("⚡ 实时结果: %s\n", current_result.c_str());
      last_shown = current_result;
    }
    
    delay(10); // 小延时，避免过度占用CPU
  }
  
  baidu_asr.stopRecording();
  String final_result = baidu_asr.getLatestResult();
  
  baidu_asr.cleanup();
  
  Serial.printf("🏁 最终识别结果: %s\n", final_result.c_str());
  return final_result;
}

void save_wav_file(const char* mode) {
  // 保留调试功能，但简化实现
  Serial.printf("💾 WAV文件保存功能 (%s) - 流式架构下暂不实现\n", mode);
  Serial.println("ℹ️  提示: 新架构使用5KB缓冲区，不再需要大文件缓存");
}