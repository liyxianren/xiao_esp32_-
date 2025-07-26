#include "camera.h"
#include <Arduino.h>

// 全局变量定义
unsigned long lastCaptureTime = 0; // 上次拍摄时间
int imageCount = 1;                // 文件计数器
bool camera_sign = false;          // 检查相机状态
bool sd_sign = false;              // 检查SD卡状态
bool lastButtonState = HIGH;       // 上一次按钮状态
bool buttonPressed = false;        // 按钮按下标志

// SD卡写文件函数
void writeFile(fs::FS &fs, const char * path, uint8_t * data, size_t len){
    Serial.printf("Writing file: %s\r\n", path);

    File file = fs.open(path, FILE_WRITE);
    if(!file){
        Serial.println("Failed to open file for writing");
        return;
    }
    if(file.write(data, len) == len){
        Serial.println("File written");
    } else {
        Serial.println("Write failed");
    }
    file.close();
}

// 拍照函数
bool camera_take_photo(const char* fileName) {
  // 检查相机和SD卡状态
  if (!camera_sign || !sd_sign) {
    Serial.println("Camera or SD card not initialized");
    return false;
  }
  
  // 拍照
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Failed to get camera frame buffer");
    return false;
  }
  
  // 保存照片到文件
  writeFile(SD, fileName, fb->buf, fb->len);
  
  // 释放图像缓冲区
  esp_camera_fb_return(fb);

  Serial.println("Photo saved to file");
  return true;
}

// 相机初始化函数
void camerainit() {
  Serial.println("=== 开始相机初始化 ===");
  
  // 初始化按钮引脚
  pinMode(button_pwr, OUTPUT);
  pinMode(button_signal, INPUT);
  Serial.printf("按钮引脚初始化完成: PWR=%d, SIGNAL=%d\r\n", button_pwr, button_signal);
  
  // 显示内存状态
  Serial.printf("初始化前 - 空闲堆内存: %d 字节\r\n", ESP.getFreeHeap());
  Serial.printf("初始化前 - 最大可分配块: %d 字节\r\n", ESP.getMaxAllocHeap());
  
  // 相机配置
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size = FRAMESIZE_UXGA;
  config.pixel_format = PIXFORMAT_JPEG; // for streaming
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  
  Serial.println("相机配置设置完成");
  
  // 如果存在PSRAM IC，使用UXGA分辨率和更高的JPEG质量
  if(config.pixel_format == PIXFORMAT_JPEG){
    if(psramFound()){
      config.jpeg_quality = 10;
      config.fb_count = 2;
      config.grab_mode = CAMERA_GRAB_LATEST;
      Serial.println("检测到PSRAM，使用高质量配置");
    } else {
      // 当PSRAM不可用时限制帧大小
      config.frame_size = FRAMESIZE_SVGA;
      config.fb_location = CAMERA_FB_IN_DRAM;
      Serial.println("未检测到PSRAM，使用标准配置");
    }
  } else {
    // 人脸检测/识别的最佳选项
    config.frame_size = FRAMESIZE_240X240;
#if CONFIG_IDF_TARGET_ESP32S3
    config.fb_count = 2;
#endif
    Serial.println("使用人脸检测优化配置");
  }

  // 相机初始化
  Serial.println("开始初始化相机...");
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("❌ 相机初始化失败，错误代码: 0x%x\r\n", err);
    camera_sign = false;
    return;
  }
  
  camera_sign = true; // 相机初始化检查通过
  Serial.println("✅ 相机初始化成功");

  // 初始化SD卡
  Serial.println("开始初始化SD卡...");
  if(!SD.begin(21)){
    Serial.println("❌ SD卡挂载失败");
    sd_sign = false;
    return;
  }
  
  uint8_t cardType = SD.cardType();

  // 确定SD卡类型是否可用
  if(cardType == CARD_NONE){
    Serial.println("❌ 未检测到SD卡");
    sd_sign = false;
    return;
  }

  Serial.print("✅ SD卡类型: ");
  if(cardType == CARD_MMC){
    Serial.println("MMC");
  } else if(cardType == CARD_SD){
    Serial.println("SDSC");
  } else if(cardType == CARD_SDHC){
    Serial.println("SDHC");
  } else {
    Serial.println("UNKNOWN");
  }

  sd_sign = true; // SD卡初始化检查通过
  Serial.println("✅ SD卡初始化成功");

  // 初始化按钮状态以防止启动时自动拍照
  digitalWrite(button_pwr, HIGH);
  delay(100); // 允许按钮电源稳定
  lastButtonState = digitalRead(button_signal);
  Serial.printf("按钮初始状态: %s\r\n", lastButtonState == HIGH ? "HIGH" : "LOW");

  Serial.printf("初始化后 - 空闲堆内存: %d 字节\r\n", ESP.getFreeHeap());
  Serial.println("=== 相机初始化完成 ===");
}

// 相机使用函数（检测按钮并拍照）
bool camera_use() {
  // 检查相机和SD卡状态
  if (!camera_sign || !sd_sign) {
    return false;
  }
  
  digitalWrite(button_pwr, HIGH);
  int currentButtonState = digitalRead(button_signal);
  
  // 按钮防抖逻辑 - 检测按钮按下（从HIGH到LOW的转换）
  if (lastButtonState == HIGH && currentButtonState == LOW && !buttonPressed) {
    // 按钮刚被按下
    buttonPressed = true;
    
    char filename[32];
    sprintf(filename, "/image%d.jpg", imageCount);
    
    if (camera_take_photo(filename)) {
      Serial.printf("已保存照片: %s\r\n", filename);
      Serial.println("准备拍摄下一张照片，请按下按钮。");
      imageCount++;
      
      // 更新最后拍摄时间
      lastCaptureTime = millis();
    } else {
      Serial.println("拍照失败");
    }
  }
  
  // 重置按钮按下标志当按钮释放时
  if (currentButtonState == HIGH) {
    buttonPressed = false;
  }
  
  // 更新最后按钮状态
  lastButtonState = currentButtonState;
  
  return false;
}