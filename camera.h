#ifndef CAMERA_H
#define CAMERA_H

// 相机模型定义 - 必须在包含camera_pins.h之前定义
#define CAMERA_MODEL_XIAO_ESP32S3 // Has PSRAM

#include <Arduino.h>
#include "esp_camera.h"
#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include "camera_pins.h"

// 按钮引脚定义
#define button_pwr D6
#define button_signal D5

// 函数声明
void camerainit();                    // 相机初始化函数
bool camera_take_photo(const char* fileName);  // 拍照函数
void writeFile(fs::FS &fs, const char * path, uint8_t * data, size_t len);  // SD卡写文件函数
bool camera_use();                    // 相机使用函数（检测按钮并拍照）

// 全局变量声明
extern unsigned long lastCaptureTime; // 上次拍摄时间
extern int imageCount;                // 文件计数器
extern bool camera_sign;              // 检查相机状态
extern bool sd_sign;                  // 检查SD卡状态
extern bool lastButtonState;         // 上一次按钮状态
extern bool buttonPressed;           // 按钮按下标志

#endif