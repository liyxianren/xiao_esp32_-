#include "baidu.h"
#include <Arduino.h>
#include "base64.h"
#include "cJSON.h"
#include <I2S.h>
#include <ArduinoJson.h>

// 全局变量定义
const int buttonPin = 1;
const int ledPin = 21;
HTTPClient http_client;
#define data_len 16000
uint16_t adc_data[data_len];
uint8_t adc_start_flag = 0;
uint8_t adc_complete_flag = 0;
char data_json[45000];

// 定时器中断函数已移除，现在直接使用I2S的内置采样率

// 语音初始化函数
void speechinit() {
  Serial.println("=== 开始语音初始化 ===");
  
  // 初始化引脚
  pinMode(ledPin, OUTPUT);
  Serial.printf("LED引脚%d初始化完成\r\n", ledPin);
  
  // 显示内存状态
  Serial.printf("初始化前 - 空闲堆内存: %d 字节\r\n", ESP.getFreeHeap());
  Serial.printf("初始化前 - 最大可分配块: %d 字节\r\n", ESP.getMaxAllocHeap());
  
  // 初始化I2S
  Serial.println("开始I2S初始化...");
  
  // 尝试不同的I2S配置
  Serial.println("\r\n=== 尝试配置1: 标准PDM模式 ===");
  Serial.printf("I2S引脚配置: SCK=-1, WS=42, SD=41, MCK=-1, BCK=-1\r\n");
  
  I2S.setAllPins(-1, 42, 41, -1, -1);
  Serial.println("I2S引脚设置完成");
  
  Serial.printf("尝试启动I2S: 模式=PDM_MONO_MODE, 采样率=16000Hz, 位深=16bit\r\n");
  if (!I2S.begin(PDM_MONO_MODE, 16000, 16)) {
    Serial.println("❌ PDM模式初始化失败!");
    
    // 尝试ADC模式
    Serial.println("\r\n=== 尝试配置2: ADC模式 ===");
    I2S.end();
    delay(100);
    
    if (!I2S.begin(ADC_DAC_MODE, 16000, 16)) {
      Serial.println("❌ ADC模式也失败!");
      
      // 尝试I2S标准模式
      Serial.println("\r\n=== 尝试配置3: I2S标准模式 ===");
      I2S.end();
      delay(100);
      
      I2S.setAllPins(14, 42, 41, -1, 15); // 添加SCK和BCK引脚
      if (!I2S.begin(I2S_PHILIPS_MODE, 16000, 16)) {
        Serial.println("❌ 所有I2S模式都失败!");
        Serial.println("可能原因:");
        Serial.println("1. 硬件连接问题");
        Serial.println("2. 麦克风类型不匹配");
        Serial.println("3. ESP32型号不支持");
        while (1);
      } else {
        Serial.println("✅ I2S标准模式初始化成功!");
      }
    } else {
      Serial.println("✅ ADC模式初始化成功!");
    }
  } else {
    Serial.println("✅ PDM模式初始化成功!");
  }
  
  // 测试I2S状态和麦克风响应
  delay(100);
  Serial.printf("\r\n=== I2S状态和麦克风测试 ===\r\n");
  Serial.printf("- I2S.available(): %d\r\n", I2S.available());
  
  // 读取测试样本并分析
  Serial.println("读取测试样本并分析麦克风响应:");
  uint16_t testSamples[20];
  int uniqueCount = 0;
  uint16_t minVal = 65535, maxVal = 0;
  unsigned long totalVal = 0;
  
  for (int i = 0; i < 20; i++) {
    testSamples[i] = I2S.read();
    totalVal += testSamples[i];
    if (testSamples[i] < minVal) minVal = testSamples[i];
    if (testSamples[i] > maxVal) maxVal = testSamples[i];
    
    // 检查是否为唯一值
    bool isUnique = true;
    for (int j = 0; j < i; j++) {
      if (testSamples[i] == testSamples[j]) {
        isUnique = false;
        break;
      }
    }
    if (isUnique) uniqueCount++;
    
    Serial.printf("  样本%d: %d\r\n", i, testSamples[i]);
    delay(50); // 给麦克风更多时间
  }
  
  float avgVal = (float)totalVal / 20;
  Serial.printf("\r\n📊 麦克风测试分析:\r\n");
  Serial.printf("- 数据范围: %d - %d\r\n", minVal, maxVal);
  Serial.printf("- 平均值: %.1f\r\n", avgVal);
  Serial.printf("- 唯一值数量: %d/20\r\n", uniqueCount);
  Serial.printf("- 数据变化范围: %d\r\n", maxVal - minVal);
  
  // 麦克风状态判断
  if (uniqueCount <= 2) {
    Serial.println("⚠️  警告: 麦克风可能未正确连接或无响应!");
    Serial.println("建议检查:");
    Serial.println("1. 麦克风硬件连接");
    Serial.println("2. 引脚配置是否正确");
    Serial.println("3. 麦克风类型是否匹配");
    Serial.println("4. 电源供应是否充足");
  } else if (maxVal - minVal < 100) {
    Serial.println("⚠️  警告: 麦克风信号变化很小，可能存在问题!");
  } else {
    Serial.println("✅ 麦克风响应正常!");
  }
  
  // 提供不同麦克风类型的配置建议
  Serial.println("\r\n📋 常见麦克风配置参考:");
  Serial.println("1. INMP441 (I2S数字麦克风):");
  Serial.println("   - 模式: I2S_PHILIPS_MODE");
  Serial.println("   - 引脚: SCK=14, WS=15, SD=32");
  Serial.println("2. MAX9814/MAX4466 (模拟麦克风):");
  Serial.println("   - 模式: ADC_DAC_MODE");
  Serial.println("   - 引脚: 连接到ADC引脚(如A0)");
  Serial.println("3. SPH0645 (PDM麦克风):");
  Serial.println("   - 模式: PDM_MONO_MODE");
  Serial.println("   - 引脚: CLK=42, DATA=41");
  Serial.println("\r\n当前使用的配置可能需要根据实际硬件调整。");
  
  Serial.printf("初始化后 - 空闲堆内存: %d 字节\r\n", ESP.getFreeHeap());
   
   // 添加简单的麦克风实时测试
   Serial.println("\r\n🎤 麦克风实时测试 (5秒):");
   Serial.println("请对着麦克风说话或制造声音...");
   
   unsigned long testStart = millis();
   uint16_t lastTestValue = 0;
   int changeCount = 0;
   uint16_t testMin = 65535, testMax = 0;
   
   while (millis() - testStart < 5000) { // 测试5秒
     if (I2S.available() > 0) {
       uint16_t currentValue = I2S.read();
       if (currentValue != lastTestValue) {
         changeCount++;
         lastTestValue = currentValue;
       }
       if (currentValue < testMin) testMin = currentValue;
       if (currentValue > testMax) testMax = currentValue;
       
       // 每秒显示一次状态
       static unsigned long lastDisplay = 0;
       if (millis() - lastDisplay > 1000) {
         Serial.printf("  测试中... 当前值: %d, 变化次数: %d, 范围: %d-%d\r\n", 
                      currentValue, changeCount, testMin, testMax);
         lastDisplay = millis();
       }
     }
     delay(10);
   }
   
   Serial.printf("\r\n📊 5秒测试结果:\r\n");
   Serial.printf("- 数据变化次数: %d\r\n", changeCount);
   Serial.printf("- 数据范围: %d - %d\r\n", testMin, testMax);
   Serial.printf("- 变化幅度: %d\r\n", testMax - testMin);
   
   if (changeCount < 10) {
     Serial.println("❌ 麦克风测试失败: 几乎无数据变化!");
     Serial.println("建议: 检查麦克风连接和配置");
   } else if (testMax - testMin < 50) {
     Serial.println("⚠️  麦克风测试警告: 信号变化很小!");
     Serial.println("建议: 检查麦克风灵敏度或距离");
   } else {
     Serial.println("✅ 麦克风测试通过: 检测到正常的音频信号变化!");
   }
   
   Serial.println("=== 语音初始化完成 ===");
}

// 语音采集及百度转文字函数
String speech_use() {
  Serial.printf("\r\n=== 开始语音识别流程 ===\r\n");
  Serial.printf("时间戳: %lu ms\r\n", millis());
  
  // 显示系统状态
  Serial.printf("系统状态检查:\r\n");
  Serial.printf("- 空闲堆内存: %d 字节\r\n", ESP.getFreeHeap());
  Serial.printf("- 最大可分配块: %d 字节\r\n", ESP.getMaxAllocHeap());
  Serial.printf("- WiFi状态: %s\r\n", WiFi.status() == WL_CONNECTED ? "已连接" : "未连接");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("- WiFi IP: %s\r\n", WiFi.localIP().toString().c_str());
    Serial.printf("- WiFi信号强度: %d dBm\r\n", WiFi.RSSI());
  }
  
  digitalWrite(ledPin, HIGH);
  Serial.printf("LED指示灯已点亮\r\n");
  
  // 重置标志
  adc_start_flag = 1;
  adc_complete_flag = 0;
  Serial.printf("采集标志已重置\r\n");
  
  Serial.printf("\r\n--- 开始音频数据采集 ---\r\n");
  Serial.printf("目标采样点数: %d\r\n", data_len);
  Serial.printf("预期音频时长: %.1f 秒\r\n", (float)data_len / 16000.0);
  Serial.printf("数据缓冲区大小: %d 字节\r\n", sizeof(adc_data));
  
  // 等待I2S稳定
   Serial.printf("等待I2S稳定(100ms)...\r\n");
   unsigned long stabilizeStart = millis();
   delay(100);
   Serial.printf("I2S稳定等待完成，耗时: %lu ms\r\n", millis() - stabilizeStart);
   
   // 检查I2S状态
   int initialAvailable = I2S.available();
   Serial.printf("I2S初始状态 - available: %d\r\n", initialAvailable);
   
   // 清空I2S缓冲区
   if (initialAvailable > 0) {
     Serial.printf("清空I2S缓冲区中的%d个旧数据...\r\n", initialAvailable);
     for (int i = 0; i < initialAvailable && i < 100; i++) {
       I2S.read();
     }
     Serial.printf("缓冲区清空完成\r\n");
   }
   
   // 开始正式采集
   Serial.printf("\r\n开始正式音频采集...\r\n");
   unsigned long collectStart = millis();
   
   // 数据统计变量
   uint16_t lastValue = 0;
   int sameValueCount = 0;
   int totalWaitTime = 0;
   int maxWaitTime = 0;
   uint16_t minValue = 65535, maxValue = 0;
   unsigned long totalValue = 0;
   int zeroCount = 0;
   int maxValueCount = 0;
   
   for (int i = 0; i < data_len; i++) {
     // 等待I2S有数据可读
     int waitCount = 0;
     unsigned long waitStart = micros();
     
     while (I2S.available() == 0) {
       delayMicroseconds(10);
       waitCount++;
       if (waitCount > 1000) { // 避免无限等待
         Serial.printf("⚠️ 警告: I2S.available()长时间为0，索引: %d，等待次数: %d\r\n", i, waitCount);
         break;
       }
     }
     
     int waitTime = (micros() - waitStart);
     totalWaitTime += waitTime;
     if (waitTime > maxWaitTime) maxWaitTime = waitTime;
     
     // 读取数据并进行验证
     uint16_t rawValue = I2S.read();
     
     // 数据异常检测和修复
     if (i > 100) { // 前100个样本建立基准
       uint16_t expectedRange = maxValue - minValue;
       
       // 检测异常大的跳变
       if (expectedRange > 0 && expectedRange < 10000) {
         if (rawValue < minValue - expectedRange * 2 || rawValue > maxValue + expectedRange * 2) {
           Serial.printf("⚠️ 数据异常: 索引%d, 值%d, 预期范围%d-%d\r\n", 
                        i, rawValue, minValue - expectedRange * 2, maxValue + expectedRange * 2);
           
           // 使用前一个有效值
           if (i > 0) {
             rawValue = adc_data[i-1];
             Serial.printf("   已修复为前值: %d\r\n", rawValue);
           }
         }
       }
       
       // 检测明显的数据损坏（全0或全1）
       if (rawValue == 0 || rawValue == 65535) {
         if (i > 0 && adc_data[i-1] != rawValue) {
           Serial.printf("⚠️ 检测到边界值: 索引%d, 值%d\r\n", i, rawValue);
           rawValue = adc_data[i-1]; // 使用前值
         }
       }
     }
     
     adc_data[i] = rawValue;
     
     // 统计数据特征
     if (adc_data[i] < minValue) minValue = adc_data[i];
     if (adc_data[i] > maxValue) maxValue = adc_data[i];
     totalValue += adc_data[i];
     if (adc_data[i] == 0) zeroCount++;
     if (adc_data[i] == 65535) maxValueCount++;
     
     // 检查数据变化
     if (adc_data[i] == lastValue) {
       sameValueCount++;
     } else {
       if (sameValueCount > 100) {
         Serial.printf("📊 检测到%d个连续相同值: %d (索引%d-%d)\r\n", sameValueCount, lastValue, i-sameValueCount, i-1);
       }
       sameValueCount = 0;
       lastValue = adc_data[i];
     }
     
     // 早期异常检测 - 如果前1000个样本都是相同值，立即停止
     if (i >= 1000 && maxValue == minValue) {
       Serial.printf("\r\n❌ 严重错误: 前%d个样本都是相同值(%d)!\r\n", i+1, adc_data[i]);
       Serial.printf("🔧 麦克风故障诊断:\r\n");
       Serial.printf("1. 麦克风未连接或连接错误\r\n");
       Serial.printf("2. I2S模式与麦克风类型不匹配\r\n");
       Serial.printf("3. 引脚配置错误\r\n");
       Serial.printf("4. 麦克风电源问题\r\n");
       Serial.printf("\r\n💡 建议解决方案:\r\n");
       Serial.printf("1. 检查硬件连接\r\n");
       Serial.printf("2. 尝试不同的I2S模式\r\n");
       Serial.printf("3. 确认麦克风型号和引脚定义\r\n");
       Serial.printf("4. 测试麦克风在其他设备上是否正常\r\n");
       
       // 提前结束采集
       Serial.printf("\r\n⏹️  提前终止采集，避免浪费时间\r\n");
       break;
     }
     
     // 详细进度报告
     if (i % 1000 == 0) {
       float progress = (float)i / data_len * 100;
       unsigned long elapsed = millis() - collectStart;
       float avgWait = i > 0 ? (float)totalWaitTime / i : 0;
       int currentAvailable = I2S.available();
       
       Serial.printf("📈 进度: %.1f%% (%d/%d)\r\n", progress, i, data_len);
       Serial.printf("   当前值: %d, I2S可用: %d\r\n", adc_data[i], currentAvailable);
       Serial.printf("   平均等待: %.1fμs, 最大等待: %dμs\r\n", avgWait, maxWaitTime);
       Serial.printf("   已耗时: %lu ms, 预计剩余: %lu ms\r\n", elapsed, (unsigned long)((float)elapsed / (i+1) * (data_len - i - 1)));
       Serial.printf("   当前范围: %d-%d, 零值: %d, 满值: %d\r\n", minValue, maxValue, zeroCount, maxValueCount);
       
       // I2S缓冲区溢出检测和处理
       if (currentAvailable > 500) {
         Serial.printf("   ⚠️  警告: I2S缓冲区积压过多(%d)，清理中...\r\n", currentAvailable);
         // 快速清理多余数据，保留最新的
         int toSkip = currentAvailable - 50;
         for (int skip = 0; skip < toSkip; skip++) {
           I2S.read(); // 丢弃旧数据
         }
         Serial.printf("   已清理%d个旧数据，剩余: %d\r\n", toSkip, I2S.available());
       }
       
       // 实时数据质量警告
       if (i >= 500 && maxValue == minValue) {
         Serial.printf("   ⚠️  警告: 数据无变化，可能存在硬件问题!\r\n");
       }
       
       // 数据范围异常警告
       if (i >= 1000 && (maxValue - minValue) > 50000) {
         Serial.printf("   ⚠️  警告: 数据范围异常大(%d)，可能存在I2S读取问题!\r\n", maxValue - minValue);
       }
     }
   }
   
   unsigned long collectTime = millis() - collectStart;
   
   // 最终统计报告
   Serial.printf("\r\n--- 音频采集完成 ---\r\n");
   Serial.printf("📊 采集统计:\r\n");
   Serial.printf("   总耗时: %lu ms (预期: %lu ms)\r\n", collectTime, (unsigned long)(data_len * 1000.0 / 16000));
   Serial.printf("   平均采样率: %.1f Hz\r\n", (float)data_len * 1000.0 / collectTime);
   Serial.printf("   数据范围: %d - %d\r\n", minValue, maxValue);
   Serial.printf("   平均值: %.1f\r\n", (float)totalValue / data_len);
   Serial.printf("   零值数量: %d (%.2f%%)\r\n", zeroCount, (float)zeroCount / data_len * 100);
   Serial.printf("   满值数量: %d (%.2f%%)\r\n", maxValueCount, (float)maxValueCount / data_len * 100);
   Serial.printf("   最后连续相同值: %d\r\n", sameValueCount);
   Serial.printf("   平均等待时间: %.1fμs\r\n", (float)totalWaitTime / data_len);
   Serial.printf("   最大等待时间: %dμs\r\n", maxWaitTime);
   
   // 数据完整性检查
   Serial.printf("\r\n🔍 数据完整性检查...\r\n");
   bool dataValid = true;
   int invalidSamples = 0;
   
   // 检查数据质量
   if (maxValue - minValue > 60000) {
     Serial.printf("❌ 数据范围异常: %d (正常应小于10000)\r\n", maxValue - minValue);
     dataValid = false;
   }
   
   if (zeroCount > data_len * 0.1 || maxValueCount > data_len * 0.1) {
     Serial.printf("❌ 边界值过多: 零值%d, 满值%d\r\n", zeroCount, maxValueCount);
     dataValid = false;
   }
   
   // 检查连续相同值
   int maxConsecutive = 0;
   int currentConsecutive = 1;
   for (int i = 1; i < data_len; i++) {
     if (adc_data[i] == adc_data[i-1]) {
       currentConsecutive++;
     } else {
       if (currentConsecutive > maxConsecutive) {
         maxConsecutive = currentConsecutive;
       }
       currentConsecutive = 1;
     }
   }
   
   if (maxConsecutive > 1000) {
     Serial.printf("❌ 连续相同值过多: %d\r\n", maxConsecutive);
     dataValid = false;
   }
   
   if (!dataValid) {
     Serial.printf("⚠️  数据质量较差，将使用保守的处理方式\r\n");
   }
   
   // 音频增强处理
   Serial.printf("\r\n🎵 开始音频增强处理...\r\n");
   unsigned long enhanceStart = millis();
   
   // 根据数据质量选择处理策略
   if (!dataValid) {
     Serial.printf("   使用保守处理模式...\r\n");
     
     // 仅进行基本的数据清理
     for (int i = 0; i < data_len; i++) {
       // 移除明显的异常值
       if (adc_data[i] == 0 || adc_data[i] == 65535) {
         if (i > 0) {
           adc_data[i] = adc_data[i-1];
         } else {
           adc_data[i] = 32768; // 中间值
         }
       }
     }
     
     Serial.printf("   保守处理完成\r\n");
   } else {
     Serial.printf("   使用完整增强处理...\r\n");
     
     // 1. 噪声抑制 - 移除过小的信号
     uint16_t noiseThreshold = (maxValue - minValue) * 0.05; // 5%阈值
     int noiseSuppressed = 0;
     
     for (int i = 0; i < data_len; i++) {
       int16_t centered = (int16_t)adc_data[i] - (int16_t)(totalValue / data_len);
       if (abs(centered) < noiseThreshold) {
         adc_data[i] = totalValue / data_len; // 设为平均值
         noiseSuppressed++;
       }
     }
   
     // 2. 动态范围压缩 - 增强小信号，压缩大信号
     Serial.printf("   应用动态范围压缩...\r\n");
     uint16_t newMin = 65535, newMax = 0;
     unsigned long newTotal = 0;
     
     for (int i = 0; i < data_len; i++) {
       // 归一化到0-1范围
       float normalized = (float)(adc_data[i] - minValue) / (maxValue - minValue);
       
       // 应用压缩曲线 (平方根压缩)
       float compressed = sqrt(normalized);
       
       // 放大增益 (2倍)
       compressed *= 2.0;
       if (compressed > 1.0) compressed = 1.0;
       
       // 转换回16位
       adc_data[i] = (uint16_t)(compressed * 32767) + 16384; // 偏移到中心
       
       // 更新统计
       if (adc_data[i] < newMin) newMin = adc_data[i];
       if (adc_data[i] > newMax) newMax = adc_data[i];
       newTotal += adc_data[i];
     }
     
     // 3. 简单的低通滤波 - 平滑信号
     Serial.printf("   应用低通滤波...\r\n");
     for (int i = 1; i < data_len - 1; i++) {
       // 3点平均滤波
       uint32_t filtered = ((uint32_t)adc_data[i-1] + (uint32_t)adc_data[i] * 2 + (uint32_t)adc_data[i+1]) / 4;
       adc_data[i] = (uint16_t)filtered;
     }
   
     // 4. 音量标准化
     Serial.printf("   应用音量标准化...\r\n");
     float targetRMS = 20000.0; // 目标RMS值
     
     // 计算当前RMS
     unsigned long long sumSquares = 0;
     for (int i = 0; i < data_len; i++) {
       int32_t sample = (int32_t)adc_data[i] - 32768; // 转为有符号
       sumSquares += (unsigned long long)(sample * sample);
     }
     float currentRMS = sqrt((double)sumSquares / data_len);
     
     if (currentRMS > 100) { // 避免除零
       float gainFactor = targetRMS / currentRMS;
       if (gainFactor > 5.0) gainFactor = 5.0; // 限制最大增益
       
       for (int i = 0; i < data_len; i++) {
         int32_t sample = (int32_t)adc_data[i] - 32768;
         sample = (int32_t)(sample * gainFactor);
         
         // 防止溢出
         if (sample > 32767) sample = 32767;
         if (sample < -32768) sample = -32768;
         
         adc_data[i] = (uint16_t)(sample + 32768);
       }
     }
     
     unsigned long enhanceTime = millis() - enhanceStart;
     
     // 增强后统计
     uint16_t finalMin = 65535, finalMax = 0;
     unsigned long finalTotal = 0;
     for (int i = 0; i < data_len; i++) {
       if (adc_data[i] < finalMin) finalMin = adc_data[i];
       if (adc_data[i] > finalMax) finalMax = adc_data[i];
       finalTotal += adc_data[i];
     }
     
     Serial.printf("\r\n✨ 音频增强完成 (耗时: %lu ms)\r\n", enhanceTime);
     Serial.printf("📈 增强效果对比:\r\n");
     Serial.printf("   原始范围: %d - %d (变化: %d)\r\n", minValue, maxValue, maxValue - minValue);
     Serial.printf("   增强范围: %d - %d (变化: %d)\r\n", finalMin, finalMax, finalMax - finalMin);
     Serial.printf("   原始平均: %.1f\r\n", (float)totalValue / data_len);
     Serial.printf("   增强平均: %.1f\r\n", (float)finalTotal / data_len);
     Serial.printf("   噪声抑制: %d 个样本\r\n", noiseSuppressed);
     Serial.printf("   当前RMS: %.1f\r\n", currentRMS);
     Serial.printf("   增益系数: %.2f\r\n", targetRMS / currentRMS);
     
     // 5. 预加重滤波 - 增强高频成分，提高语音清晰度
     Serial.printf("   应用预加重滤波...\r\n");
     float preemphasis = 0.97; // 预加重系数
     
     // 从后往前处理，避免覆盖原始数据
     for (int i = data_len - 1; i > 0; i--) {
       int32_t current = (int32_t)adc_data[i] - 32768;
       int32_t previous = (int32_t)adc_data[i-1] - 32768;
       
       // 预加重公式: y[n] = x[n] - α * x[n-1]
       int32_t enhanced = current - (int32_t)(preemphasis * previous);
       
       // 防止溢出
       if (enhanced > 32767) enhanced = 32767;
       if (enhanced < -32768) enhanced = -32768;
       
       adc_data[i] = (uint16_t)(enhanced + 32768);
     }
     
     // 6. 语音活动检测和静音段处理
     Serial.printf("   检测语音活动段...\r\n");
     
     // 计算能量阈值
     unsigned long long totalEnergy = 0;
     for (int i = 0; i < data_len; i++) {
       int32_t sample = (int32_t)adc_data[i] - 32768;
       totalEnergy += (unsigned long long)(sample * sample);
     }
     float avgEnergy = (float)totalEnergy / data_len;
     float energyThreshold = avgEnergy * 0.1; // 10%阈值
     
     // 标记语音活动段
     int voiceSegments = 0;
     int silenceSegments = 0;
     bool inVoiceSegment = false;
     
     for (int i = 0; i < data_len; i += 160) { // 每10ms检查一次 (16000Hz / 100)
       unsigned long long segmentEnergy = 0;
       int segmentSize = (i + 160 < data_len) ? 160 : (data_len - i);
       
       for (int j = i; j < i + segmentSize; j++) {
         int32_t sample = (int32_t)adc_data[j] - 32768;
         segmentEnergy += (unsigned long long)(sample * sample);
       }
       
       float segmentAvgEnergy = (float)segmentEnergy / segmentSize;
       
       if (segmentAvgEnergy > energyThreshold) {
         if (!inVoiceSegment) {
           voiceSegments++;
           inVoiceSegment = true;
         }
       } else {
         if (inVoiceSegment) {
           silenceSegments++;
           inVoiceSegment = false;
         }
       }
     }
     
     // 7. 自适应增益控制
     Serial.printf("   应用自适应增益控制...\r\n");
     
     if (voiceSegments > 0) {
       // 根据语音段数量调整增益
       float adaptiveGain = 1.0;
       
       if (voiceSegments < 3) {
         adaptiveGain = 1.5; // 语音段少，可能说话声音小
       } else if (voiceSegments > 10) {
         adaptiveGain = 0.8; // 语音段多，可能有噪音
       }
       
       for (int i = 0; i < data_len; i++) {
         int32_t sample = (int32_t)adc_data[i] - 32768;
         sample = (int32_t)(sample * adaptiveGain);
         
         if (sample > 32767) sample = 32767;
         if (sample < -32768) sample = -32768;
         
         adc_data[i] = (uint16_t)(sample + 32768);
       }
       
       Serial.printf("   自适应增益: %.2f (基于%d个语音段)\r\n", adaptiveGain, voiceSegments);
     }
     
     // 最终质量评估
     uint16_t finalMin2 = 65535, finalMax2 = 0;
     unsigned long finalTotal2 = 0;
     for (int i = 0; i < data_len; i++) {
       if (adc_data[i] < finalMin2) finalMin2 = adc_data[i];
       if (adc_data[i] > finalMax2) finalMax2 = adc_data[i];
       finalTotal2 += adc_data[i];
     }
     
     Serial.printf("\r\n🎯 最终音频质量评估:\r\n");
     Serial.printf("   语音活动段: %d 个\r\n", voiceSegments);
     Serial.printf("   静音段: %d 个\r\n", silenceSegments);
     Serial.printf("   平均能量: %.1f\r\n", avgEnergy);
     Serial.printf("   能量阈值: %.1f\r\n", energyThreshold);
     Serial.printf("   最终范围: %d - %d\r\n", finalMin2, finalMax2);
     Serial.printf("   信噪比估计: %.1f dB\r\n", 20 * log10((finalMax2 - finalMin2) / sqrt(avgEnergy)));
     
     if (voiceSegments == 0) {
       Serial.printf("   ⚠️  警告: 未检测到明显的语音活动!\r\n");
     } else if (voiceSegments < 2) {
       Serial.printf("   ⚠️  警告: 语音活动较少，可能需要更大声说话!\r\n");
     } else {
       Serial.printf("   ✅ 检测到良好的语音信号!\r\n");
     }
   } // 结束完整增强处理
   
   adc_start_flag = 0;
  adc_complete_flag = 1;
  digitalWrite(ledPin, LOW);
  Serial.printf("音频数据采集完成\r\n");
  
  Serial.printf("\r\n=== 开始数据处理阶段 ===\r\n");
  
  // 数据质量检查
  Serial.printf("🔍 数据质量检查:\r\n");
  int uniqueValues = 0;
  uint16_t testValues[10] = {0};
  for (int i = 0; i < 10 && i < data_len; i++) {
    testValues[i] = adc_data[i];
    bool isUnique = true;
    for (int j = 0; j < i; j++) {
      if (testValues[i] == testValues[j]) {
        isUnique = false;
        break;
      }
    }
    if (isUnique) uniqueValues++;
  }
  Serial.printf("   前10个样本: ");
  for (int i = 0; i < 10 && i < data_len; i++) {
    Serial.printf("%d ", adc_data[i]);
  }
  Serial.printf("\r\n   前10个样本中唯一值数量: %d\r\n", uniqueValues);
  
  // 内存状态检查
  Serial.printf("💾 内存状态:\r\n");
  Serial.printf("   可用堆内存: %d 字节\r\n", ESP.getFreeHeap());
  Serial.printf("   最大可分配块: %d 字节\r\n", ESP.getMaxAllocHeap());
  
  // Base64编码过程
  Serial.printf("\r\n🔄 开始Base64编码...\r\n");
  unsigned long encodeStart = millis();
  
  // 计算原始数据大小
  size_t rawDataSize = sizeof(adc_data);
  Serial.printf("   原始数据大小: %d 字节 (%d 样本 × 2 字节)\r\n", rawDataSize, data_len);
  
  // 预估Base64大小
  size_t estimatedBase64Size = ((rawDataSize + 2) / 3) * 4;
  Serial.printf("   预估Base64大小: %d 字节\r\n", estimatedBase64Size);
  
  String base64Data = base64::encode((uint8_t*)adc_data, rawDataSize);
  
  unsigned long encodeTime = millis() - encodeStart;
  Serial.printf("   Base64编码完成，耗时: %lu ms\r\n", encodeTime);
  Serial.printf("   实际Base64大小: %d 字节\r\n", base64Data.length());
  Serial.printf("   Base64前50字符: %s...\r\n", base64Data.substring(0, 50).c_str());
  Serial.printf("   Base64后50字符: ...%s\r\n", base64Data.substring(base64Data.length()-50).c_str());
  
  // 构建JSON数据
  Serial.printf("\r\n📝 构建JSON请求...\r\n");
  unsigned long jsonStart = millis();
  
  memset(data_json, '\0', strlen(data_json));
  strcat(data_json, "{");
  strcat(data_json, "\"format\":\"pcm\",");
  strcat(data_json, "\"rate\":16000,");
  strcat(data_json, "\"dev_pid\":1537,");
  strcat(data_json, "\"channel\":1,");
  strcat(data_json, "\"cuid\":\"666666\",");
  strcat(data_json, "\"token\":\"24.44dcb81635df09305ad3a5c25e18b6ec.2592000.1756017189.282335-118663895\",");
  strcat(data_json, "\"len\":32000,");
  strcat(data_json, "\"speech\":\"");
  
  strcat(data_json, base64Data.c_str());
  strcat(data_json, "\"");
  strcat(data_json, "}");
  
  unsigned long jsonTime = millis() - jsonStart;
  Serial.printf("   JSON构建完成，耗时: %lu ms\r\n", jsonTime);
  Serial.printf("   JSON总大小: %d 字节\r\n", strlen(data_json));
  Serial.printf("   JSON头部: %.200s\r\n", data_json);
  Serial.printf("   JSON尾部: ...%s\r\n", &data_json[strlen(data_json)-100]);
  
  // 网络状态检查
  Serial.printf("\r\n🌐 网络状态检查:\r\n");
  Serial.printf("   WiFi状态: %s\r\n", WiFi.status() == WL_CONNECTED ? "已连接" : "未连接");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("   IP地址: %s\r\n", WiFi.localIP().toString().c_str());
    Serial.printf("   信号强度: %d dBm\r\n", WiFi.RSSI());
  } else {
    Serial.printf("WiFi连接已断开，状态: %d\r\n", WiFi.status());
    return "WiFi连接失败";
  }
  
  // 发送HTTP请求
  Serial.printf("\r\n📡 发送HTTP请求...\r\n");
  unsigned long requestStart = millis();
  
  int httpCode;
  http_client.setTimeout(30000); // 30秒超时
  http_client.begin("http://vop.baidu.com/server_api");
  http_client.addHeader("Content-Type", "application/json");
  
  Serial.printf("   请求URL: http://vop.baidu.com/server_api\r\n");
  Serial.printf("   请求方法: POST\r\n");
  Serial.printf("   Content-Type: application/json\r\n");
  Serial.printf("   请求体大小: %d 字节\r\n", strlen(data_json));
  
  httpCode = http_client.POST(data_json);
  unsigned long requestTime = millis() - requestStart;
  
  Serial.printf("\r\n📨 HTTP响应:\r\n");
  Serial.printf("   响应耗时: %lu ms\r\n", requestTime);
  Serial.printf("   响应代码: %d\r\n", httpCode);
  
  String result = "";
  if (httpCode > 0) {
    if (httpCode == HTTP_CODE_OK) {
      String response = http_client.getString();
      http_client.end();
      Serial.printf("收到响应，长度: %d\r\n", response.length());
      Serial.printf("响应内容: %s\r\n", response.c_str());
      
      // 解析JSON响应
      Serial.printf("开始解析JSON响应...\r\n");
      DynamicJsonDocument jsonDoc(512);
      DeserializationError error = deserializeJson(jsonDoc, response);
      
      if (error) {
        Serial.printf("JSON解析失败: %s\r\n", error.c_str());
      } else {
        Serial.printf("JSON解析成功\r\n");
        if (jsonDoc.containsKey("result") && jsonDoc["result"].is<JsonArray>() && jsonDoc["result"].size() > 0) {
          result = jsonDoc["result"][0].as<String>();
          Serial.printf("识别结果: %s\r\n", result.c_str());
        } else {
          Serial.printf("响应中没有找到result字段或result为空\r\n");
          if (jsonDoc.containsKey("err_msg")) {
            String err_msg = jsonDoc["err_msg"].as<String>();
            Serial.printf("错误信息: %s\r\n", err_msg.c_str());
            result = "API错误: " + err_msg;
          }
          if (jsonDoc.containsKey("err_no")) {
            int err_no = jsonDoc["err_no"].as<int>();
            Serial.printf("错误代码: %d\r\n", err_no);
            switch(err_no) {
              case 3300:
                Serial.printf("错误详情: 输入参数不正确\r\n");
                break;
              case 3301:
                Serial.printf("错误详情: 音频质量过差\r\n");
                break;
              case 3302:
                Serial.printf("错误详情: 鉴权失败\r\n");
                break;
              case 3303:
                Serial.printf("错误详情: 语音服务器后端问题\r\n");
                break;
              case 3304:
                Serial.printf("错误详情: 用户的请求QPS超限\r\n");
                break;
              case 3305:
                Serial.printf("错误详情: 用户的日pv（日请求量）超限\r\n");
                break;
              case 3307:
                Serial.printf("错误详情: 语音服务器后端识别出错问题\r\n");
                break;
              case 3308:
                Serial.printf("错误详情: 音频过长\r\n");
                break;
              case 3309:
                Serial.printf("错误详情: 音频数据问题\r\n");
                break;
              case 3310:
                Serial.printf("错误详情: 输入的音频文件过大\r\n");
                break;
              case 3311:
                Serial.printf("错误详情: 采样率rate参数不在选项里\r\n");
                break;
              case 3312:
                Serial.printf("错误详情: 音频格式format参数不在选项里\r\n");
                break;
              default:
                Serial.printf("未知的API错误代码: %d\r\n", err_no);
                break;
            }
          }
        }
      }
    } else {
      Serial.printf("[HTTP] 请求失败，错误码: %d, 错误信息: %s\r\n", httpCode, http_client.errorToString(httpCode).c_str());
    }
  } else {
     Serial.printf("[HTTP] 连接失败，错误码: %d\r\n", httpCode);
     
     // 详细的错误诊断
      switch(httpCode) {
        case -1:
        {
          Serial.printf("错误详情: 连接超时或DNS解析失败\r\n");
          Serial.printf("尝试ping百度服务器...\r\n");
          // 尝试连接到百度主页测试网络
          HTTPClient test_client;
          test_client.setTimeout(5000);
          if (test_client.begin("http://www.baidu.com")) {
            int test_code = test_client.GET();
            Serial.printf("百度主页连接测试结果: %d\r\n", test_code);
            test_client.end();
          } else {
            Serial.printf("无法连接到百度主页，可能是DNS问题\r\n");
          }
          break;
        }
        case -2:
          Serial.printf("错误详情: 内存不足\r\n");
          break;
        case -3:
          Serial.printf("错误详情: HTTP头部过大\r\n");
          break;
        case -4:
          Serial.printf("错误详情: HTTP负载过大\r\n");
          break;
        case -5:
          Serial.printf("错误详情: 流写入超时\r\n");
          break;
        case -6:
          Serial.printf("错误详情: 流读取超时\r\n");
          break;
        default:
          Serial.printf("未知错误码: %d\r\n", httpCode);
          break;
      }
   }
  
  // 总结
  unsigned long totalTime = millis() - collectStart;
  Serial.printf("\r\n=== 处理完成 ===\r\n");
  Serial.printf("📊 总体统计:\r\n");
  Serial.printf("   音频采集: %lu ms\r\n", collectTime);
  Serial.printf("   Base64编码: %lu ms\r\n", encodeTime);
  Serial.printf("   JSON构建: %lu ms\r\n", jsonTime);
  Serial.printf("   HTTP请求: %lu ms\r\n", requestTime);
  Serial.printf("   总耗时: %lu ms\r\n", totalTime);
  
  Serial.printf("=== Recognition complete ===\r\n");
  return result;
}