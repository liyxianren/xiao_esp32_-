#include "baidu.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include "FS.h"
#include "SD.h"
#include "driver/i2s.h"

// 全局变量定义
const int buttonPin = 1;
// LED引脚已移除，避免硬件冲突
HTTPClient http_client;

// I2S DMA配置（保留作为注释参考）
#define I2S_PORT (i2s_port_t)0
#define I2S_SAMPLE_RATE 16000
#define I2S_SAMPLE_BITS 16
#define I2S_DMA_BUF_COUNT 4
#define I2S_DMA_BUF_LEN 1024

// 新的音频配置参数
#define AUDIO_SAMPLE_RATE 16000
#define AUDIO_RECORD_TIME 5        // 5秒录音
#define AUDIO_DATA_LEN (AUDIO_SAMPLE_RATE * AUDIO_RECORD_TIME)  // 80000样本
#define I2S_DMA_BUF_COUNT 6
#define I2S_DMA_BUF_LEN 512

// 静态音频缓冲区（优化内存管理）
static uint16_t adc_data[AUDIO_DATA_LEN];  // 5秒@16kHz音频数据缓冲区

// 向后兼容性定义（用于旧的录音函数）
#define data_len AUDIO_DATA_LEN


// 优化的I2S采集函数（使用ESP-IDF I2S驱动）
void optimized_i2s_collect() {
  // 使用ESP-IDF I2S采集方式
  
  // 检查内存状况
  if (ESP.getFreeHeap() < data_len * 2 + 10000) {
    Serial.println("⚠️ 内存不足，可能影响音频采集");
  }
  
  memset(adc_data, 0, sizeof(adc_data));
  
  // 清空I2S DMA缓冲区
  i2s_zero_dma_buffer(I2S_NUM_0);
  
  size_t samples_collected = 0;
  unsigned long start_time = millis();
  int last_progress = 0;
  
  Serial.printf("🎤 开始采集 %d 秒音频数据...\n", AUDIO_RECORD_TIME);
  
  // 采集音频数据
  while (samples_collected < data_len && (millis() - start_time) < (AUDIO_RECORD_TIME * 1000 + 500)) {
    size_t batch_size = min((size_t)1024, data_len - samples_collected);
    size_t bytes_to_read = batch_size * sizeof(uint16_t);
    size_t bytes_read = 0;
    
    esp_err_t result = i2s_read(I2S_NUM_0, 
                               &adc_data[samples_collected], 
                               bytes_to_read, 
                               &bytes_read, 
                               50);  // 50ms超时
    
    if (result == ESP_OK && bytes_read > 0) {
      size_t new_samples = bytes_read / sizeof(uint16_t);
      samples_collected += new_samples;
      
      // 显示进度（每20%显示一次）
      int progress = (samples_collected * 100) / data_len;
      if(progress >= last_progress + 50) {
        Serial.printf("录音进度: %d%%\n", progress);
        last_progress = progress;
      }
    }
    
    yield(); // 喂狗，防止看门狗重启
  }
  
  // ESP-IDF采集完成
}



// 语音初始化函数（使用ESP-IDF原生驱动）
void speechinit() {
  Serial.println("🎤 语音系统初始化...");
  
  // ESP-IDF I2S配置 - 针对XIAO ESP32S3 Sense板载PDM麦克风优化
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM),
    .sample_rate = AUDIO_SAMPLE_RATE,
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
    while (1);
  }
  
  // 设置I2S引脚
  err = i2s_set_pin(I2S_NUM_0, &pin_config);
  if (err != ESP_OK) {
    Serial.printf("❌ I2S引脚设置失败: %d\n", err);
    while (1);
  }
  
  // 清空DMA缓冲区
  i2s_zero_dma_buffer(I2S_NUM_0);
  delay(100);
  
  Serial.println("✅ ESP-IDF I2S驱动初始化完成");
  // 音频配置: 16kHz, 2秒
}



// 音频预处理函数（DC偏移移除）
static void preprocessAudio(size_t samples) {
  if (samples == 0) return;
  
  // 开始音频预处理
  
  // 计算DC偏移
  long long sum = 0;
  for (size_t i = 0; i < samples; i++) {
    sum += adc_data[i];
  }
  uint16_t dc_offset = sum / samples;
  
  Serial.printf("📈 DC偏移值: %d\n", dc_offset);
  
  // 移除DC偏移
  for (size_t i = 0; i < samples; i++) {
    if (adc_data[i] > dc_offset) {
      adc_data[i] -= dc_offset;
    } else {
      adc_data[i] = 0;
    }
  }
  
  // 显示预处理后的前几个样本
  Serial.print("📈 预处理后前10个样本: ");
  for(int i = 0; i < 10; i++) {
    Serial.printf("%d ", adc_data[i]);
  }
  Serial.println();
  
  Serial.println("✅ 音频预处理完成");
}

// 语音识别函数（使用ESP-IDF I2S + PCM直传）
String speech_use() {
  Serial.println("🎤 开始语音识别...");
  
  // 检查WiFi连接
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi未连接");
    return "WiFi未连接";
  }
  
  // 采集音频数据（使用优化的采集方式，确保音质）
  optimized_i2s_collect();
  size_t samples_collected = data_len;
  
  // 检查采集质量
  if (samples_collected < AUDIO_DATA_LEN * 0.5) {
    Serial.println("❌ 音频采集质量不足");
    return "音频质量不足";
  }
  
  // 音频预处理
  preprocessAudio(samples_collected);
  
  // 保存WAV文件以供测试（可以听到发送给百度的音频质量）
  // 保存音频文件用于质量验证
  save_wav_file("SPEECH_TEST");
  
  // 发送到百度API进行识别
  Serial.println("🌐 发送音频数据到百度API...");

  // 计算实际音频数据字节数
  size_t audio_bytes = samples_collected * sizeof(uint16_t);

  // 构建URL - 使用PCM直传方式（修正dev_pid为1537）
  String url = "http://vop.baidu.com/server_api?dev_pid=1537&cuid=ESP32_Speech&token=24.ca95868c5a9740072c8ceead70a5d1db.2592000.1768814867.282335-120083431";

  // 确保之前的连接已关闭
  http_client.end();

  http_client.setTimeout(10000);  // 10秒超时
  http_client.setReuse(false);  // 禁用连接复用，确保每次都完全释放

  if (!http_client.begin(url)) {
    Serial.println("❌ HTTP客户端初始化失败");
    return "HTTP初始化失败";
  }
  
  // 设置请求头 - 使用PCM直传方式
  http_client.addHeader("Content-Type", "audio/pcm;rate=16000");
  http_client.addHeader("Accept", "application/json");
  
  // 发送PCM音频数据
  
  // 直接发送音频数据
  int httpCode = http_client.POST((uint8_t*)adc_data, audio_bytes);
  
  String result = "识别失败";
  
  Serial.printf("📡 HTTP响应代码: %d\n", httpCode);
  
  if (httpCode == HTTP_CODE_OK || httpCode == 200) {
    String response = http_client.getString();
    // 处理百度API响应
    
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
  uint32_t sampleRate = 16000;  // 16kHz采样率（ESP-IDF I2S驱动）
  uint32_t byteRate = 32000;   // sampleRate * numChannels * bitsPerSample/8 = 16000*1*2
  uint16_t blockAlign = 2;  // numChannels * bitsPerSample/8
  uint16_t bitsPerSample = 16;
  char subchunk2ID[4] = {'d', 'a', 't', 'a'};
  uint32_t subchunk2Size;
};

// 保存WAV文件函数
void save_wav_file(const char* mode) {
  Serial.println("🎤 开始保存WAV文件...");

  // 直接使用原始16kHz数据，无需重采样
  // 使用原始数据

  // 生成唯一的文件名
  static int recordingCount = 1;
  char filename[32];
  sprintf(filename, "/recording_%s_%d.wav", mode, recordingCount++);

  // 准备WAV头
  WAVHeader header;
  uint32_t dataSize = data_len * 2;  // 16位数据，每个样本2字节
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

  // 写入原始音频数据
  size_t dataWritten = file.write((uint8_t*)adc_data, dataSize);
  Serial.printf("📝 音频数据写入: %d 字节\n", dataWritten);

  file.close();

  // 验证文件是否创建成功
  File checkFile = SD.open(filename);
  if (checkFile) {
    size_t actualSize = checkFile.size();
    checkFile.close();
    Serial.printf("✅ WAV文件已保存: %s\n", filename);
    Serial.printf("📁 实际文件大小: %d 字节\n", actualSize);
    Serial.printf("📁 预期文件大小: %d 字节\n", sizeof(header) + dataSize);
    Serial.printf("⏱️ 录音时长: %.1f 秒 (16000Hz)\n", (float)data_len / 16000.0);
    
    // 创建带时间戳的备份文件，便于质量检查
    char backup_filename[64];
    unsigned long timestamp = millis();
    sprintf(backup_filename, "/backup_audio_%lu.wav", timestamp);
    
    // 复制原文件到备份位置
    File backupFile = SD.open(backup_filename, FILE_WRITE);
    if (backupFile) {
      File originalFile = SD.open(filename);
      if (originalFile) {
        // 复制文件内容
        uint8_t copyBuffer[512];
        while (originalFile.available()) {
          size_t bytesRead = originalFile.read(copyBuffer, sizeof(copyBuffer));
          backupFile.write(copyBuffer, bytesRead);
        }
        originalFile.close();
        backupFile.close();
        Serial.printf("🎙️ 备份音频已保存: %s\n", backup_filename);
        
        // 显示音频质量信息
        Serial.printf("🎵 音频质量信息:\n");
        Serial.printf("   采样率: 16000 Hz\n");
        Serial.printf("   位深度: 16 bit\n");
        Serial.printf("   声道数: 1 (单声道)\n");
        Serial.printf("   比特率: %.1f kbps\n", (16.0 * 16000) / 1000.0);
      } else {
        backupFile.close();
        Serial.println("❌ 无法读取原音频文件进行备份");
      }
    } else {
      Serial.println("❌ 无法创建备份音频文件");
    }
    
  } else {
    Serial.println("❌ 文件验证失败");
  }
}

// 优化录音函数（使用ESP-IDF I2S驱动）
void start_recording_to_wav_optimized() {
  Serial.println("🎤 开始优化录音并保存为WAV文件...");
  
  // 清空数据缓冲区
  memset(adc_data, 0, data_len * sizeof(uint16_t));
  
  // 使用优化的I2S采集
  optimized_i2s_collect();
  
  // 检查数据是否有效（检查前几个样本）
  Serial.print("📈 优化采集前10个样本: ");
  for(int i = 0; i < 10; i++) {
    Serial.printf("%d ", adc_data[i]);
  }
  Serial.println();

  // 保存WAV文件
  save_wav_file("OPTIMIZED");
}

// 录音并保存为WAV文件函数（使用ESP-IDF I2S驱动）
void start_recording_to_wav() {
  Serial.println("🎤 开始录音并保存为WAV文件...");
  
  // 清空数据缓冲区
  memset(adc_data, 0, data_len * sizeof(uint16_t));
  
  // 使用简单的直接采集方式
  Serial.printf("⏰ 正在录音中... (%d秒，直接采集)\n", AUDIO_RECORD_TIME);
  
  // 采集音频数据（使用优化的采集方式）
  optimized_i2s_collect();
  size_t samples_collected = data_len;
  
  // 音频采集完成
  
  // 检查数据是否有效（检查前几个样本）
  Serial.print("📈 直接采集前10个样本: ");
  for(int i = 0; i < 10; i++) {
    Serial.printf("%d ", adc_data[i]);
  }
  Serial.println();

  // 保存WAV文件
  save_wav_file("DIRECT");
}

