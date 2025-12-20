#include "photo_processor.h"
#include "camera.h"
#include "FS.h"
#include "SD.h"

// QWEN API配置（从qwen.h移植过来，避免依赖复杂文件）
#define QWEN_API_URL "https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions"
#define QWEN_API_KEY "sk-79361818913547559c64bc9804fb39d9"
#define QWEN_MODEL "qwen-vl-max-latest"

// 全局照片处理器实例
PhotoProcessor g_photo_processor;

// 初始化 - Linus式极简检查
bool PhotoProcessor::init() {
    Serial.println("📷 初始化照片处理器...");
    
    // 检查PSRAM管理器是否就绪
    if (!g_psram_manager.is_ready()) {
        Serial.println("❌ PSRAM管理器未就绪");
        return false;
    }
    
    // 检查相机是否初始化
    if (!camera_sign) {
        Serial.println("❌ 相机未初始化");
        return false;
    }
    
    // 检查WiFi连接
    wifi_connected = (WiFi.status() == WL_CONNECTED);
    if (!wifi_connected) {
        Serial.println("⚠️ WiFi未连接，仅可拍照保存");
    }
    
    Serial.println("✅ 照片处理器初始化成功");
    return true;
}

// 检查内存是否充足
bool PhotoProcessor::check_memory_available() {
    size_t free_heap = ESP.getFreeHeap();
    size_t free_psram = ESP.getFreePsram();

    // 降低阈值到30KB - HTTPS需要约16-20KB SSL缓冲区
    // 实际操作主要在PSRAM中进行，堆内存需求较小
    if (free_heap < 30000) {
        Serial.printf("⚠️ 堆内存不足: %d KB (需要至少30KB)\n", free_heap / 1024);
        return false;
    }

    if (!g_psram_manager.is_ready()) {
        Serial.println("❌ PSRAM工作区不可用");
        return false;
    }

    Serial.printf("💾 内存检查通过: 堆=%dKB, PSRAM=%dKB\n", free_heap / 1024, free_psram / 1024);
    return true;
}

// 极简BASE64编码 - 直接在PSRAM中操作，零拷贝
size_t PhotoProcessor::encode_to_base64_direct(const uint8_t* src, size_t src_len, uint8_t* dst, size_t dst_max) {
    // 一次性编码 - 不要分块，不要复杂的流式处理
    size_t actual_len = 0;
    int ret = mbedtls_base64_encode(dst, dst_max, &actual_len, src, src_len);
    
    if (ret == 0) {
        dst[actual_len] = '\0';  // 添加字符串结束符
        Serial.printf("✅ BASE64编码完成: %d → %d 字节\n", src_len, actual_len);
        return actual_len;
    }
    
    Serial.printf("❌ BASE64编码失败，错误代码: %d\n", ret);
    return 0;
}

// Linus式极简JSON构建 - 使用PSRAM避免堆内存不足
String PhotoProcessor::build_qwen_json_simple(const char* base64_data, const String& question) {
    // 转义问题文本中的特殊字符
    String escaped_question = question;
    escaped_question.replace("\\", "\\\\");
    escaped_question.replace("\"", "\\\"");
    escaped_question.replace("\n", "\\n");
    escaped_question.replace("\r", "\\r");
    
    // 获取PSRAM JSON构建区域
    uint8_t* json_area = g_psram_manager.get_json_area();
    size_t json_area_size = g_psram_manager.get_json_area_size();
    
    // 直接在PSRAM中构建JSON字符串，避免String类的内存分配
    char* json_buffer = (char*)json_area;
    
    // 构建JSON - 分段写入，避免大字符串拼接
    int pos = 0;
    
    // JSON开头
    pos += snprintf(json_buffer + pos, json_area_size - pos,
                   "{\"model\":\"%s\",\"messages\":[", QWEN_MODEL);
    
    // 专业的盲人视觉辅助提示词
    pos += snprintf(json_buffer + pos, json_area_size - pos,
                   "{\"role\":\"system\",\"content\":[{\"type\":\"text\",\"text\":\"你是专业的盲人视觉辅助AI。请详细描述图像中的所有物体、颜色、位置关系和空间布局。用户拍摄的图片位置就是用户所站的位置，优先回答用户的具体问题，用清晰的方位词描述物品位置。即使图像不够清晰也要尽力分析可见内容，帮助视觉障碍用户理解环境。并且回答字数控制在30字以内\"}]},");
    
    // user消息开头
    pos += snprintf(json_buffer + pos, json_area_size - pos,
                   "{\"role\":\"user\",\"content\":[{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/jpeg;base64,");
    
    // BASE64数据（直接memcpy，避免字符串拼接）
    size_t base64_len = strlen(base64_data);
    if (pos + base64_len < json_area_size - 200) {  // 预留200字节给结尾
        memcpy(json_buffer + pos, base64_data, base64_len);
        pos += base64_len;
    } else {
        Serial.println("❌ PSRAM JSON区域不足");
        return "";
    }
    
    // JSON结尾 - 增强用户问题的上下文
    String enhanced_question = "用户问题：" + escaped_question + 
                              " (请基于图像内容详细回答，包括物体位置、颜色、数量等具体信息)";
    
    pos += snprintf(json_buffer + pos, json_area_size - pos,
                   "\"}},{\"type\":\"text\",\"text\":\"%s\"}]}],\"max_tokens\":1200}",
                   enhanced_question.c_str());
    
    // 确保字符串结束
    json_buffer[pos] = '\0';
    
    Serial.printf("🔍 PSRAM构建JSON长度: %d 字节\n", pos);
    Serial.printf("💾 剩余堆内存: %d 字节\n", ESP.getFreeHeap());
    
    // 直接发送PSRAM中的JSON数据，避免堆内存拷贝
    String result = send_qwen_request_from_psram(json_buffer, pos);
    return result;
}

// 极简HTTP发送 - 处理大数据传输的内存问题
String PhotoProcessor::send_qwen_request_direct(const String& json_payload) {
    if (!wifi_connected || WiFi.status() != WL_CONNECTED) {
        return "WiFi未连接";
    }
    
    Serial.printf("🌐 发送QWEN请求，数据大小: %d 字节\n", json_payload.length());
    Serial.printf("💾 当前可用堆内存: %d 字节\n", ESP.getFreeHeap());
    
    // 检查内存是否足够
    if (json_payload.length() > ESP.getFreeHeap() * 0.8) {
        Serial.println("❌ JSON数据过大，堆内存不足");
        return "内存不足，图片过大";
    }
    
    // 增加超时时间，处理大数据传输
    http_client.setTimeout(45000);  // 45秒超时，足够传输大数据
    
    if (!http_client.begin(QWEN_API_URL)) {
        return "HTTP初始化失败";
    }
    
    // 设置请求头
    http_client.addHeader("Content-Type", "application/json");
    http_client.addHeader("Authorization", "Bearer " + String(QWEN_API_KEY));
    
    // 发送POST请求
    int response_code = http_client.POST(json_payload);
    String response = http_client.getString();
    http_client.end();
    
    if (response_code == 200) {
        // 简单解析JSON响应 - 不用复杂的ArduinoJson
        int content_start = response.indexOf("\"content\":\"");
        if (content_start >= 0) {
            content_start += 11;  // 跳过 "content":"
            int content_end = response.indexOf("\"", content_start);
            if (content_end > content_start) {
                String result = response.substring(content_start, content_end);
                Serial.println("✅ QWEN分析成功");
                return result;
            }
        }
        
        Serial.println("⚠️ 响应格式解析失败");
        Serial.printf("📄 完整响应: %s\n", response.c_str());
        return "响应解析失败";
    }
    
    Serial.printf("❌ HTTP请求失败，状态码: %d\n", response_code);
    Serial.printf("📄 错误响应内容: %s\n", response.c_str());
    
    // 尝试解析错误信息
    if (response.indexOf("error") >= 0) {
        int error_start = response.indexOf("\"message\":\"");
        if (error_start >= 0) {
            error_start += 11;
            int error_end = response.indexOf("\"", error_start);
            if (error_end > error_start) {
                String error_msg = response.substring(error_start, error_end);
                return "API错误: " + error_msg;
            }
        }
    }
    
    return "请求失败: " + String(response_code);
}

// 直接从PSRAM发送JSON - Linus式终极优化，零堆内存拷贝
String PhotoProcessor::send_qwen_request_from_psram(const char* json_data, size_t json_length) {
    if (!wifi_connected || WiFi.status() != WL_CONNECTED) {
        return "WiFi未连接";
    }

    Serial.printf("🚀 直接从PSRAM发送，数据大小: %d 字节\n", json_length);
    Serial.printf("💾 当前可用堆内存: %d 字节\n", ESP.getFreeHeap());

    // 检查PSRAM数据完整性
    if (json_data == nullptr) {
        Serial.println("❌ PSRAM JSON数据指针为空");
        return "PSRAM数据错误";
    }

    if (json_length == 0) {
        Serial.println("❌ JSON数据长度为0");
        return "JSON数据为空";
    }

    Serial.println("🔧 开始HTTP客户端设置...");

    // 确保之前的连接已关闭，释放SSL缓冲区
    http_client.end();

    // 增加超时时间，处理大数据传输
    http_client.setTimeout(45000);
    http_client.setReuse(false);  // 禁用连接复用，确保每次都完全释放
    Serial.println("✅ HTTP超时设置完成");

    Serial.printf("🌐 尝试连接URL: %s\n", QWEN_API_URL);
    if (!http_client.begin(QWEN_API_URL)) {
        Serial.println("❌ HTTP客户端初始化失败");
        return "HTTP初始化失败";
    }
    Serial.println("✅ HTTP客户端初始化成功");

    // 设置请求头
    http_client.addHeader("Content-Type", "application/json");
    http_client.addHeader("Authorization", "Bearer " + String(QWEN_API_KEY));

    // 直接发送PSRAM中的数据，避免String拷贝
    int response_code = http_client.POST((uint8_t*)json_data, json_length);
    String response = http_client.getString();
    http_client.end();

    // 强制释放SSL连接资源
    delay(10);
    
    Serial.printf("💾 发送后堆内存: %d 字节\n", ESP.getFreeHeap());
    
    if (response_code == 200) {
        // 简单解析JSON响应
        int content_start = response.indexOf("\"content\":\"");
        if (content_start >= 0) {
            content_start += 11;
            int content_end = response.indexOf("\"", content_start);
            if (content_end > content_start) {
                String result = response.substring(content_start, content_end);
                Serial.println("✅ PSRAM直发成功，QWEN分析完成");
                return result;
            }
        }
        
        Serial.println("⚠️ 响应格式解析失败");
        Serial.printf("📄 完整响应: %s\n", response.c_str());
        return "响应解析失败";
    }
    
    Serial.printf("❌ HTTP请求失败，状态码: %d\n", response_code);
    Serial.printf("📄 错误响应内容: %s\n", response.c_str());
    
    // 尝试解析错误信息
    if (response.indexOf("error") >= 0) {
        int error_start = response.indexOf("\"message\":\"");
        if (error_start >= 0) {
            error_start += 11;
            int error_end = response.indexOf("\"", error_start);
            if (error_end > error_start) {
                String error_msg = response.substring(error_start, error_end);
                return "API错误: " + error_msg;
            }
        }
    }
    
    return "请求失败: " + String(response_code);
}

// 核心函数：拍照并分析 - 体现"好品味"的精髓
// 一个函数搞定所有事情，没有复杂的异步管理，没有临时文件
String PhotoProcessor::capture_and_analyze(const String& question, bool save_to_sd, const char* filename) {
    Serial.println("📸 开始拍照和分析流程...");
    unsigned long start_time = millis();
    
    // 1. 内存检查
    if (!check_memory_available()) {
        return "内存不足";
    }
    
    // 2. 获取相机帧缓冲区 - 已经在PSRAM中
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        Serial.println("❌ 相机拍照失败");
        return "相机错误";
    }
    
    Serial.printf("📷 拍照成功，图片大小: %u 字节\n", fb->len);
    
    // 3. 保存到SD卡（始终保存，便于质量检查）
    if (sd_sign) {
        if (save_to_sd && filename) {
            writeFile(SD, filename, fb->buf, fb->len);
            Serial.printf("💾 原图已保存: %s (大小: %d 字节)\n", filename, fb->len);
            
            // 检查文件是否真的保存成功
            File checkFile = SD.open(filename);
            if (checkFile) {
                Serial.printf("✅ 图片文件验证成功，SD卡实际大小: %d 字节\n", checkFile.size());
                checkFile.close();
            } else {
                Serial.printf("❌ 图片文件验证失败: %s\n", filename);
            }
        }
        
        // 额外保存一个带时间戳的备份文件，便于质量对比
        char backup_filename[64];
        unsigned long timestamp = millis();
        snprintf(backup_filename, sizeof(backup_filename), "/backup_img_%lu.jpg", timestamp);
        writeFile(SD, backup_filename, fb->buf, fb->len);
        Serial.printf("📸 备份图片已保存: %s\n", backup_filename);
        
    } else {
        Serial.println("⚠️ SD卡不可用，图片未保存");
    }
    
    String result = "分析失败";
    
    // 4. 如果有WiFi连接，进行QWEN分析
    if (wifi_connected && WiFi.status() == WL_CONNECTED) {
        // 获取PSRAM工作区
        uint8_t* base64_area = g_psram_manager.get_base64_area();
        size_t base64_max_size = g_psram_manager.get_base64_area_size();
        
        // 直接在PSRAM中进行BASE64编码
        size_t base64_len = encode_to_base64_direct(fb->buf, fb->len, base64_area, base64_max_size);
        
        if (base64_len > 0) {
            // 直接在PSRAM中构建并发送JSON，零堆内存占用
            result = build_qwen_json_simple((char*)base64_area, question);
        } else {
            result = "BASE64编码失败";
        }
    } else {
        result = "WiFi未连接，仅保存照片";
    }
    
    // 5. 释放相机帧缓冲区
    esp_camera_fb_return(fb);
    
    unsigned long total_time = millis() - start_time;
    Serial.printf("⏱️ 总处理时间: %lu ms\n", total_time);
    
    return result;
}

// 只分析不保存的版本
String PhotoProcessor::analyze_image_from_camera(const String& question) {
    return capture_and_analyze(question, false, nullptr);
}

// 只保存不分析的版本
bool PhotoProcessor::save_photo_to_sd(const char* filename) {
    if (!filename || !sd_sign) {
        return false;
    }
    
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        return false;
    }
    
    writeFile(SD, filename, fb->buf, fb->len);
    esp_camera_fb_return(fb);
    
    return true;
}

// 检查系统是否就绪
bool PhotoProcessor::is_ready() {
    return g_psram_manager.is_ready() && camera_sign;
}

// 打印状态信息
void PhotoProcessor::print_status() {
    Serial.println("📊 照片处理器状态:");
    Serial.printf("   PSRAM就绪: %s\n", g_psram_manager.is_ready() ? "是" : "否");
    Serial.printf("   相机就绪: %s\n", camera_sign ? "是" : "否");
    Serial.printf("   SD卡就绪: %s\n", sd_sign ? "是" : "否");
    Serial.printf("   WiFi连接: %s\n", (WiFi.status() == WL_CONNECTED) ? "是" : "否");
    Serial.printf("   堆内存: %d KB\n", ESP.getFreeHeap() / 1024);
    Serial.printf("   PSRAM: %d KB\n", ESP.getFreePsram() / 1024);
}

// SD卡文件管理 - 显示所有保存的图片和音频文件
void PhotoProcessor::list_sd_files() {
    if (!sd_sign) {
        Serial.println("❌ SD卡不可用");
        return;
    }
    
    Serial.println("📂 SD卡文件列表:");
    File root = SD.open("/");
    if (!root) {
        Serial.println("❌ 无法打开SD卡根目录");
        return;
    }
    
    int imageCount = 0;
    int audioCount = 0;
    int backupImageCount = 0;
    int backupAudioCount = 0;
    size_t totalSize = 0;
    
    File file = root.openNextFile();
    while (file) {
        String fileName = file.name();
        size_t fileSize = file.size();
        totalSize += fileSize;
        
        if (fileName.endsWith(".jpg") || fileName.endsWith(".JPG")) {
            if (fileName.startsWith("/backup_img_")) {
                backupImageCount++;
                Serial.printf("   📸 备份图片: %s (%.1f KB)\n", fileName.c_str(), fileSize / 1024.0);
            } else {
                imageCount++;
                Serial.printf("   🖼️ 图片: %s (%.1f KB)\n", fileName.c_str(), fileSize / 1024.0);
            }
        } else if (fileName.endsWith(".wav") || fileName.endsWith(".WAV")) {
            if (fileName.startsWith("/backup_audio_")) {
                backupAudioCount++;
                Serial.printf("   🎙️ 备份音频: %s (%.1f KB)\n", fileName.c_str(), fileSize / 1024.0);
            } else {
                audioCount++;
                Serial.printf("   🎵 音频: %s (%.1f KB)\n", fileName.c_str(), fileSize / 1024.0);
            }
        }
        
        file.close();
        file = root.openNextFile();
    }
    root.close();
    
    Serial.printf("📊 统计信息:\n");
    Serial.printf("   图片文件: %d 个 | 备份图片: %d 个\n", imageCount, backupImageCount);
    Serial.printf("   音频文件: %d 个 | 备份音频: %d 个\n", audioCount, backupAudioCount);
    Serial.printf("   总文件大小: %.2f MB\n", totalSize / (1024.0 * 1024.0));
    
    // 显示SD卡容量信息
    uint64_t cardSize = SD.cardSize() / (1024 * 1024);
    uint64_t usedSpace = SD.usedBytes() / (1024 * 1024);
    Serial.printf("💾 SD卡容量: %llu MB | 已用: %llu MB | 剩余: %llu MB\n", 
                  cardSize, usedSpace, cardSize - usedSpace);
}

// 清理旧的备份文件，保持SD卡空间
void PhotoProcessor::cleanup_old_backups() {
    if (!sd_sign) {
        Serial.println("❌ SD卡不可用");
        return;
    }
    
    Serial.println("🧹 清理旧备份文件...");
    
    File root = SD.open("/");
    if (!root) {
        Serial.println("❌ 无法打开SD卡根目录");
        return;
    }
    
    int deletedCount = 0;
    unsigned long currentTime = millis();
    const unsigned long OLD_FILE_THRESHOLD = 3600000; // 1小时 = 3600000毫秒
    
    File file = root.openNextFile();
    while (file) {
        String fileName = file.name();
        
        // 检查是否是备份文件
        if (fileName.startsWith("/backup_img_") || fileName.startsWith("/backup_audio_")) {
            // 从文件名中提取时间戳
            int underscorePos = fileName.lastIndexOf('_');
            int dotPos = fileName.lastIndexOf('.');
            if (underscorePos > 0 && dotPos > underscorePos) {
                String timestampStr = fileName.substring(underscorePos + 1, dotPos);
                unsigned long fileTimestamp = timestampStr.toInt();
                
                // 如果文件超过1小时就删除
                if (currentTime - fileTimestamp > OLD_FILE_THRESHOLD) {
                    file.close();
                    if (SD.remove(fileName.c_str())) {
                        Serial.printf("🗑️ 已删除旧备份: %s\n", fileName.c_str());
                        deletedCount++;
                    }
                    file = root.openNextFile();
                    continue;
                }
            }
        }
        
        file.close();
        file = root.openNextFile();
    }
    root.close();
    
    Serial.printf("✅ 清理完成，删除了 %d 个旧备份文件\n", deletedCount);
}

// 清理
void PhotoProcessor::cleanup() {
    http_client.end();
    Serial.println("🧹 照片处理器已清理");
}
