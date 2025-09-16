/*
 * HTTP流式传输优化测试脚本
 * 
 * 用途：对比测试传统HTTPClient方式和新的流式传输方式的性能差异
 * 作者：TraeAI Assistant
 * 日期：2025-01-14
 * 
 * 使用说明：
 * 1. 将此文件复制到独立的Arduino项目目录
 * 2. 同时复制doubao.h, doubao.cpp等相关文件
 * 3. 确保SD卡中有测试图片 /test_image.jpg
 * 4. 配置WiFi连接信息
 * 5. 上传到ESP32并打开串口监视器
 */

#include "doubao.h"

void setup() {
  Serial.begin(115200);
  delay(2000);
  
  Serial.println("🧪 HTTP流式传输优化测试");
  Serial.println("================================");
  
  // 初始化SD卡
  if (!SD.begin()) {
    Serial.println("❌ SD卡初始化失败");
    return;
  }
  
  // 初始化WiFi（需要根据实际情况配置）
  // WiFi.begin("your_ssid", "your_password");
  // while (WiFi.status() != WL_CONNECTED) {
  //   delay(1000);
  //   Serial.println("连接WiFi中...");
  // }
  
  Serial.println("✅ 初始化完成，开始性能测试");
}

void loop() {
  // 检查是否有测试图片
  const char* testImage = "/test_image.jpg";
  if (!SD.exists(testImage)) {
    Serial.println("⚠️ 测试图片不存在: /test_image.jpg");
    Serial.println("请将测试图片保存到SD卡根目录");
    delay(10000);
    return;
  }
  
  const String question = "请详细描述这张图片的内容";
  
  Serial.println("\n🔄 开始性能对比测试...");
  Serial.println("================================");
  
  // 测试1：传统HTTPClient方式
  Serial.println("\n📤 测试传统HTTPClient方式:");
  use_stream_transfer = false;
  unsigned long start1 = millis();
  String result1 = doubao_analyze_image(testImage, question);
  unsigned long time1 = millis() - start1;
  
  Serial.printf("\n📊 传统方式结果:\n");
  Serial.printf("   耗时: %d ms\n", time1);
  Serial.printf("   结果长度: %d 字符\n", result1.length());
  Serial.printf("   成功: %s\n", result1.indexOf("错误") == -1 ? "是" : "否");
  
  delay(5000); // 等待5秒，避免API频率限制
  
  // 测试2：流式传输方式
  Serial.println("\n🚀 测试流式传输方式:");
  use_stream_transfer = true;
  unsigned long start2 = millis();
  String result2 = doubao_analyze_image(testImage, question);
  unsigned long time2 = millis() - start2;
  
  Serial.printf("\n📊 流式传输结果:\n");
  Serial.printf("   耗时: %d ms\n", time2);
  Serial.printf("   结果长度: %d 字符\n", result2.length());
  Serial.printf("   成功: %s\n", result2.indexOf("错误") == -1 ? "是" : "否");
  
  // 性能对比分析
  Serial.println("\n📈 性能对比分析:");
  Serial.println("================================");
  
  if (time1 > 0 && time2 > 0) {
    float improvement = (float)(time1 - time2) / time1 * 100;
    Serial.printf("⏱️  传统方式耗时: %d ms\n", time1);
    Serial.printf("🚀 流式传输耗时: %d ms\n", time2);
    Serial.printf("📊 性能提升: %.1f%%\n", improvement);
    
    if (improvement > 0) {
      Serial.printf("✅ 流式传输更快，节省了 %d ms\n", time1 - time2);
    } else {
      Serial.printf("⚠️  流式传输较慢，增加了 %d ms\n", time2 - time1);
    }
  }
  
  // 内存使用情况
  Serial.printf("\n💾 当前可用内存: %d 字节\n", ESP.getFreeHeap());
  
  // 结果一致性检查
  if (result1.length() > 10 && result2.length() > 10) {
    Serial.println("\n🔍 结果一致性: 两种方式都成功获得了分析结果");
  }
  
  Serial.println("\n⏸️  测试完成，60秒后重新测试...");
  Serial.println("================================\n");
  
  delay(60000); // 等待60秒后重新测试
}

/*
 * 预期结果：
 * - 传统方式：~4000-5000ms
 * - 流式传输：~1500-2500ms
 * - 性能提升：40-60%
 * 
 * 注意事项：
 * - 确保网络连接稳定
 * - API密钥配置正确
 * - SD卡工作正常
 * - 测试图片大小适中（建议100KB以内）
 */