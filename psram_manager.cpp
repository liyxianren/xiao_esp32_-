#include "psram_manager.h"

// 全局PSRAM管理器实例
SimplePSRAM g_psram_manager;

// 初始化PSRAM工作区 - Linus式极简实现
bool SimplePSRAM::init() {
    Serial.println("🧠 初始化PSRAM管理器...");
    
    // 检查PSRAM是否可用
    if (!psramFound()) {
        Serial.println("❌ PSRAM未检测到，无法初始化");
        return false;
    }
    
    Serial.printf("✅ PSRAM检测成功，总容量: %d KB\n", ESP.getPsramSize() / 1024);
    Serial.printf("🆓 PSRAM可用容量: %d KB\n", ESP.getFreePsram() / 1024);
    
    // 检查可用PSRAM是否足够
    if (ESP.getFreePsram() < PSRAM_WORK_SIZE) {
        Serial.printf("⚠️ PSRAM可用空间不足，需要%d KB，可用%d KB\n", 
                     PSRAM_WORK_SIZE / 1024, ESP.getFreePsram() / 1024);
        return false;
    }
    
    // 一次性分配工作缓冲区 - 简单粗暴，没有复杂的池管理
    work_buffer = (uint8_t*)ps_malloc(PSRAM_WORK_SIZE);
    
    if (work_buffer == nullptr) {
        Serial.println("❌ PSRAM工作区分配失败");
        initialized = false;
        return false;
    }
    
    // 清零工作区 - 确保干净的初始状态
    memset(work_buffer, 0, PSRAM_WORK_SIZE);
    
    initialized = true;
    
    Serial.printf("✅ PSRAM管理器初始化成功\n");
    Serial.printf("📊 工作区布局:\n");
    Serial.printf("   BASE64区域: %d KB (0x%08X)\n", BASE64_AREA_SIZE / 1024, (uint32_t)get_base64_area());
    Serial.printf("   JSON区域:   %d KB (0x%08X)\n", JSON_AREA_SIZE / 1024, (uint32_t)get_json_area());
    
    return true;
}

// 清理函数 - 简单释放
void SimplePSRAM::cleanup() {
    if (work_buffer != nullptr) {
        free(work_buffer);  // ps_malloc分配的内存用free释放
        work_buffer = nullptr;
    }
    initialized = false;
    Serial.println("🧹 PSRAM管理器已清理");
}
