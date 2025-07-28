
#include "baidu.h"
#include "camera.h"
#include "doubao.h"
#include <WiFi.h>

// 按钮引脚定义
#define button_pwr D6
#define button_signal D5

// WiFi凭据定义
const char* ssid = "SCF-XIAOMI";     // 请替换为您的WiFi名称
const char* password = "scf888888"; // 请替换为您的WiFi密码

// 按钮状态变量
bool lastButtonState = HIGH;
bool buttonPressed = false;

void setup() {
  Serial.begin(115200);
  while(!Serial); // When the serial monitor is turned on, the program starts to execute

  // 初始化WiFi连接
  Serial.println("=== 开始WiFi连接 ===");
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  
  Serial.println("");
  Serial.println("✅ WiFi连接成功!");
  Serial.print("IP地址: ");
  Serial.println(WiFi.localIP());

  // 初始化相机系统
  camerainit();
  
  // 初始化语音系统
  speechinit();
  
  // 初始化豆包API
  doubao_init();
  
  // 初始化按钮引脚
  pinMode(button_pwr, OUTPUT);
  pinMode(button_signal, INPUT);
  digitalWrite(button_pwr, HIGH);
  Serial.printf("按钮引脚初始化完成: PWR=%d, SIGNAL=%d\r\n", button_pwr, button_signal);
  
  Serial.println("系统初始化完成，等待按钮按下...");
  Serial.println("📋 串口命令说明:");
  Serial.println("   1 - 录音保存WAV文件（直接模式）");
  Serial.println("   2 - 录音保存WAV文件（优化模式）");
  Serial.println("   4 - 语音识别（使用16kHz PCM直传）");
  Serial.println("   5 - 豆包图片分析测试（使用最新拍摄的图片）");
}

void loop() {
  // 串口监听逻辑 - 检测数字1-4触发不同功能
  if (Serial.available() > 0) {
    char input = Serial.read();
    if (input == '1') {
      Serial.println("🎤 检测到串口输入1，开始录音（直接模式）...");
      start_recording_to_wav();
    } else if (input == '2') {
      Serial.println("🎤 检测到串口输入2，开始优化录音...");
      start_recording_to_wav_optimized();
    } else if (input == '4') {
      Serial.println("🎤 检测到串口输入4，开始语音识别（使用16kHz PCM直传）...");
      if (WiFi.status() == WL_CONNECTED) {
        String result = speech_use();
        Serial.print("🗣️ 语音识别结果: ");
        Serial.println(result);
      } else {
        Serial.println("❌ WiFi连接断开，无法进行语音识别");
      }
    } else if (input == '5') {
      Serial.println("🤖 检测到串口输入5，开始豆包图片分析测试...");
      if (WiFi.status() == WL_CONNECTED) {
        // 使用最新拍摄的图片进行测试
        char testFilename[32];
        sprintf(testFilename, "/image%d.jpg", imageCount - 1 > 0 ? imageCount - 1 : 1);
        String testQuestion = "请详细描述这张图片中的内容，包括物体、人物、场景等。";
        String analysisResult = doubao_analyze_image(testFilename, testQuestion);
        Serial.print("🤖 豆包分析结果: ");
        Serial.println(analysisResult);
      } else {
        Serial.println("❌ WiFi连接断开，无法进行图片分析");
      }
    }
  }
  
  // 按钮检测逻辑
  digitalWrite(button_pwr, HIGH);
  bool currentButtonState = digitalRead(button_signal);
  
  // 按钮防抖逻辑 - 检测按钮按下（从HIGH到LOW的转换）
  if (lastButtonState == HIGH && currentButtonState == LOW && !buttonPressed) {
    delay(50); // 防抖延时
    
    // 再次确认按钮状态
    if (digitalRead(button_signal) == LOW) {
      buttonPressed = true;
      Serial.println("🔘 按钮被按下，开始拍照...");
      
      // 生成文件名
      char filename[32];
      sprintf(filename, "/image%d.jpg", imageCount);
      
      // 先拍照
      if (camera_take_photo(filename)) {
        Serial.println("✅ 拍照成功！等待1000ms后开始语音识别...");
        
        // 等待1000ms
        delay(1000);
        
        // 检查WiFi连接状态
        if (WiFi.status() == WL_CONNECTED) {
          Serial.println("🎤 开始语音识别...");
          String speechResult = speech_use();
          Serial.print("🗣️ 语音识别结果: ");
          Serial.println(speechResult);
          
          // 如果语音识别成功，使用豆包API分析图片
          if (speechResult.length() > 0 && speechResult != "识别失败" && speechResult != "WiFi未连接" && speechResult != "音频质量不足") {
            Serial.println("🤖 开始豆包图片分析...");
            String analysisResult = doubao_analyze_image(filename, speechResult);
            Serial.print("🤖 豆包分析结果: ");
            Serial.println(analysisResult);
          } else {
            Serial.println("❌ 语音识别失败，跳过图片分析");
          }
        } else {
          Serial.println("❌ WiFi连接断开，无法进行语音识别和图片分析");
        }
      } else {
        Serial.println("❌ 拍照失败！");
      }
      
      Serial.println("=== 操作完成，等待下次按钮按下 ===");
    }
  }
  
  // 按钮释放检测
  if (lastButtonState == LOW && currentButtonState == HIGH && buttonPressed) {
    buttonPressed = false;
    Serial.println("🔘 按钮已释放");
  }
  
  lastButtonState = currentButtonState;
  delay(50); // 小延时用于防抖
}
