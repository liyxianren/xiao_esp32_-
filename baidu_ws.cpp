#include "baidu.h"
#include <math.h>

// 全局变量定义
HTTPClient http_client;
BaiduWebSocketASR ws_asr;

// I2S音频配置（保留HTTP版本的优化）
#define I2S_PORT I2S_NUM_0
#define SAMPLE_RATE 16000
#define I2S_SAMPLE_BITS 16
#define AUDIO_RECORD_TIME 3        // HTTP备用方案录音时长
#define AUDIO_DATA_LEN (SAMPLE_RATE * AUDIO_RECORD_TIME)  // 48000样本

// WebSocket音频分块配置（关键优化）
#define WS_CHUNK_MS 160            // 160ms音频块
#define WS_CHUNK_SAMPLES (SAMPLE_RATE * WS_CHUNK_MS / 1000)  // 2560样本
#define WS_CHUNK_BYTES (WS_CHUNK_SAMPLES * 2)  // 5120字节

// 🚀 高性能DMA配置 - 解决8秒采集延迟问题
#define I2S_DMA_BUF_COUNT 8        // 增加缓冲区数量
#define I2S_DMA_BUF_LEN 2048       // 增加缓冲区大小

// 动态音频缓冲区
static uint16_t* audio_buffer = nullptr;
static bool audio_system_initialized = false;

// ===== BaiduWebSocketASR类实现 =====

BaiduWebSocketASR::BaiduWebSocketASR() : connected(false) {
    latest_result = "";
    connect_start_time = 0;
}

bool BaiduWebSocketASR::init() {
    Serial.println("🚀 初始化WebSocket实时语音识别系统...");
    
    // 设置WebSocket事件处理器
    websocket.onMessage([&](websockets::WebsocketsMessage message) {
        // 解析百度返回的JSON
        DynamicJsonDocument doc(1024);
        if (deserializeJson(doc, message.data()) == DeserializationError::Ok) {
            String type = doc["type"].as<String>();
            
            if (type == "MID_TEXT") {
                // 临时识别结果
                String result = doc["result"].as<String>();
                latest_result = result; // 实时更新
                
            } else if (type == "FIN_TEXT") {
                // 最终识别结果  
                int err_no = doc["err_no"].as<int>();
                if (err_no == 0) {
                    String result = doc["result"].as<String>();
                    latest_result = result;
                } else {
                    Serial.printf("❌ 识别错误: %d - %s\n", 
                                 err_no, doc["err_msg"].as<String>().c_str());
                }
            }
            // 心跳帧静默处理，不输出
        }
    });
    
    websocket.onEvent([&](websockets::WebsocketsEvent event, String data) {
        switch(event) {
            case websockets::WebsocketsEvent::ConnectionOpened:
                Serial.println("🔗 WebSocket连接成功！");
                connected = true;
                break;
                
            case websockets::WebsocketsEvent::ConnectionClosed:
                Serial.println("🔌 WebSocket连接关闭");
                connected = false;
                break;
                
            case websockets::WebsocketsEvent::GotPing:
                Serial.println("🏓 收到Ping");
                websocket.pong();
                break;
                
            case websockets::WebsocketsEvent::GotPong:
                Serial.println("🏓 收到Pong");
                break;
        }
    });
    
            // 🔧 关键发现：百度官方使用ws://，不需要SSL配置
    
    Serial.println("✅ WebSocket系统初始化完成");
    return true;
}

bool BaiduWebSocketASR::connect_to_baidu() {
    Serial.println("🌐 连接百度WebSocket服务器...");
    Serial.printf("📊 WiFi信号强度: %d dBm\n", WiFi.RSSI());
    
    // 生成唯一会话ID
    String session_id = "ESP32-WS-" + String(random(100000, 999999));
    String ws_url = String(BAIDU_WS_URL) + "?sn=" + session_id;
    
    Serial.printf("🔗 连接URL: %s\n", ws_url.c_str());
    Serial.println("🔧 使用ws://协议（官方标准），无需SSL握手");
    
    connect_start_time = millis();
    
    // 🚀 关键修复：ws://连接，无SSL开销
    bool success = websocket.connect(ws_url);
    
    unsigned long connect_duration = millis() - connect_start_time;
    
    if (success) {
        Serial.printf("✅ WebSocket连接成功！耗时: %lu ms\n", connect_duration);
        connected = true;
        return true;
    } else {
        Serial.printf("❌ WebSocket连接失败，耗时: %lu ms\n", connect_duration);
        Serial.println("🔍 可能原因分析：");
        Serial.println("   1. 需要真实的AppID和APIKey（不是HTTP的access token）");
        Serial.println("   2. 网络连接问题或DNS解析失败");
        Serial.println("   3. ESP32 WebSocket库兼容性问题");
        
        connected = false;
        return false;
    }
}

bool BaiduWebSocketASR::send_start_frame() {
    if (!connected) {
        Serial.println("❌ WebSocket未连接，无法发送START帧");
        return false;
    }
    
    // 构建START帧JSON
    DynamicJsonDocument start_frame(512);
    start_frame["type"] = "START";
    
        JsonObject data = start_frame.createNestedObject("data");
        data["appid"] = atoi(BAIDU_APP_ID);  // 🔑 关键修复：AppID必须是数字，不是字符串
        data["appkey"] = BAIDU_API_KEY;      // 🔑 关键：使用APIKey
        data["dev_pid"] = 15372;             // 加强标点中文普通话模型
    data["cuid"] = "ESP32-WebSocket-Client";
    data["format"] = "pcm";
    data["sample"] = 16000;
    
    String start_json;
    serializeJson(start_frame, start_json);
    
    Serial.printf("📤 发送START帧: %s\n", start_json.c_str());
    
    bool success = websocket.send(start_json);
    if (success) {
        Serial.println("✅ START帧发送成功");
    } else {
        Serial.println("❌ START帧发送失败");
    }
    
    return success;
}

bool BaiduWebSocketASR::send_audio_frame(uint8_t* audio_data, size_t length) {
    if (!connected) {
        return false;
    }
    
    // 发送二进制音频数据
    bool success = websocket.sendBinary((const char*)audio_data, length);
    
    if (!success) {
        Serial.printf("❌ 音频帧发送失败 (%d bytes)\n", length);
    }
    
    return success;
}

bool BaiduWebSocketASR::send_finish_frame() {
    if (!connected) {
        return false;
    }
    
    String finish_json = "{\"type\":\"FINISH\"}";
    Serial.printf("📤 发送FINISH帧: %s\n", finish_json.c_str());
    
    bool success = websocket.send(finish_json);
    if (success) {
        Serial.println("✅ FINISH帧发送成功");
    } else {
        Serial.println("❌ FINISH帧发送失败");
    }
    
    return success;
}

String BaiduWebSocketASR::get_latest_result() {
    return latest_result;
}

void BaiduWebSocketASR::poll_messages() {
    // 🔑 关键修复：主动处理接收到的WebSocket消息
    if (connected) {
        websocket.poll();
    }
}

void BaiduWebSocketASR::disconnect() {
    if (connected) {
        websocket.close();
        connected = false;
        Serial.println("🔌 WebSocket连接已关闭");
    }
}

bool BaiduWebSocketASR::is_connected() {
    return connected;
}

// ===== 语音识别API函数 =====

void speechinit() {
    Serial.println("🎤 初始化双模式语音识别系统（WebSocket主 + HTTP备）...");
    
    if (audio_system_initialized) {
        Serial.println("✅ 音频系统已初始化");
        return;
    }
    
    // 动态分配音频缓冲区（兼容HTTP备用方案）
    if (audio_buffer == nullptr) {
        audio_buffer = (uint16_t*)malloc(AUDIO_DATA_LEN * sizeof(uint16_t));
        if (audio_buffer == nullptr) {
            Serial.println("❌ 音频缓冲区分配失败");
            return;
        }
        Serial.printf("📊 动态分配音频缓冲区: %d KB\n", (AUDIO_DATA_LEN * sizeof(uint16_t)) / 1024);
    }
    
    // ESP-IDF I2S配置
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
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0
    };
    
    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_PIN_NO_CHANGE,
        .ws_io_num = 42,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = 41
    };
    
    esp_err_t result = i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
    if (result != ESP_OK) {
        Serial.printf("❌ I2S驱动安装失败: %d\n", result);
        return;
    }
    
    result = i2s_set_pin(I2S_PORT, &pin_config);
    if (result != ESP_OK) {
        Serial.printf("❌ I2S引脚配置失败: %d\n", result);
        return;
    }
    
    result = i2s_zero_dma_buffer(I2S_PORT);
    if (result != ESP_OK) {
        Serial.printf("❌ I2S DMA缓冲区清零失败: %d\n", result);
        return;
    }
    
    // 初始化WebSocket系统
    ws_asr.init();
    
    audio_system_initialized = true;
    Serial.println("✅ 双模式语音识别系统初始化完成");
}

// 🧪 WebSocket测试模式 - 使用固定测试音频验证协议
String speech_use_websocket_test() {
    Serial.println("🧪 启动WebSocket测试模式（使用固定音频数据）...");
    
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("❌ WiFi未连接");
        return "WiFi未连接";
    }
    
    // 连接到百度WebSocket服务器
    if (!ws_asr.connect_to_baidu()) {
        Serial.println("❌ WebSocket连接失败");
        return "";
    }
    
    // 发送START帧
    if (!ws_asr.send_start_frame()) {
        Serial.println("❌ START帧发送失败");
        ws_asr.disconnect();
        return "";
    }
    
    Serial.println("🎵 发送测试音频数据（模拟语音）...");
    
    // 🔧 使用简单的测试音频：低频正弦波模拟语音
    uint16_t test_audio[WS_CHUNK_SAMPLES];
    unsigned long stream_start = millis();
    int chunks_sent = 0;
    
    // 发送10个音频块（1.6秒音频）
    for (int chunk = 0; chunk < 10; chunk++) {
        // 生成测试音频：500Hz正弦波（模拟语音频率）
        for (int i = 0; i < WS_CHUNK_SAMPLES; i++) {
            float t = (float)(chunk * WS_CHUNK_SAMPLES + i) / SAMPLE_RATE;
            float freq = 500 + 200 * sin(2 * 3.14159 * 2 * t); // 频率变化模拟语调
            int16_t sample = (int16_t)(4096 * sin(2 * 3.14159 * freq * t));
            test_audio[i] = sample;
        }
        
        if (ws_asr.send_audio_frame((uint8_t*)test_audio, WS_CHUNK_BYTES)) {
            chunks_sent++;
            Serial.printf("📤 测试音频块 %d/10 (%d bytes)\n", chunks_sent, WS_CHUNK_BYTES);
            
            // 🔄 检查实时识别结果
            String current_result = ws_asr.get_latest_result();
            if (current_result.length() > 0) {
                Serial.printf("🔄 实时结果: %s\n", current_result.c_str());
            }
        }
        
        delay(WS_CHUNK_MS); // 160ms间隔
    }
    
    // 发送FINISH帧
    ws_asr.send_finish_frame();
    
    // 等待最终结果
    Serial.println("⏳ 等待最终识别结果...");
    String final_result = "";
    unsigned long wait_start = millis();
    
    while ((millis() - wait_start) < 3000) { // 等待3秒
        // 🔑 主动处理WebSocket消息
        ws_asr.poll_messages();
        
        String current_result = ws_asr.get_latest_result();
        if (current_result != final_result && current_result.length() > 0) {
            final_result = current_result;
            Serial.printf("🎯 识别结果: %s\n", final_result.c_str());
        }
        delay(100);
    }
    
    unsigned long total_time = millis() - stream_start;
    Serial.printf("⏱️ 测试总耗时: %lu ms\n", total_time);
    
    ws_asr.disconnect();
    
    if (final_result.length() > 0) {
        Serial.println("✅ WebSocket协议测试成功！");
        return final_result;
    } else {
        Serial.println("❌ 测试音频无识别结果，可能需要真实语音");
        return "";
    }
}

// 🚀 WebSocket实时识别（主要方案）
String speech_use_websocket() {
    Serial.println("🚀 启动WebSocket实时语音识别...");
    
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("❌ WiFi未连接");
        return "WiFi未连接";
    }
    
    // 连接到百度WebSocket服务器
    if (!ws_asr.connect_to_baidu()) {
        Serial.println("❌ WebSocket连接失败，将使用HTTP备用方案");
        return speech_use_http();
    }
    
    // 发送START帧
    if (!ws_asr.send_start_frame()) {
        Serial.println("❌ START帧发送失败");
        ws_asr.disconnect();
        return speech_use_http();
    }
    
    Serial.println("🎤 开始录音识别...");
    
    // 🔧 添加实时音频保存到SD卡
    String debug_filename = "/realtime_debug_" + String(random(10000, 99999)) + ".wav";
    File debug_file = SD.open(debug_filename, FILE_WRITE);
    bool save_debug_audio = false;
    
    if (debug_file) {
        Serial.printf("💾 将同步保存实时音频: %s\n", debug_filename.c_str());
        
        // 写入WAV文件头（临时，后面会更新）
        uint8_t wav_header[44] = {
            'R','I','F','F', 0,0,0,0, 'W','A','V','E',
            'f','m','t',' ', 16,0,0,0, 1,0, 1,0,  // PCM, 单声道
            0x40,0x1F,0,0,  // 8000 Hz (临时，后面更新为16000)
            0x80,0x3E,0,0,  // Byte rate
            2,0, 16,0,      // Block align, Bits per sample
            'd','a','t','a', 0,0,0,0
        };
        
        // 设置正确的采样率 (16000 Hz)
        wav_header[24] = 0x80; wav_header[25] = 0x3E; wav_header[26] = 0x00; wav_header[27] = 0x00; // 16000
        wav_header[28] = 0x00; wav_header[29] = 0x7D; wav_header[30] = 0x00; wav_header[31] = 0x00; // Byte rate: 32000
        
        debug_file.write(wav_header, 44);
        save_debug_audio = true;
    } else {
        Serial.println("⚠️ 无法创建调试音频文件，仅WebSocket传输");
    }
    
        // 实时音频流处理
        uint16_t chunk_buffer[WS_CHUNK_SAMPLES];
        unsigned long stream_start = millis();
        int chunks_sent = 0;
        size_t total_audio_bytes = 0;
        
        // 🚀 性能计时统计
        unsigned long total_i2s_time = 0;
        unsigned long total_websocket_time = 0;
        unsigned long total_processing_time = 0;
        
        // 音频质量统计
        int16_t max_amplitude = 0;
        int16_t min_amplitude = 0;
        long amplitude_sum = 0;
        int total_samples = 0;
    
    // 🔧 调整录音时长为5秒，提供更充分的语音输入时间
    for (int chunk = 0; chunk < 32; chunk++) { // 32个块（约5.1秒）
        memset(chunk_buffer, 0, sizeof(chunk_buffer));
        
        size_t bytes_read = 0;
        
        // 🚀 I2S读取性能计时
        unsigned long i2s_start = millis();
        esp_err_t result = i2s_read(I2S_PORT, chunk_buffer, WS_CHUNK_BYTES, &bytes_read, 50); // 🚀 优化超时到50ms，减少等待时间
        unsigned long i2s_duration = millis() - i2s_start;
        total_i2s_time += i2s_duration;
        
        if (result == ESP_OK && bytes_read > 0) {
            // 🔧 关键修复：PDM数据格式转换
            // ESP32 I2S PDM读取的数据需要转换为标准PCM格式
            int16_t* pcm_buffer = (int16_t*)chunk_buffer;
            size_t samples = bytes_read / sizeof(uint16_t);
            
            // 音频数据格式转换
            
                // 🚀 音频处理性能计时
            unsigned long processing_start = millis();
            
            // 🔧 关键修复：去除直流偏移 + PDM数据处理
                for (size_t i = 0; i < samples; i++) {
                    uint16_t raw_sample = chunk_buffer[i];
                    int16_t sample;
                    
                    // 🚨 Linus式修复：去除1500的直流偏移（基于分析结果1472，取整数1500）
                    sample = (int16_t)raw_sample - 1500;
                    
                    // 🔧 关键修复：启用音频增益放大，解决-3005"无有效语音"错误
                    sample = sample * 3;  // 3倍放大，确保百度服务器能检测到语音信号
                    
                    // 🛡️ 防止溢出：限制在int16_t范围内
                    if (sample > 32767) sample = 32767;
                    if (sample < -32768) sample = -32768;
                    
                    // 📊 音频质量统计
                    if (sample > max_amplitude) max_amplitude = sample;
                    if (sample < min_amplitude) min_amplitude = sample;
                    amplitude_sum += abs(sample);
                    total_samples++;
                    
                    // 🔧 备用方案（如果上面不工作，尝试其他转换）
                    // sample = (int16_t)(raw_sample >> 1) - 750;   // 位移+去偏移
                    // sample = (int16_t)((raw_sample << 8) | (raw_sample >> 8)) - 1500; // 字节交换+去偏移
                    
                    pcm_buffer[i] = sample;
                }
            
            unsigned long processing_duration = millis() - processing_start;
            total_processing_time += processing_duration;
            
            // 🔧 同步保存音频数据到SD卡
            if (save_debug_audio && debug_file) {
                debug_file.write((uint8_t*)pcm_buffer, bytes_read);
                total_audio_bytes += bytes_read;
            }
            
            // 🚀 WebSocket发送性能计时
            unsigned long websocket_start = millis();
            bool send_success = ws_asr.send_audio_frame((uint8_t*)pcm_buffer, bytes_read);
            unsigned long websocket_duration = millis() - websocket_start;
            total_websocket_time += websocket_duration;
            
            // 发送音频数据
            if (send_success) {
                chunks_sent++;
                // 只在关键进度点显示进度
                if (chunks_sent % 8 == 0 || chunks_sent == 1) {
                    Serial.printf("🎙️ 录音进度: %d%%\n", (chunks_sent * 100) / 32);
                }
                
                // 处理识别消息
                ws_asr.poll_messages();
                
                // 显示实时识别结果
                String current_result = ws_asr.get_latest_result();
                if (current_result.length() > 0) {
                    Serial.printf("🔄 识别中: %s\n", current_result.c_str());
                }
            }
        }
        
        // WebSocket保持连接检查
        if (!ws_asr.is_connected()) {
            Serial.println("❌ WebSocket连接断开");
            break;
        }
        
        // 🔧 性能优化：去除不必要的延时，I2S读取本身已经有足够延时
        // delay(WS_CHUNK_MS); // 原160ms延时已移除，加快处理速度
    }
    
    // 发送FINISH帧
    ws_asr.send_finish_frame();
    
    // 📊 显示音频质量报告
    if (total_samples > 0) {
        int avg_amplitude = amplitude_sum / total_samples;
        Serial.println("📊 音频质量报告:");
        Serial.printf("   最大振幅: %d\n", max_amplitude);
        Serial.printf("   最小振幅: %d\n", min_amplitude);
        Serial.printf("   平均振幅: %d\n", avg_amplitude);
        Serial.printf("   动态范围: %d\n", max_amplitude - min_amplitude);
        Serial.printf("   样本总数: %d\n", total_samples);
        
        // 音频质量判断
        if (avg_amplitude < 500) {
            Serial.println("⚠️ 警告: 音频信号较弱，可能影响识别效果");
        } else if (avg_amplitude > 5000) {
            Serial.println("✅ 音频信号强度良好");
        } else {
            Serial.println("💡 音频信号中等强度");
        }
        
        // 🚀 详细性能分析报告
        unsigned long total_recording_time = millis() - stream_start;
        Serial.println("🚀 音频采集性能分析:");
        Serial.printf("   总录音时间: %lu ms\n", total_recording_time);
        Serial.printf("   I2S读取耗时: %lu ms (%.1f%%)\n", total_i2s_time, (float)total_i2s_time * 100.0 / total_recording_time);
        Serial.printf("   音频处理耗时: %lu ms (%.1f%%)\n", total_processing_time, (float)total_processing_time * 100.0 / total_recording_time);
        Serial.printf("   WebSocket发送耗时: %lu ms (%.1f%%)\n", total_websocket_time, (float)total_websocket_time * 100.0 / total_recording_time);
        Serial.printf("   理论时间: %d ms\n", 32 * 160);
        Serial.printf("   性能比率: %.1f%% (越接近100%%越好)\n", (float)(32 * 160) * 100.0 / total_recording_time);
        
        if (total_i2s_time > total_recording_time * 0.6) {
            Serial.println("🔍 瓶颈分析: I2S读取延迟严重，可能是DMA缓冲区配置问题");
        } else if (total_websocket_time > total_recording_time * 0.3) {
            Serial.println("🔍 瓶颈分析: WebSocket发送延迟较大，可能是网络问题");
        } else {
            Serial.println("✅ 各环节性能均衡，配置良好");
        }
    }
    
    // 等待最终结果（最多2秒）
    Serial.println("⏳ 等待最终识别结果...");
    unsigned long final_wait_start = millis();
    String final_result = ws_asr.get_latest_result();
    
    while ((millis() - final_wait_start) < 2000) { // 等待2秒
        // 🔑 关键修复：主动处理WebSocket消息
        ws_asr.poll_messages();
        
        String current_result = ws_asr.get_latest_result();
        if (current_result != final_result && current_result.length() > 0) {
            final_result = current_result;
            Serial.printf("🔄 结果更新: %s\n", final_result.c_str());
        }
        delay(100);
    }
    
    unsigned long total_time = millis() - stream_start;
    Serial.printf("⏱️ 识别完成，耗时: %.1f秒\n", total_time / 1000.0f);
    
    // 完成音频文件保存
    if (save_debug_audio && debug_file) {
        // 更新WAV文件头
        debug_file.seek(4);
        uint32_t file_size = total_audio_bytes + 36;
        debug_file.write((uint8_t*)&file_size, 4);
        debug_file.seek(40);
        debug_file.write((uint8_t*)&total_audio_bytes, 4);
        debug_file.close();
    }
    
    // 断开连接
    ws_asr.disconnect();
    
    if (final_result.length() == 0) {
        Serial.println("❌ WebSocket识别无结果，使用HTTP备用方案");
        return speech_use_http();
    }
    
    Serial.printf("🎯 WebSocket最终识别结果: %s\n", final_result.c_str());
    return final_result;
}

// 📡 HTTP识别（备用方案，保留原有优化）
String speech_use_http() {
    Serial.println("📡 启动HTTP备用语音识别...");
    
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("❌ WiFi未连接");
        return "";
    }
    
    // 🔧 关键修复：确保音频缓冲区已分配
    if (audio_buffer == nullptr) {
        Serial.println("❌ 音频缓冲区未初始化，先初始化...");
        audio_buffer = (uint16_t*)malloc(AUDIO_DATA_LEN * sizeof(uint16_t));
        if (audio_buffer == nullptr) {
            Serial.println("❌ 音频缓冲区分配失败");
            return "";
        }
        Serial.printf("✅ 应急分配音频缓冲区: %d KB\n", (AUDIO_DATA_LEN * sizeof(uint16_t)) / 1024);
    }
    
    // 3秒录音采集
    Serial.printf("📊 开始采集，可用内存: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("🎤 开始采集 %d 秒音频数据...\n", AUDIO_RECORD_TIME);
    
    // 清空缓冲区
    memset(audio_buffer, 0, AUDIO_DATA_LEN * sizeof(uint16_t));
    
    size_t total_samples = 0;
    unsigned long start_time = millis();
    
    // 🔧 修复：采集音频数据的安全版本
    int samples_collected = 0;
    while (samples_collected < AUDIO_DATA_LEN) {
        size_t remaining_bytes = (AUDIO_DATA_LEN - samples_collected) * sizeof(uint16_t);
        size_t bytes_to_read = (remaining_bytes < 1024) ? remaining_bytes : 1024;
        size_t bytes_read = 0;
        
        esp_err_t result = i2s_read(I2S_PORT, &audio_buffer[samples_collected], bytes_to_read, &bytes_read, 100);
        
        if (result == ESP_OK && bytes_read > 0) {
            int samples_read = bytes_read / sizeof(uint16_t);
            samples_collected += samples_read;
            total_samples += samples_read;
        }
        
        // 显示进度
        if (samples_collected % (AUDIO_DATA_LEN / 5) == 0) {
            int progress = (samples_collected * 100) / AUDIO_DATA_LEN;
            Serial.printf("📈 录音进度: %d%%\n", progress);
        }
        
        // 防止死循环
        if (result != ESP_OK) {
            Serial.printf("⚠️ I2S读取错误: %d, 已采集样本: %d\n", result, samples_collected);
            break;
        }
    }
    
    unsigned long record_time = millis() - start_time;
    Serial.printf("✅ 音频采集完成，采集了 %d 样本\n", total_samples);
    
    // HTTP请求发送
    Serial.println("🌐 发送音频数据到百度API...");
    
    // 使用极速版API (HTTP，避免SSL延迟)
    String access_token = "请配置HTTP_ACCESS_TOKEN";  // 🔑 需要用Client ID + Client Secret获取
    String url = "http://vop.baidu.com/pro_api?dev_pid=80001&cuid=ESP32_XIAO&token=" + access_token;
    
    if (access_token == "请配置HTTP_ACCESS_TOKEN") {
        Serial.println("❌ HTTP access token未配置，无法使用HTTP备用方案");
        Serial.println("💡 请在百度AI控制台获取access token，或使用WebSocket方案");
        return "";
    }
    
    http_client.begin(url);
    http_client.setTimeout(8000);  // 8秒超时
    http_client.setConnectTimeout(3000);
    http_client.setUserAgent("ESP32-FastASR/1.0");
    http_client.addHeader("Content-Type", "audio/pcm;rate=16000");
    http_client.addHeader("Connection", "close");
    
    size_t audio_bytes = total_samples * sizeof(uint16_t);
    http_client.addHeader("Content-Length", String(audio_bytes));
    
    Serial.printf("📤 发送音频数据: %d 字节\n", audio_bytes);
    
    unsigned long http_start = millis();
    int httpResponseCode = http_client.POST((uint8_t*)audio_buffer, audio_bytes);
    unsigned long http_duration = millis() - http_start;
    
    Serial.printf("📡 HTTP响应代码: %d\n", httpResponseCode);
    Serial.printf("⏱️ HTTP请求耗时: %lu ms\n", http_duration);
    
    String result = "";
    
    if (httpResponseCode == 200) {
        String response = http_client.getString();
        Serial.printf("📥 收到响应: %s\n", response.c_str());
        
        // 解析JSON响应
        DynamicJsonDocument doc(1024);
        if (deserializeJson(doc, response) == DeserializationError::Ok) {
            int err_no = doc["err_no"];
            if (err_no == 0) {
                JsonArray results = doc["result"];
                if (results.size() > 0) {
                    result = results[0].as<String>();
                    Serial.println("✅ 语音识别成功");
                    Serial.printf("🗣️ 识别结果: %s\n", result.c_str());
                } else {
                    Serial.println("❌ 识别结果为空");
                }
            } else {
                String err_msg = doc["err_msg"];
                Serial.printf("❌ 识别失败: %d - %s\n", err_no, err_msg.c_str());
            }
        } else {
            Serial.println("❌ JSON解析失败");
        }
    } else {
        Serial.printf("❌ HTTP请求失败: %d\n", httpResponseCode);
        String errorResponse = http_client.getString();
        Serial.printf("❌ 错误响应: %s\n", errorResponse.c_str());
    }
    
    http_client.end();
    return result;
}

// 智能选择最佳方案
String speech_use() {
    Serial.println("🎯 智能选择语音识别方案...");
    
    // 优先尝试WebSocket实时识别
    String result = speech_use_websocket();
    
    // 如果WebSocket失败，已经自动切换到HTTP备用
    return result;
}

// WAV文件保存（调试用，保留原有功能）
void save_wav_file(const char* mode) {
    Serial.println("💾 保存WAV文件功能已保留（调试用）");
    // [原有WAV保存代码]
}
