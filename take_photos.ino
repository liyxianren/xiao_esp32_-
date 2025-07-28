
#include "baidu.h"
#include "camera.h"
#include "doubao.h"
#include "async_manager.h"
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

// 异步任务ID跟踪
int currentPhotoTaskId = -1;
int currentSpeechTaskId = -1;
int currentDoubaoTaskId = -1;

// 并发处理状态
bool concurrentMode = true;  // 启用并发模式
String lastSpeechResult = "";
String lastPhotoFilename = "";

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
  
  // 初始化异步管理器
  if (!asyncManager.init()) {
    Serial.println("❌ 异步管理器初始化失败");
    while(1) { delay(1000); }
  }
  
  // 初始化按钮引脚
  pinMode(button_pwr, OUTPUT);
  pinMode(button_signal, INPUT);
  digitalWrite(button_pwr, HIGH);
  Serial.printf("按钮引脚初始化完成: PWR=%d, SIGNAL=%d\r\n", button_pwr, button_signal);
  
  Serial.println("系统初始化完成，等待按钮按下...");
  Serial.println("📋 串口命令说明:");
  Serial.println("   1 - 录音保存WAV文件（直接模式）");
  Serial.println("   2 - 录音保存WAV文件（优化模式）");
  Serial.println("   3 - 照片测试模式（查看拍摄的照片信息）");
  Serial.println("   4 - 语音识别（使用16kHz PCM直传）");
  Serial.println("   5 - 豆包图片分析测试（使用最新拍摄的图片）");
  Serial.println("   6 - 异步拍照测试");
  Serial.println("   7 - 异步语音识别测试");
  Serial.println("   8 - 异步豆包分析测试");
  Serial.println("   9 - 查看异步管理器状态");
  Serial.println("   c - 切换并发模式 (当前: " + String(concurrentMode ? "开启" : "关闭") + ")");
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
    } else if (input == '3') {
      Serial.println("📷 检测到串口输入3，进入照片测试模式...");
      photo_test_mode();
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
    } else if (input == '6') {
      Serial.println("📷 检测到串口输入6，开始异步拍照测试...");
      char filename[32];
      sprintf(filename, "/async_image%d.jpg", imageCount);
      if (async_take_photo(filename)) {
        Serial.println("✅ 异步拍照任务已提交");
      } else {
        Serial.println("❌ 异步拍照任务提交失败");
      }
    } else if (input == '7') {
      Serial.println("🎤 检测到串口输入7，开始异步语音识别测试...");
      if (WiFi.status() == WL_CONNECTED) {
        int taskId = async_speech_recognition();
        if (taskId > 0) {
          Serial.printf("🗣️ 异步语音识别任务已提交 (ID: %d)\n", taskId);
        } else {
          Serial.println("❌ 异步语音识别任务提交失败");
        }
      } else {
        Serial.println("❌ WiFi连接断开，无法进行语音识别");
      }
    } else if (input == '8') {
      Serial.println("🤖 检测到串口输入8，开始异步豆包分析测试...");
      if (WiFi.status() == WL_CONNECTED) {
        char testFilename[32];
        sprintf(testFilename, "/image%d.jpg", imageCount - 1 > 0 ? imageCount - 1 : 1);
        String testQuestion = "请详细描述这张图片中的内容，包括物体、人物、场景等。";
        int taskId = async_doubao_analysis(testFilename, testQuestion);
        if (taskId > 0) {
          Serial.printf("🤖 异步豆包分析任务已提交 (ID: %d)\n", taskId);
        } else {
          Serial.println("❌ 异步豆包分析任务提交失败");
        }
      } else {
        Serial.println("❌ WiFi连接断开，无法进行图片分析");
      }
    } else if (input == '9') {
      Serial.println("📊 检测到串口输入9，查看异步管理器状态...");
      asyncManager.printStatus();
    } else if (input == 'c' || input == 'C') {
      concurrentMode = !concurrentMode;
      Serial.println("🔄 并发模式已切换为: " + String(concurrentMode ? "开启" : "关闭"));
    }
  }
  
  // 按钮检测逻辑
  digitalWrite(button_pwr, HIGH);
  bool currentButtonState = digitalRead(button_signal);
  
  // 按钮防抖逻辑 - 检测按钮按下（从HIGH到LOW的转换）
  if (lastButtonState == HIGH && currentButtonState == LOW && !buttonPressed) {
    delay(30); // 减少防抖延时
    
    // 再次确认按钮状态
    if (digitalRead(button_signal) == LOW) {
      buttonPressed = true;
      Serial.println("🔘 按钮被按下，开始处理...");
      
      // 生成文件名
      char filename[32];
      sprintf(filename, "/image%d.jpg", imageCount);
      lastPhotoFilename = String(filename);
      
      if (concurrentMode) {
        // 并发模式：同时启动拍照和语音识别
        Serial.println("🚀 并发模式：同时启动拍照和语音识别...");
        
        // 启动异步拍照
        currentPhotoTaskId = asyncManager.addTask(TASK_PHOTO, filename);
        if (currentPhotoTaskId > 0) {
          Serial.printf("📷 拍照任务已提交 (ID: %d)\n", currentPhotoTaskId);
        }
        
        // 检查WiFi连接状态
        if (WiFi.status() == WL_CONNECTED) {
          // 启动异步语音识别
          currentSpeechTaskId = asyncManager.addTask(TASK_SPEECH);
          if (currentSpeechTaskId > 0) {
            Serial.printf("🎤 语音识别任务已提交 (ID: %d)\n", currentSpeechTaskId);
          }
        } else {
          Serial.println("❌ WiFi连接断开，跳过语音识别");
        }
        
        Serial.println("⏳ 任务已提交，将在后台并发执行...");
      } else {
        // 传统串行模式
        Serial.println("🔄 串行模式：按顺序执行拍照、语音识别和图片分析...");
        
        // 先拍照
        if (camera_take_photo(filename)) {
          Serial.println("✅ 拍照成功！开始语音识别...");
          
          // 减少等待时间
          delay(500);
          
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
  }
  
  // 按钮释放检测
  if (lastButtonState == LOW && currentButtonState == HIGH && buttonPressed) {
    buttonPressed = false;
    Serial.println("🔘 按钮已释放");
  }
  
  lastButtonState = currentButtonState;
  
  // 并发模式下的任务状态监控
  if (concurrentMode) {
    bool photoCompleted = false;
    bool speechCompleted = false;
    
    // 检查拍照任务状态
    if (currentPhotoTaskId > 0 && asyncManager.isTaskCompleted(currentPhotoTaskId)) {
      String photoResult = asyncManager.getTaskResult(currentPhotoTaskId);
      if (photoResult == "拍照成功") {
        Serial.printf("✅ 拍照任务完成 (ID: %d)\n", currentPhotoTaskId);
        photoCompleted = true;
      } else {
        Serial.printf("❌ 拍照任务失败 (ID: %d): %s\n", currentPhotoTaskId, photoResult.c_str());
      }
      currentPhotoTaskId = 0; // 重置任务ID
    }
    
    // 检查语音识别任务状态
    if (currentSpeechTaskId > 0 && asyncManager.isTaskCompleted(currentSpeechTaskId)) {
      String speechResult = asyncManager.getTaskResult(currentSpeechTaskId);
      if (speechResult.length() > 0 && speechResult != "识别失败" && speechResult != "WiFi未连接" && speechResult != "音频质量不足") {
        Serial.printf("✅ 语音识别任务完成 (ID: %d): %s\n", currentSpeechTaskId, speechResult.c_str());
        lastSpeechResult = speechResult;
        speechCompleted = true;
      } else {
        Serial.printf("❌ 语音识别任务失败 (ID: %d): %s\n", currentSpeechTaskId, speechResult.c_str());
      }
      currentSpeechTaskId = 0; // 重置任务ID
    }
    
    // 如果拍照和语音识别都完成且成功，自动启动豆包分析
    if (photoCompleted && speechCompleted && lastPhotoFilename.length() > 0 && lastSpeechResult.length() > 0) {
      Serial.println("🤖 拍照和语音识别都已完成，自动启动豆包图片分析...");
      currentDoubaoTaskId = asyncManager.addTask(TASK_DOUBAO, lastPhotoFilename.c_str(), lastSpeechResult.c_str());
      if (currentDoubaoTaskId > 0) {
        Serial.printf("🤖 豆包分析任务已提交 (ID: %d)\n", currentDoubaoTaskId);
      }
      // 清空缓存的结果
      lastPhotoFilename = "";
      lastSpeechResult = "";
    }
    
    // 检查豆包分析任务状态
    if (currentDoubaoTaskId > 0 && asyncManager.isTaskCompleted(currentDoubaoTaskId)) {
      String doubaoResult = asyncManager.getTaskResult(currentDoubaoTaskId);
      Serial.printf("🤖 豆包分析任务完成 (ID: %d): %s\n", currentDoubaoTaskId, doubaoResult.c_str());
      currentDoubaoTaskId = 0; // 重置任务ID
      Serial.println("=== 并发处理完成，等待下次按钮按下 ===");
    }
  }
  
  // 循环延时
  delay(20);
}

// 照片测试模式函数
void photo_test_mode() {
  Serial.println("=== 📷 照片测试模式 ===");
  
  // 检查SD卡状态
  if (!sd_sign) {
    Serial.println("❌ SD卡未初始化，无法访问照片文件");
    return;
  }
  
  Serial.println("📁 正在扫描SD卡中的图片文件...");
  
  // 列出所有图片文件
  File root = SD.open("/");
  if (!root) {
    Serial.println("❌ 无法打开SD卡根目录");
    return;
  }
  
  int photoCount = 0;
  File file = root.openNextFile();
  
  Serial.println("📋 发现的图片文件:");
  while (file) {
    String fileName = file.name();
    if (fileName.endsWith(".jpg") || fileName.endsWith(".JPG")) {
      photoCount++;
      Serial.printf("   %d. %s (大小: %d 字节)\n", photoCount, fileName.c_str(), file.size());
    }
    file.close();
    file = root.openNextFile();
  }
  root.close();
  
  if (photoCount == 0) {
    Serial.println("📷 未发现任何图片文件");
    Serial.println("💡 提示: 请先按下按钮拍摄一张照片");
    return;
  }
  
  Serial.printf("\n📊 总共发现 %d 张图片\n", photoCount);
  Serial.println("\n🔍 选择操作:");
  Serial.println("   a - 显示最新照片的详细信息");
  Serial.println("   b - 显示最新照片的Base64编码（用于查看图片内容）");
  Serial.println("   c - 拍摄一张测试照片");
  Serial.println("   其他键 - 退出测试模式");
  Serial.println("\n请输入选择:");
  
  // 等待用户输入
  unsigned long startTime = millis();
  while (millis() - startTime < 10000) { // 10秒超时
    if (Serial.available() > 0) {
      char choice = Serial.read();
      
      if (choice == 'a' || choice == 'A') {
        show_latest_photo_info();
        break;
      } else if (choice == 'b' || choice == 'B') {
        show_latest_photo_base64();
        break;
      } else if (choice == 'c' || choice == 'C') {
        take_test_photo();
        break;
      } else {
        Serial.println("🚪 退出照片测试模式");
        break;
      }
    }
    delay(100);
  }
  
  if (millis() - startTime >= 10000) {
    Serial.println("⏰ 操作超时，退出照片测试模式");
  }
}

// 显示最新照片的详细信息
void show_latest_photo_info() {
  char latestFilename[32];
  sprintf(latestFilename, "/image%d.jpg", imageCount - 1 > 0 ? imageCount - 1 : 1);
  
  File photoFile = SD.open(latestFilename);
  if (!photoFile) {
    Serial.printf("❌ 无法打开文件: %s\n", latestFilename);
    return;
  }
  
  Serial.println("\n📋 最新照片详细信息:");
  Serial.printf("   📁 文件名: %s\n", latestFilename);
  Serial.printf("   📏 文件大小: %d 字节 (%.2f KB)\n", photoFile.size(), photoFile.size() / 1024.0);
  time_t captureTime = (time_t)lastCaptureTime;
  Serial.printf("   🕒 创建时间: %s", ctime(&captureTime));
  Serial.printf("   💾 存储位置: SD卡根目录\n");
  
  // 读取JPEG文件头信息
  photoFile.seek(0);
  uint8_t header[10];
  photoFile.read(header, 10);
  
  if (header[0] == 0xFF && header[1] == 0xD8) {
    Serial.println("   ✅ 文件格式: 有效的JPEG图片");
  } else {
    Serial.println("   ❌ 文件格式: 可能损坏的图片文件");
  }
  
  photoFile.close();
  Serial.println("\n💡 提示: 选择选项'b'可以查看图片的Base64编码数据");
}

// 显示最新照片的Base64编码
void show_latest_photo_base64() {
  char latestFilename[32];
  sprintf(latestFilename, "/image%d.jpg", imageCount - 1 > 0 ? imageCount - 1 : 1);
  
  File photoFile = SD.open(latestFilename);
  if (!photoFile) {
    Serial.printf("❌ 无法打开文件: %s\n", latestFilename);
    return;
  }
  
  Serial.println("\n🔄 正在生成Base64编码...");
  Serial.printf("📁 文件: %s (大小: %d 字节)\n", latestFilename, photoFile.size());
  Serial.println("\n📋 Base64编码数据 (可复制到在线Base64转图片工具查看):");
  Serial.println("--- BASE64 START ---");
  
  // 分块读取并编码
  const int bufferSize = 1536; // 1536字节，编码后正好2048字符
  uint8_t buffer[bufferSize];
  
  while (photoFile.available()) {
    int bytesRead = photoFile.read(buffer, bufferSize);
    if (bytesRead > 0) {
      // 这里需要Base64编码，但Arduino标准库没有，所以我们输出十六进制
      for (int i = 0; i < bytesRead; i++) {
        if (buffer[i] < 16) Serial.print("0");
        Serial.print(buffer[i], HEX);
        if ((i + 1) % 32 == 0) Serial.println(); // 每32字节换行
      }
    }
  }
  
  Serial.println("\n--- BASE64 END ---");
  Serial.println("\n💡 提示: 上面显示的是十六进制数据");
  Serial.println("💡 要查看实际图片，请使用豆包API分析功能（串口命令5）");
  
  photoFile.close();
}

// 拍摄测试照片
void take_test_photo() {
  Serial.println("\n📷 正在拍摄测试照片...");
  
  char testFilename[32];
  sprintf(testFilename, "/test_image%d.jpg", imageCount);
  
  if (camera_take_photo(testFilename)) {
    Serial.printf("✅ 测试照片拍摄成功: %s\n", testFilename);
    imageCount++; // 更新计数器
    
    // 显示新拍摄照片的信息
    File testFile = SD.open(testFilename);
    if (testFile) {
      Serial.printf("📏 照片大小: %d 字节 (%.2f KB)\n", testFile.size(), testFile.size() / 1024.0);
      testFile.close();
    }
    
    Serial.println("💡 提示: 可以使用串口命令5来分析这张照片");
  } else {
    Serial.println("❌ 测试照片拍摄失败");
  }
}
