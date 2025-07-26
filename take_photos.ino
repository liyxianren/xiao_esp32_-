#include "baidu.h"
#include "camera.h"



void setup() {
  Serial.begin(115200);
  while(!Serial); // When the serial monitor is turned on, the program starts to execute

  // 初始化相机系统
  camerainit();
  
  Serial.println("Photos will begin in one minute, please be ready.");
}

void loop() {
  // 使用相机功能检测按钮并拍照
  camera_use();
  
  delay(50); // Small delay for debouncing
}
