#include "baidu.h"

// 全局变量定义
HTTPClient http_client;

// I2S音频配置（保留优化）
#define I2S_PORT I2S_NUM_0
#define SAMPLE_RATE 16000
#define I2S_SAMPLE_BITS 16
#define AUDIO_RECORD_TIME 3        // 3秒录音（用户体验平衡）
#define AUDIO_DATA_LEN (SAMPLE_RATE * AUDIO_RECORD_TIME)  // 80000样本

// 优化的DMA配置
#define I2S_DMA_BUF_COUNT 4
#define I2S_DMA_BUF_LEN 1024

// 动态音频缓冲区（避免大静态数组）
static uint16_t* audio_buffer = nullptr;
static bool audio_system_initialized = false;

// 语音初始化函数（使用ESP-IDF原生驱动）
void speechinit() {
  Serial.println("🎤 初始化HTTP语音识别系统...");
  
  if (audio_system_initialized) {
    Serial.println("✅ 音频系统已初始化");
    return;
  }
  
  // 动态分配音频缓冲区
  if (audio_buffer == nullptr) {
    audio_buffer = (uint16_t*)malloc(AUDIO_DATA_LEN * sizeof(uint16_t));
    if (audio_buffer == nullptr) {
      Serial.println("❌ 音频缓冲区分配失败");
      return;
    }
    Serial.printf("📊 动态分配音频缓冲区: %d KB (用户体验平衡3秒)\n", (AUDIO_DATA_LEN * sizeof(uint16_t)) / 1024);
  }
  
  // ESP-IDF I2S配置（针对XIAO ESP32S3 Sense板载PDM麦克风优化）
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
  
  // I2S引脚配置
  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_PIN_NO_CHANGE,
    .ws_io_num = 42,                // 时钟引脚
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = 41               // 数据引脚
  };
  
  // 安装I2S驱动
  esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  if (err != ESP_OK) {
    Serial.printf("❌ I2S驱动安装失败: %d\n", err);
    return;
  }
  
  // 设置I2S引脚
  err = i2s_set_pin(I2S_NUM_0, &pin_config);
  if (err != ESP_OK) {
    Serial.printf("❌ I2S引脚设置失败: %d\n", err);
    return;
  }
  
  // 清空DMA缓冲区
  i2s_zero_dma_buffer(I2S_NUM_0);
  delay(100);
  
  audio_system_initialized = true;
  Serial.println("✅ 音频系统初始化完成");
  Serial.printf("📊 系统内存: %d bytes 可用\n", ESP.getFreeHeap());
}

// 优化的I2S采集函数
static bool collectAudio() {
  if (!audio_buffer) {
    Serial.println("❌ 音频缓冲区未分配");
    return false;
  }
  
  Serial.printf("📊 开始采集，可用内存: %d bytes\n", ESP.getFreeHeap());
  
  memset(audio_buffer, 0, AUDIO_DATA_LEN * sizeof(uint16_t));
  
  // 清空I2S DMA缓冲区
  i2s_zero_dma_buffer(I2S_NUM_0);
  
  size_t samples_collected = 0;
  unsigned long start_time = millis();
  int last_progress = 0;
  
  Serial.printf("🎤 开始采集 %d 秒音频数据...\n", AUDIO_RECORD_TIME);
  
  // 采集音频数据
  while (samples_collected < AUDIO_DATA_LEN && (millis() - start_time) < (AUDIO_RECORD_TIME * 1000 + 500)) {
    size_t batch_size = min((size_t)512, AUDIO_DATA_LEN - samples_collected);
    size_t bytes_to_read = batch_size * sizeof(uint16_t);
    size_t bytes_read = 0;
    
    esp_err_t result = i2s_read(I2S_NUM_0, 
                               &audio_buffer[samples_collected], 
                               bytes_to_read, 
                               &bytes_read, 
                               100);
    
    if (result == ESP_OK && bytes_read > 0) {
      size_t new_samples = bytes_read / sizeof(uint16_t);
      samples_collected += new_samples;
      
      // 显示进度（每20%显示一次）
      int progress = (samples_collected * 100) / AUDIO_DATA_LEN;
      if(progress >= last_progress + 20) {
        Serial.printf("📈 录音进度: %d%%\n", progress);
        last_progress = progress;
      }
    }
    
    yield(); // 喂狗，防止看门狗重启
  }
  
  Serial.printf("✅ 音频采集完成，采集了 %d 样本\n", samples_collected);
  return samples_collected > AUDIO_DATA_LEN * 0.8; // 至少采集到80%的数据
}

// HTTP语音识别函数
String speech_use() {
  Serial.println("🎤 启动HTTP语音识别...");
  
  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return "WiFi未连接";
  }
  
  // 确保音频系统初始化
  if (!audio_system_initialized) {
    speechinit();
  }
  
  if (!audio_system_initialized) {
    return "音频系统初始化失败";
  }
  
  // 采集音频数据
  if (!collectAudio()) {
    Serial.println("❌ 音频采集失败");
    return "音频采集失败";
  }
  
  // 发送到百度API进行识别
  Serial.println("🌐 发送音频数据到百度API...");
  
  // 计算音频数据字节数
  size_t audio_bytes = AUDIO_DATA_LEN * sizeof(uint16_t);
  
  // 【性能优化】使用HTTP而不是HTTPS，避免SSL握手延迟
  String url = "http://vop.baidu.com/pro_api?dev_pid=80001&cuid=ESP32_Speech&token=24.eefe4b3b0840f70397d53b3dbb9841eb.2592000.1760605676.282335-118663895";
  
  Serial.printf("🔗 连接URL: %s\n", url.c_str());
  Serial.printf("📊 网络状态: WiFi强度 %d dBm\n", WiFi.RSSI());
  
  unsigned long start_time = millis();
  http_client.setTimeout(8000);   // 8秒超时
  
  Serial.println("⏱️ 开始HTTP初始化...");
  if (!http_client.begin(url)) {
    Serial.println("❌ HTTP客户端初始化失败");
    return "HTTP初始化失败";
  }
  Serial.printf("✅ HTTP初始化完成，耗时: %lu ms\n", millis() - start_time);
  
  // 设置请求头
  http_client.addHeader("Content-Type", "audio/pcm;rate=16000");
  http_client.addHeader("Accept", "application/json");
  
  // 发送PCM音频数据
  Serial.printf("📤 发送音频数据: %d 字节\n", audio_bytes);
  Serial.printf("📊 传输速率估算: %.1f KB/s (基于96KB需要传输)\n", 96.0);
  Serial.printf("⏱️ 开始POST请求 (时刻: %lu ms)\n", millis());
  
  // 【网络传输优化】设置更激进的配置
  http_client.setConnectTimeout(3000);  // 3秒连接超时
  http_client.setUserAgent("ESP32-FastASR/1.0");
  
  // 尝试启用HTTP Keep-Alive（如果支持）
  http_client.addHeader("Connection", "close");  // 强制关闭连接，避免复用问题
  http_client.addHeader("Content-Length", String(audio_bytes));  // 明确指定长度
  
  unsigned long post_start = millis();
  int httpCode = http_client.POST((uint8_t*)audio_buffer, audio_bytes);
  unsigned long post_duration = millis() - post_start;
  
  // 分析传输速率
  float actual_speed = (audio_bytes / 1024.0) / (post_duration / 1000.0);  // KB/s
  Serial.printf("📊 实际传输速率: %.1f KB/s\n", actual_speed);
  
  String result = "识别失败";
  
  Serial.printf("📡 HTTP响应代码: %d (耗时: %lu ms)\n", httpCode, post_duration);
  
  if (httpCode == HTTP_CODE_OK || httpCode == 200) {
    Serial.println("⏱️ 开始接收响应数据...");
    unsigned long response_start = millis();
    String response = http_client.getString();
    unsigned long response_duration = millis() - response_start;
    
    Serial.printf("📥 收到响应 (接收耗时: %lu ms): %s\n", response_duration, response.c_str());
    
    // 解析JSON响应
    DynamicJsonDocument jsonDoc(1024);
    DeserializationError error = deserializeJson(jsonDoc, response);
    
    if (!error) {
      if (jsonDoc.containsKey("err_no")) {
        int err_no = jsonDoc["err_no"];
        
        if (err_no == 0) {
          if (jsonDoc.containsKey("result") && jsonDoc["result"].size() > 0) {
            result = jsonDoc["result"][0].as<String>();
            Serial.println("✅ 语音识别成功");
          }
        } else {
          Serial.printf("❌ API错误代码: %d\n", err_no);
          if (jsonDoc.containsKey("err_msg")) {
            Serial.printf("❌ API错误信息: %s\n", jsonDoc["err_msg"].as<String>().c_str());
          }
        }
      }
    } else {
      Serial.printf("❌ JSON解析失败: %s\n", error.c_str());
    }
  } else {
    Serial.printf("❌ HTTP请求失败，错误代码: %d\n", httpCode);
    String errorResponse = http_client.getString();
    if (errorResponse.length() > 0) {
      Serial.printf("❌ 错误响应: %s\n", errorResponse.c_str());
    }
  }
  
  http_client.end();
  
  unsigned long total_duration = millis() - start_time;
  Serial.printf("⏱️ 语音识别总耗时: %lu ms\n", total_duration);
  Serial.printf("📊 性能分析: HTTP初始化 + POST请求(%lu ms) = 网络总耗时\n", post_duration);
  Serial.printf("🗣️ 识别结果: %s\n", result.c_str());
  
  return result;
}

// WAV文件头结构
struct WAVHeader {
  char chunkID[4] = {'R', 'I', 'F', 'F'};
  uint32_t chunkSize;
  char format[4] = {'W', 'A', 'V', 'E'};
  char subchunk1ID[4] = {'f', 'm', 't', ' '};
  uint32_t subchunk1Size = 16;
  uint16_t audioFormat = 1;  // PCM
  uint16_t numChannels = 1;  // 单声道
  uint32_t sampleRate = SAMPLE_RATE;  // 16kHz采样率
  uint32_t byteRate = SAMPLE_RATE * 2;   // sampleRate * numChannels * bitsPerSample/8
  uint16_t blockAlign = 2;  // numChannels * bitsPerSample/8
  uint16_t bitsPerSample = 16;
  char subchunk2ID[4] = {'d', 'a', 't', 'a'};
  uint32_t subchunk2Size;
};

// 保存WAV文件函数
void save_wav_file(const char* mode) {
  Serial.println("🎤 开始保存WAV文件...");

  if (!audio_buffer) {
    Serial.println("❌ 音频缓冲区不存在");
    return;
  }

  // 生成唯一的文件名
  static int recordingCount = 1;
  char filename[32];
  sprintf(filename, "/recording_%s_%d.wav", mode, recordingCount++);

  // 准备WAV头
  WAVHeader header;
  uint32_t dataSize = AUDIO_DATA_LEN * 2;  // 16位数据，每个样本2字节
  header.subchunk2Size = dataSize;
  header.chunkSize = 36 + dataSize;

  // 检查SD卡是否可用
  if (!SD.begin()) {
    Serial.println("❌ SD卡未初始化");
    return;
  }

  // 打开文件写入
  File file = SD.open(filename, FILE_WRITE);
  if (!file) {
    Serial.printf("❌ 无法创建WAV文件: %s\n", filename);
    return;
  }

  // 写入WAV头
  size_t headerWritten = file.write((uint8_t*)&header, sizeof(header));
  Serial.printf("📝 WAV头写入: %d 字节\n", headerWritten);

  // 写入音频数据
  size_t dataWritten = file.write((uint8_t*)audio_buffer, dataSize);
  Serial.printf("📝 音频数据写入: %d 字节\n", dataWritten);

  file.close();

  // 验证文件是否创建成功
  File checkFile = SD.open(filename);
  if (checkFile) {
    size_t actualSize = checkFile.size();
    checkFile.close();
    Serial.printf("✅ WAV文件已保存: %s\n", filename);
    Serial.printf("📁 文件大小: %d 字节\n", actualSize);
    Serial.printf("⏱️ 录音时长: %.1f 秒\n", (float)AUDIO_DATA_LEN / SAMPLE_RATE);
  } else {
    Serial.println("❌ 文件验证失败");
  }
}