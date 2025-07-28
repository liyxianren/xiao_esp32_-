#include "camera.h"
#include <Arduino.h>
#include <I2S.h>

// 全局变量定义
unsigned long lastCaptureTime = 0; // 上次拍摄时间
int imageCount = 1;                // 文件计数器
bool camera_sign = false;          // 检查相机状态
bool sd_sign = false;              // 检查SD卡状态

// SD卡写文件函数（采用官方demo逻辑）
void writeFile(fs::FS &fs, const char * path, uint8_t * data, size_t len){
    Serial.printf("写入文件: %s\n", path);

    File file = fs.open(path, FILE_WRITE);
    if(!file){
        Serial.println("打开文件写入失败");
        return;
    }
    if(file.write(data, len) == len){
        Serial.println("文件写入成功");
    } else {
        Serial.println("写入失败");
    }
    file.close();
}

// 拍照函数（采用官方demo逻辑）
bool camera_take_photo(const char* fileName) {
  Serial.println("=== 开始拍照调试信息 ===");
  
  // 检查相机和SD卡状态
  Serial.printf("状态检查 - camera_sign: %s, sd_sign: %s\r\n", 
                camera_sign ? "true" : "false", 
                sd_sign ? "true" : "false");
  
  if (!camera_sign || !sd_sign) {
    Serial.println("❌ Camera or SD card not initialized");
    return false;
  }
  
  // 显示内存状态
  Serial.printf("拍照前内存状态:\r\n");
  Serial.printf("  - 空闲堆内存: %d 字节\r\n", ESP.getFreeHeap());
  Serial.printf("  - 最大可分配块: %d 字节\r\n", ESP.getMaxAllocHeap());
  Serial.printf("  - PSRAM可用: %s\r\n", psramFound() ? "是" : "否");
  if (psramFound()) {
    Serial.printf("  - PSRAM空闲: %d 字节\r\n", ESP.getFreePsram());
  }
  
  // 检查相机传感器状态
  sensor_t * s = esp_camera_sensor_get();
  if (s == NULL) {
    Serial.println("❌ 无法获取相机传感器");
    return false;
  }
  Serial.println("✅ 相机传感器状态正常");
  
  // 尝试重新初始化相机来解决帧缓冲区问题
  Serial.println("暂停I2S系统...");
  I2S.end();
  delay(100);
  
  Serial.println("重新初始化相机...");
  esp_camera_deinit();
  delay(200);
  
  // 使用与官方demo完全相同的配置重新初始化
  camera_config_t fresh_config;
  fresh_config.ledc_channel = LEDC_CHANNEL_0;
  fresh_config.ledc_timer = LEDC_TIMER_0;
  fresh_config.pin_d0 = Y2_GPIO_NUM;
  fresh_config.pin_d1 = Y3_GPIO_NUM;
  fresh_config.pin_d2 = Y4_GPIO_NUM;
  fresh_config.pin_d3 = Y5_GPIO_NUM;
  fresh_config.pin_d4 = Y6_GPIO_NUM;
  fresh_config.pin_d5 = Y7_GPIO_NUM;
  fresh_config.pin_d6 = Y8_GPIO_NUM;
  fresh_config.pin_d7 = Y9_GPIO_NUM;
  fresh_config.pin_xclk = XCLK_GPIO_NUM;
  fresh_config.pin_pclk = PCLK_GPIO_NUM;
  fresh_config.pin_vsync = VSYNC_GPIO_NUM;
  fresh_config.pin_href = HREF_GPIO_NUM;
  fresh_config.pin_sscb_sda = SIOD_GPIO_NUM;
  fresh_config.pin_sscb_scl = SIOC_GPIO_NUM;
  fresh_config.pin_pwdn = PWDN_GPIO_NUM;
  fresh_config.pin_reset = RESET_GPIO_NUM;
  fresh_config.xclk_freq_hz = 20000000;
  fresh_config.frame_size = FRAMESIZE_UXGA;
  fresh_config.pixel_format = PIXFORMAT_JPEG;
  fresh_config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  fresh_config.fb_location = CAMERA_FB_IN_PSRAM;
  fresh_config.jpeg_quality = 12;
  fresh_config.fb_count = 1;
  
  if(psramFound()){
    fresh_config.jpeg_quality = 10;
    fresh_config.fb_count = 2;
    fresh_config.grab_mode = CAMERA_GRAB_LATEST;
  }
  
  esp_err_t err = esp_camera_init(&fresh_config);
  if (err != ESP_OK) {
    Serial.printf("❌ 重新初始化相机失败: 0x%x\r\n", err);
    return false;
  }
  
  Serial.println("✅ 相机重新初始化成功");
  delay(200);
  
  // 拍摄照片
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("❌ 获取摄像头帧缓冲区失败");
    return false;
  }
  
  // 将照片保存到文件
  writeFile(SD, fileName, fb->buf, fb->len);
  
  // 释放图像缓冲区
  esp_camera_fb_return(fb);

  Serial.println("✅ 照片已保存到文件");
  return true;
}

// 相机初始化函数
void camerainit() {
  Serial.println("开始相机初始化...");
  
  // 检查内存状态
  if (ESP.getFreeHeap() < 100000) {
    Serial.println("⚠️ 内存不足，可能影响相机初始化");
  }
  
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
  
  // 根据PSRAM配置相机参数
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
  }
  
  // 相机初始化
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("❌ 相机初始化失败，错误代码: 0x%x\r\n", err);
    camera_sign = false;
    return;
  }
  
  camera_sign = true; // 相机初始化检查通过
  Serial.println("✅ 相机初始化成功");

  // 初始化SD卡
  if(!SD.begin(21)){  // 使用引脚21作为SD卡片选引脚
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


  Serial.println("✅ 相机和SD卡初始化完成");
}

