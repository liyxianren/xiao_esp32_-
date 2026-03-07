#ifndef PHOTO_PROCESSOR_H
#define PHOTO_PROCESSOR_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "esp_camera.h"
#include "mbedtls/base64.h"
#include "psram_manager.h"

// Linus式极简照片处理器 - 消除所有不必要的复杂性
// 替代复杂的AsyncManager，用简单直接的方式处理照片
class PhotoProcessor {
private:
    HTTPClient http_client;
    bool wifi_connected;
    
    // 极简BASE64编码器 - 直接在PSRAM中操作，零拷贝
    size_t encode_to_base64_direct(const uint8_t* src, size_t src_len, uint8_t* dst, size_t dst_max);
    
    // 极简JSON构建器 - 字符串拼接，不用复杂的ArduinoJson
    String build_qwen_json_simple(const char* base64_data, const String& question);
    
    // 极简HTTP发送 - 直接发送，不要流式传输复杂性
    String send_qwen_request_direct(const String& json_payload);
    
    // 直接从PSRAM发送JSON，避免堆内存拷贝 - Linus式终极优化
    String send_qwen_request_from_psram(const char* json_data, size_t json_length);
    
    // 内存使用检查
    bool check_memory_available();
    
public:
    PhotoProcessor() : wifi_connected(false) {}
    
    // 初始化 - 简单检查
    bool init();
    
    // 核心函数：拍照并分析 - 一个函数搞定所有事情
    // 这是整个系统最重要的函数，体现"好品味"的精髓
    String capture_and_analyze(const String& question, bool save_to_sd = false, const char* filename = nullptr);
    
    // 可选的分离功能（如果需要单独使用）
    String analyze_image_from_camera(const String& question);
    bool save_photo_to_sd(const char* filename);
    
    // 系统状态查询
    bool is_ready();
    void print_status();
    
    // SD卡文件管理
    void list_sd_files();              // 显示SD卡上的所有图片和音频文件
    void cleanup_old_backups();        // 清理旧的备份文件，释放空间
    
    // 清理
    void cleanup();
};

// 全局照片处理器实例
extern PhotoProcessor g_photo_processor;

#endif // PHOTO_PROCESSOR_H
