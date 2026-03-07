#include "baidu.h"
#include "camera.h"
#include "photo_processor.h"
#include "psram_manager.h"
#include "tts.h"
#include "secrets.h"
#include <WiFi.h>
#include "FS.h"
#include "SD.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"

// 按钮引脚定义
#define button_pwr D6
#define button_signal D5
static constexpr gpio_num_t BUTTON_PWR_GPIO = GPIO_NUM_43;
static constexpr gpio_num_t BUTTON_WAKE_GPIO = GPIO_NUM_6;

// WiFi凭据定义
const char* ssid = WIFI_SSID;         // 请在 secrets.h 中配置WiFi名称
const char* password = WIFI_PASSWORD; // 请在 secrets.h 中配置WiFi密码

// 按钮状态变量
bool lastButtonState = HIGH;
bool buttonPressed = false;

// Linus式简洁状态管理 - 消除所有复杂的异步状态
bool system_ready = false;
bool processing_photo = false;

// 定期清理计时器
unsigned long last_cleanup_time = 0;
const unsigned long CLEANUP_INTERVAL = 1800000; // 30分钟 = 1800000毫秒
const unsigned long IDLE_SLEEP_TIMEOUT = 60000; // 60秒无操作后休眠

bool wake_triggered_by_button = false;
unsigned long last_activity_time = 0;

static bool isValidSpeechResult(const String& speechResult) {
  return speechResult.length() > 0 &&
         speechResult != "识别失败" &&
         speechResult != "WiFi未连接" &&
         speechResult != "音频质量不足" &&
         speechResult != "HTTP初始化失败";
}

static void speakStage(const String& text, unsigned long waitMs = 0) {
  Serial.printf("🔊 %s\n", text.c_str());
  tts_speak(text, waitMs);
}

static void markActivity() {
  last_activity_time = millis();
}

static bool isButtonPressedNow() {
  return digitalRead(button_signal) == LOW;
}

static size_t countVisibleChars(const String& text) {
  size_t count = 0;
  for (size_t i = 0; i < text.length(); ++i) {
    uint8_t c = static_cast<uint8_t>(text[i]);
    if ((c & 0xC0) != 0x80) {
      count++;
    }
  }
  return count;
}

static unsigned long estimateSpeechPlaybackMs(const String& text) {
  unsigned long estimated = 1500 + static_cast<unsigned long>(countVisibleChars(text)) * 220;
  if (estimated < 1800) {
    return 1800;
  }
  if (estimated > 9000) {
    return 9000;
  }
  return estimated;
}

static void printWakeupReason() {
  esp_sleep_wakeup_cause_t wakeupCause = esp_sleep_get_wakeup_cause();
  switch (wakeupCause) {
    case ESP_SLEEP_WAKEUP_EXT0:
      Serial.println("⏰ 从深度休眠唤醒: 按钮(EXT0)");
      break;
    case ESP_SLEEP_WAKEUP_EXT1:
      Serial.println("⏰ 从深度休眠唤醒: 按钮(EXT1)");
      break;
    case ESP_SLEEP_WAKEUP_TIMER:
      Serial.println("⏰ 从深度休眠唤醒: 定时器");
      break;
    default:
      Serial.printf("🔄 常规启动，唤醒原因代码: %d\n", wakeupCause);
      break;
  }
}

static void restoreButtonPinsAfterWakeup() {
  esp_sleep_wakeup_cause_t wakeupCause = esp_sleep_get_wakeup_cause();
  if (wakeupCause == ESP_SLEEP_WAKEUP_EXT0 || wakeupCause == ESP_SLEEP_WAKEUP_EXT1) {
    rtc_gpio_deinit(BUTTON_WAKE_GPIO);
  }

  pinMode(button_pwr, OUTPUT);
  digitalWrite(button_pwr, HIGH);
  pinMode(button_signal, INPUT_PULLUP);

  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(BUTTON_PWR_GPIO);
}

static void shutdownWireless() {
  if (WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }
}

static void enterDeepSleep(const char* reason) {
  Serial.printf("😴 准备进入深度休眠: %s\n", reason);

  unsigned long releaseStart = millis();
  while (isButtonPressedNow() && millis() - releaseStart < 1500) {
    delay(10);
  }

  shutdownWireless();

  digitalWrite(button_pwr, HIGH);
  esp_err_t holdResult = gpio_hold_en(BUTTON_PWR_GPIO);
  if (holdResult != ESP_OK) {
    Serial.printf("⚠️ D6 保持失败，按钮模块深睡唤醒可能不稳定: %d\n", holdResult);
  }
  gpio_deep_sleep_hold_en();

  rtc_gpio_pullup_en(BUTTON_WAKE_GPIO);
  rtc_gpio_pulldown_dis(BUTTON_WAKE_GPIO);
  esp_sleep_enable_ext0_wakeup(BUTTON_WAKE_GPIO, 0);

  Serial.println("😴 已配置 D5 按钮唤醒，进入 Deep Sleep");
  Serial.flush();
  delay(20);
  esp_deep_sleep_start();
}

static void runCaptureFlow(const char* triggerSource) {
  buttonPressed = true;
  processing_photo = true;
  markActivity();

  Serial.printf("🔘 触发来源: %s，开始处理...\n", triggerSource);
  
  char filename[32];
  sprintf(filename, "/image%d.jpg", imageCount);
  
  String speechResult = "";
  if (WiFi.status() == WL_CONNECTED) {
    speakStage("开始录音，请说出您的问题", 1800);
    Serial.println("🎤 开始语音识别...");
    speechResult = speech_use();
    Serial.printf("🎤 语音识别结果: %s\n", speechResult.c_str());
    speakStage("录音完成，开始拍照", 1200);
  } else {
    speakStage("网络未连接，开始拍照", 1000);
  }
  
  String question = "请描述这张图片中的内容";
  if (isValidSpeechResult(speechResult)) {
    question = speechResult;
  } else if (WiFi.status() == WL_CONNECTED) {
    Serial.println("⚠️ 语音识别不可用，改用默认问题继续分析");
  }

  Serial.println("📷 开始拍照和分析...");
  String analysisResult = g_photo_processor.capture_and_analyze(question, true, filename);
  Serial.printf("🤖 分析结果: %s\n", analysisResult.c_str());

  String finalSpeech = analysisResult;
  if (finalSpeech.length() == 0 || finalSpeech == "分析失败") {
    finalSpeech = "分析失败，请重试";
  }

  shutdownWireless();
  tts_speak(finalSpeech, estimateSpeechPlaybackMs(finalSpeech));

  imageCount++;
  processing_photo = false;
  markActivity();

  Serial.println("✅ 处理完成，准备休眠\n");
  enterDeepSleep("识别完成");
}



void setup() {
  Serial.begin(115200);
  Serial.println("🚀 盲人视觉辅助系统启动 - Linus式简洁版本");
  printWakeupReason();

  wake_triggered_by_button = (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0 ||
                              esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1);
  restoreButtonPinsAfterWakeup();

  // 先初始化TTS，确保从深睡唤醒后尽快给出语音反馈
  tts_init();
  if (wake_triggered_by_button) {
    tts_speak("系统唤醒，正在准备", 1200);
  }
  
  // 初始化WiFi连接
  Serial.println("📡 连接WiFi...");
  WiFi.begin(ssid, password);
  
  int wifi_attempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifi_attempts < 20) {
    delay(1000);
    Serial.print(".");
    wifi_attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n✅ WiFi连接成功: %s\n", WiFi.localIP().toString().c_str());
    WiFi.setSleep(true);
    Serial.println("📡 已启用 WiFi Modem Sleep");
  } else {
    Serial.println("\n⚠️ WiFi连接失败，仅支持拍照保存功能");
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
  
  system_ready = true;
  markActivity();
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
    markActivity();
    
    if (command.equalsIgnoreCase("list") || command.equalsIgnoreCase("ls")) {
      Serial.println("📂 显示SD卡文件列表...");
      g_photo_processor.list_sd_files();
    } else if (command.equalsIgnoreCase("clean") || command.equalsIgnoreCase("cleanup")) {
      Serial.println("🧹 清理旧备份文件...");
      g_photo_processor.cleanup_old_backups();
    } else if (command.equalsIgnoreCase("status")) {
      Serial.println("📊 显示系统状态...");
      g_photo_processor.print_status();
    } else if (command.equalsIgnoreCase("sleep")) {
      enterDeepSleep("串口命令");
    } else if (command.equalsIgnoreCase("help")) {
      Serial.println("📋 可用串口命令:");
      Serial.println("   list/ls    - 显示SD卡文件列表");
      Serial.println("   clean      - 清理旧备份文件");
      Serial.println("   status     - 显示系统状态");
      Serial.println("   sleep      - 立即进入深度休眠");
      Serial.println("   help       - 显示此帮助信息");
    } else if (command.length() > 0) {
      Serial.printf("❓ 未知命令: %s (输入 help 查看可用命令)\n", command.c_str());
    }
  }

  if (wake_triggered_by_button && !processing_photo) {
    wake_triggered_by_button = false;
    runCaptureFlow("深度休眠唤醒");
    return;
  }
  
  // 按钮检测逻辑 - 保持简单的防抖
  digitalWrite(button_pwr, HIGH);
  bool currentButtonState = digitalRead(button_signal);
  
  // 检测按钮按下（从HIGH到LOW的转换）
  if (lastButtonState == HIGH && currentButtonState == LOW && !buttonPressed && !processing_photo) {
    delay(30);  // 简单防抖
    
    // 再次确认按钮状态
    if (digitalRead(button_signal) == LOW) {
      runCaptureFlow("按钮按下");
      return;
    }
  }
  
  // 按钮释放检测
  if (lastButtonState == LOW && currentButtonState == HIGH && buttonPressed) {
    buttonPressed = false;
  }
  
  lastButtonState = currentButtonState;
  
  // 处理TTS模块
  tts_process();
  
  // 定期自动清理旧备份文件（每30分钟）
  unsigned long current_time = millis();
  if (current_time - last_cleanup_time > CLEANUP_INTERVAL) {
    Serial.println("⏰ 定期清理旧备份文件...");
    g_photo_processor.cleanup_old_backups();
    last_cleanup_time = current_time;
    markActivity();
  }

  if (!processing_photo && current_time - last_activity_time > IDLE_SLEEP_TIMEOUT) {
    enterDeepSleep("空闲超时");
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
