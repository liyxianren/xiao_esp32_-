#ifndef PSRAM_MANAGER_H
#define PSRAM_MANAGER_H

#include <Arduino.h>

// Linus式极简PSRAM管理器 - 消除所有不必要的复杂性
class SimplePSRAM {
private:
    static constexpr size_t PSRAM_WORK_SIZE = 6 * 1024 * 1024;  // 6MB工作区
    uint8_t* work_buffer;
    bool initialized;
    
    // 内存布局设计（固定布局，避免动态分配的复杂性）
    static constexpr size_t BASE64_AREA_SIZE = 4 * 1024 * 1024;  // 4MB BASE64编码区
    static constexpr size_t JSON_AREA_SIZE = 2 * 1024 * 1024;    // 2MB JSON构建区
    
public:
    SimplePSRAM() : work_buffer(nullptr), initialized(false) {}
    
    // 初始化 - 简单粗暴，一次性分配6MB PSRAM
    bool init();
    
    // 获取BASE64编码工作区 - 直接返回预分配区域
    uint8_t* get_base64_area() { return work_buffer; }
    size_t get_base64_area_size() { return BASE64_AREA_SIZE; }
    
    // 获取JSON构建工作区 - 4MB偏移处
    uint8_t* get_json_area() { return work_buffer + BASE64_AREA_SIZE; }
    size_t get_json_area_size() { return JSON_AREA_SIZE; }
    
    // 检查是否初始化成功
    bool is_ready() { return initialized && (work_buffer != nullptr); }
    
    // 获取可用内存信息
    size_t get_total_size() { return PSRAM_WORK_SIZE; }
    
    // 清理函数
    void cleanup();
};

// 全局PSRAM管理器实例
extern SimplePSRAM g_psram_manager;

#endif // PSRAM_MANAGER_H
