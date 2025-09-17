#include "baidu.h"
#include "camera.h"
#include "photo_processor.h"
#include "psram_manager.h"
#include "tts.h"
#include <WiFi.h>
#include "FS.h"
#include "SD.h"

// 按钮引脚定义
#define button_pwr D6
#define button_signal D5

// WiFi凭据定义
const char* ssid = "SCF-XIAOMI";     // 请替换为您的WiFi名称
const char* password = "scf888888"; // 请替换为您的WiFi密码

// 按钮状态变量
bool lastButtonState = HIGH;
bool buttonPressed = false;

// Linus式简洁状态管理 - 消除所有复杂的异步状态
bool system_ready = false;
bool processing_photo = false;

// 定期清理计时器
unsigned long last_cleanup_time = 0;
const unsigned long CLEANUP_INTERVAL = 1800000; // 30分钟 = 1800000毫秒

// 串口测试模式
bool serial_test_mode = false;
unsigned long last_test_time = 0;



void setup() {
  Serial.begin(115200);
  Serial.println("🚀 盲人视觉辅助系统启动");
  
  // WiFi连接
  WiFi.begin(ssid, password);
  
  int wifi_attempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifi_attempts < 20) {
    delay(1000);
    Serial.print(".");
    wifi_attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n✅ WiFi已连接: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\n⚠️ WiFi连接失败");
  }
  
  // 初始化PSRAM管理器 - 新的简洁系统
  if (!g_psram_manager.init()) {
    Serial.println("❌ PSRAM管理器初始化失败");
    while(1) { delay(1000); }
  }
  
  // 初始化相机系统
  camerainit();
  
  // 初始化语音系统
  speechinit();
  
  // 初始化照片处理器 - 替代复杂的AsyncManager
  if (!g_photo_processor.init()) {
    Serial.println("❌ 照片处理器初始化失败");
    while(1) { delay(1000); }
  }
  
  // 初始化TTS模块
  tts_init();
  
  // 初始化按钮引脚
  pinMode(button_pwr, OUTPUT);
  pinMode(button_signal, INPUT);
  digitalWrite(button_pwr, HIGH);
  
  system_ready = true;
  Serial.println("✅ 系统初始化完成");
  g_photo_processor.print_status();
}

void loop() {
  // Linus式极简主循环 - 消除所有不必要的复杂性
  
  if (!system_ready) {
    delay(100);
    return;
  }
  
  // 处理串口命令
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    
    if (command.equalsIgnoreCase("list") || command.equalsIgnoreCase("ls")) {
      Serial.println("📂 显示SD卡文件列表...");
      g_photo_processor.list_sd_files();
    } else if (command.equalsIgnoreCase("clean") || command.equalsIgnoreCase("cleanup")) {
      Serial.println("🧹 清理旧备份文件...");
      g_photo_processor.cleanup_old_backups();
    } else if (command.equalsIgnoreCase("status")) {
      Serial.println("📊 显示系统状态...");
      g_photo_processor.print_status();
    } else if (command.equalsIgnoreCase("wstest")) {
      Serial.println("🧪 开始WebSocket协议测试...");
      String result = speech_use_websocket_test();
      if (result.length() > 0) {
        Serial.printf("✅ WebSocket测试结果: %s\n", result.c_str());
      } else {
        Serial.println("❌ WebSocket测试无响应");
      }
    } else if (command.equalsIgnoreCase("testserial")) {
      Serial.println("🔧 启动串口测试模式 - 持续发送'test'");
      Serial.println("💡 输入'stop'命令停止测试");
      serial_test_mode = true;
      last_test_time = 0;
    } else if (command.equalsIgnoreCase("stop")) {
      if (serial_test_mode) {
        Serial.println("⏹️ 串口测试模式已停止");
        serial_test_mode = false;
      } else {
        Serial.println("ℹ️ 串口测试模式未运行");
      }
    } else if (command.equalsIgnoreCase("help")) {
      Serial.println("📋 可用串口命令:");
      Serial.println("   list/ls      - 显示SD卡文件列表");
      Serial.println("   clean        - 清理旧备份文件");
      Serial.println("   status       - 显示系统状态");
      Serial.println("   wstest       - WebSocket协议测试（合成音频）");
      Serial.println("   testserial   - 启动串口测试模式");
      Serial.println("   stop         - 停止串口测试模式");
      Serial.println("   help         - 显示此帮助信息");
    } else if (command.length() > 0) {
      Serial.printf("❓ 未知命令: %s (输入 help 查看可用命令)\n", command.c_str());
    }
  }
  
  // 按钮检测逻辑 - 保持简单的防抖
  digitalWrite(button_pwr, HIGH);
  bool currentButtonState = digitalRead(button_signal);
  
  // 检测按钮按下（从HIGH到LOW的转换）
  if (lastButtonState == HIGH && currentButtonState == LOW && !buttonPressed && !processing_photo) {
    delay(30);  // 简单防抖
    
    // 再次确认按钮状态
    if (digitalRead(button_signal) == LOW) {
      buttonPressed = true;
      processing_photo = true;
      
      Serial.println("🔘 开始处理...");
      
      // 生成文件名
      char filename[32];
      sprintf(filename, "/image%d.jpg", imageCount);
      
      // 核心处理 - 一个函数搞定所有事情
      String speechResult = "";
      
      // 语音识别
      if (WiFi.status() == WL_CONNECTED) {
        speechResult = speech_use();
        Serial.printf("🗣️  识别: %s\n", speechResult.c_str());
      }
      
      // 拍照和分析 - 使用新的简洁系统
      String analysisResult;
      if (speechResult.length() > 0 && speechResult != "识别失败" && speechResult != "WiFi未连接" && speechResult != "音频质量不足") {
        // 有语音输入，进行智能分析
        analysisResult = g_photo_processor.capture_and_analyze(speechResult, true, filename);
      } else {
        // 没有语音输入，使用默认问题
        analysisResult = g_photo_processor.capture_and_analyze("请描述这张图片中的内容", true, filename);
      }
      
      Serial.printf("📷 结果: %s\n", analysisResult.c_str());
      
      // TTS播报结果 - 使用完整的QWEN→TTS流程
      if (analysisResult.length() > 0 && analysisResult != "分析失败") {
        Serial.println("🔊 开始TTS播报...");
        bool tts_success = process_qwen_to_tts(analysisResult);
        if (tts_success) {
          Serial.println("✅ TTS播报启动成功");
        } else {
          Serial.println("❌ TTS播报启动失败");
        }
      }
      
      imageCount++;  // 更新图片计数
      processing_photo = false;
      
      Serial.println("✅ 处理完成\n");
    }
  }
  
  // 按钮释放检测
  if (lastButtonState == LOW && currentButtonState == HIGH && buttonPressed) {
    buttonPressed = false;
  }
  
  lastButtonState = currentButtonState;
  
  // 处理TTS模块
  tts_process();
  
  // 处理真实串口TTS功能
  tts_process_serial();
  
  // 定期自动清理旧备份文件（每30分钟）
  unsigned long current_time = millis();
  if (current_time - last_cleanup_time > CLEANUP_INTERVAL) {
    Serial.println("⏰ 定期清理旧备份文件...");
    g_photo_processor.cleanup_old_backups();
    last_cleanup_time = current_time;
  }
  
  // 串口测试模式 - 持续发送"test"
  if (serial_test_mode) {
    if (current_time - last_test_time >= 500) { // 每500ms发送一次，测试更明显
      Serial.println("test");
      last_test_time = current_time;
    }
  }
  
  // 简单循环延时
  delay(20);
}

// Linus式简化版本 - 删除所有复杂的测试和调试函数
// "The best code is no code at all" - Linus Torvalds

// 简单的状态查询函数（如果需要调试）
void print_system_status() {
  if (g_photo_processor.is_ready()) {
    g_photo_processor.print_status();
  } else {
    Serial.println("❌ 系统未就绪");
  }
}
