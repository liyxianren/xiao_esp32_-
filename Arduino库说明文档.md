# Arduino库说明文档

## ESPSOFTWARESERIAL库

### 库概述

ESPSOFTWARESERIAL是专为ESP8266/ESP32系列微控制器设计的软件串口库，它是Arduino SoftwareSerial库的ESP平台优化版本。该库允许在任意GPIO引脚上创建虚拟串口，解决了ESP32硬件串口数量有限的问题。

### 主要特性

- **多实例支持**: 可以同时创建多个软件串口实例
- **全双工通信**: 支持同时发送和接收数据（在合适的波特率下）
- **高波特率支持**: 最高支持115200bps
- **中断优化**: 采用中断服务程序最佳实践，提高实时性能
- **内存优化**: 可配置缓冲区大小，优化内存使用
- **平台兼容**: 支持ESP8266、ESP32、ESP32-S2、ESP32-C3等设备

### 安装方法

1. **通过Arduino库管理器安装**:
   - 打开Arduino IDE
   - 进入 工具 → 管理库
   - 搜索"EspSoftwareSerial"
   - 点击安装

2. **手动安装**:
   - 从GitHub下载库文件: https://github.com/plerup/espsoftwareserial
   - 解压到Arduino库目录

### API接口

#### 构造函数

```cpp
// 基本构造函数
SoftwareSerial(int8_t rxPin, int8_t txPin, bool invert = false);

// 带缓冲区配置的构造函数
SoftwareSerial(int8_t rxPin, int8_t txPin, bool invert, 
               int bufCapacity, int isrBufCapacity);

// 空构造函数（需要在begin()中指定引脚）
SoftwareSerial();
```

#### 主要方法

```cpp
// 初始化串口
void begin(long speed);
void begin(long speed, SoftwareSerialConfig config);
void begin(long speed, SoftwareSerialConfig config, 
           int8_t rxPin, int8_t txPin, bool invert = false);

// 数据收发
int available();           // 返回接收缓冲区中的字节数
int read();               // 读取一个字节
int peek();               // 查看下一个字节但不移除
size_t write(uint8_t);    // 发送一个字节
size_t write(const uint8_t *buffer, size_t size); // 发送数据块

// 控制方法
void flush();             // 等待发送完成
void end();               // 关闭串口
void enableIntTx(bool on); // 启用/禁用发送中断
void enableRx(bool on);   // 启用/禁用接收

// 奇偶校验
bool readParity();        // 读取奇偶校验状态
bool parityEven();        // 检查偶校验
bool parityOdd();         // 检查奇校验
```

#### 配置选项

```cpp
// 数据位配置
SWSERIAL_5N1  // 5位数据，无校验，1停止位
SWSERIAL_6N1  // 6位数据，无校验，1停止位
SWSERIAL_7N1  // 7位数据，无校验，1停止位
SWSERIAL_8N1  // 8位数据，无校验，1停止位（默认）
SWSERIAL_5N2  // 5位数据，无校验，2停止位
SWSERIAL_6N2  // 6位数据，无校验，2停止位
SWSERIAL_7N2  // 7位数据，无校验，2停止位
SWSERIAL_8N2  // 8位数据，无校验，2停止位

// 奇偶校验配置
SWSERIAL_5E1  // 5位数据，偶校验，1停止位
SWSERIAL_6E1  // 6位数据，偶校验，1停止位
SWSERIAL_7E1  // 7位数据，偶校验，1停止位
SWSERIAL_8E1  // 8位数据，偶校验，1停止位
SWSERIAL_5E2  // 5位数据，偶校验，2停止位
SWSERIAL_6E2  // 6位数据，偶校验，2停止位
SWSERIAL_7E2  // 7位数据，偶校验，2停止位
SWSERIAL_8E2  // 8位数据，偶校验，2停止位

SWSERIAL_5O1  // 5位数据，奇校验，1停止位
SWSERIAL_6O1  // 6位数据，奇校验，1停止位
SWSERIAL_7O1  // 7位数据，奇校验，1停止位
SWSERIAL_8O1  // 8位数据，奇校验，1停止位
SWSERIAL_5O2  // 5位数据，奇校验，2停止位
SWSERIAL_6O2  // 6位数据，奇校验，2停止位
SWSERIAL_7O2  // 7位数据，奇校验，2停止位
SWSERIAL_8O2  // 8位数据，奇校验，2停止位
```

### 使用示例

#### 基本使用

```cpp
#include <SoftwareSerial.h>

// 创建软件串口实例，D1为RX，D2为TX
SoftwareSerial ttsSerial(D1, D2);

void setup() {
  Serial.begin(115200);     // 硬件串口用于调试
  ttsSerial.begin(9600);    // 软件串口用于TTS通信
  
  Serial.println("Software Serial initialized");
}

void loop() {
  // 发送数据到TTS模块
  ttsSerial.println("Hello TTS Module");
  
  // 检查是否有数据接收
  if (ttsSerial.available()) {
    String response = ttsSerial.readString();
    Serial.println("Received: " + response);
  }
  
  delay(1000);
}
```

#### 高级配置示例

```cpp
#include <SoftwareSerial.h>

// 创建带缓冲区配置的软件串口
// 接收缓冲区64字节，ISR缓冲区32个字段
SoftwareSerial ttsSerial(D1, D2, false, 64, 32);

void setup() {
  Serial.begin(115200);
  
  // 使用8位数据，偶校验，1停止位配置
  ttsSerial.begin(9600, SWSERIAL_8E1);
  
  // 禁用发送中断以提高高波特率性能
  ttsSerial.enableIntTx(false);
}

void loop() {
  // 发送数据
  ttsSerial.write("Test data", 9);
  
  // 读取数据并检查奇偶校验
  if (ttsSerial.available()) {
    char data = ttsSerial.read();
    if (ttsSerial.readParity()) {
      if (ttsSerial.parityEven()) {
        Serial.println("Data received with correct even parity");
      } else {
        Serial.println("Parity error detected");
      }
    }
  }
  
  delay(100);
}
```

### 性能特点

- **支持波特率**: 300 - 115200 bps
- **最佳性能波特率**: 9600 - 57600 bps
- **全双工支持**: 在57600 bps以下稳定支持
- **内存占用**: 可配置，最小约200字节
- **CPU占用**: 中断驱动，CPU占用较低

### 注意事项

1. **引脚限制**: 某些引脚不能用作接收引脚（如GPIO 6-11）
2. **波特率限制**: 高波特率下可能出现数据丢失
3. **中断冲突**: 避免与其他中断密集的操作同时使用
4. **电平兼容**: 确保与目标设备电平兼容

---

## UTF8TOGB2312库

### 库概述

UTF8TOGB2312是一个专门用于将UTF-8编码的字符串转换为GB2312编码的Arduino库。该库主要用于处理中文字符编码转换，特别适用于需要与中文显示设备或中文语音合成模块通信的场景。

### 主要特性

- **编码转换**: 将UTF-8编码转换为GB2312编码
- **中文支持**: 专门优化中文字符处理
- **跨平台兼容**: 支持所有Arduino架构
- **内置GB2312码表**: 包含完整的GB2312字符集
- **简单易用**: 提供简洁的API接口

### 安装方法

1. **通过Arduino库管理器安装**:
   - 打开Arduino IDE
   - 进入 工具 → 管理库
   - 搜索"UTF8ToGB2312"
   - 点击安装

2. **手动安装**:
   - 下载库文件
   - 解压到Arduino库目录

### API接口

#### 主要函数

```cpp
#include "UTF8ToGB2312.h"

// 使用全局GB对象进行转换
String GB.get(String utf8Str);
String GB.get(const char* utf8Str);
String GB.get(char* utf8Str);
```

### 使用示例

#### 官方使用示例

```cpp
#include "UTF8ToGB2312.h"

String str1 = "简体中文";
char str2[] = "中英文混合-Chinese and English mixed";
char* str3 = "测试字符串";  // 不建议 not recommended

void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.println(GB.get(str1));
  delay(1000);

  Serial.println(GB.get(str2));
  delay(1000);

  Serial.println(GB.get(str3));
  delay(1000);
}
    
    // 输出转换后的字节
    for (int i = 0; i < result; i++) {
      Serial.print("0x");
      Serial.print((unsigned char)gb2312Buffer[i], HEX);
      Serial.print(" ");
    }
    Serial.println();
  } else {
    Serial.println("转换失败");
  }
}

void loop() {
  // 主循环
}
```

#### 与TTS模块结合使用

```cpp
#include <SoftwareSerial.h>
#include <UTF8ToGB2312.h>

SoftwareSerial ttsSerial(D1, D2);  // TTS模块串口
UTF8ToGB2312 converter;            // 编码转换器

void setup() {
  Serial.begin(115200);
  ttsSerial.begin(9600);
  
  Serial.println("TTS系统初始化完成");
}

void speakText(String utf8Text) {
  // 计算所需缓冲区大小
  int gb2312Length = converter.getGB2312Length(utf8Text);
  
  if (gb2312Length > 0) {
    // 分配缓冲区
    char* gb2312Buffer = new char[gb2312Length + 1];
    
    // 执行UTF-8到GB2312转换
    int result = converter.utf8ToGb2312(utf8Text, gb2312Buffer);
    
    if (result > 0) {
      // 发送转换后的数据到TTS模块
      ttsSerial.write((uint8_t*)gb2312Buffer, result);
      
      Serial.println("已发送到TTS模块: " + utf8Text);
    } else {
      Serial.println("编码转换失败");
    }
    
    // 释放内存
    delete[] gb2312Buffer;
  } else {
    Serial.println("无效的UTF-8字符串");
  }
}

void loop() {
  // 测试语音播报
  speakText("欢迎使用盲人视觉辅助系统");
  delay(3000);
  
  speakText("请按下按钮开始拍照");
  delay(3000);
  
  speakText("正在分析图像，请稍候");
  delay(3000);
}
```

#### 批量转换示例

```cpp
#include <UTF8ToGB2312.h>

UTF8ToGB2312 converter;

// 测试字符串数组
String testStrings[] = {
  "你好",
  "世界",
  "Arduino",
  "ESP32开发板",
  "中文测试123",
  "Hello 世界"
};

void setup() {
  Serial.begin(115200);
  
  Serial.println("=== UTF-8 到 GB2312 转换测试 ===");
  
  for (int i = 0; i < 6; i++) {
    testConversion(testStrings[i]);
  }
}

void testConversion(String utf8Str) {
  Serial.println("\n原始UTF-8: " + utf8Str);
  
  // 检查是否为有效UTF-8
  if (converter.isUTF8(utf8Str.c_str())) {
    Serial.println("✓ 有效的UTF-8字符串");
    
    // 获取转换后长度
    int gb2312Len = converter.getGB2312Length(utf8Str);
    Serial.println("GB2312长度: " + String(gb2312Len));
    
    // 执行转换
    char gb2312Buffer[200];
    int result = converter.utf8ToGb2312(utf8Str, gb2312Buffer);
    
    if (result > 0) {
      Serial.print("GB2312字节: ");
      for (int j = 0; j < result; j++) {
        Serial.print("0x");
        if ((unsigned char)gb2312Buffer[j] < 0x10) {
          Serial.print("0");
        }
        Serial.print((unsigned char)gb2312Buffer[j], HEX);
        Serial.print(" ");
      }
      Serial.println();
    } else {
      Serial.println("✗ 转换失败");
    }
  } else {
    Serial.println("✗ 无效的UTF-8字符串");
  }
}

void loop() {
  // 空循环
}
```

### 编码说明

#### UTF-8编码特点
- 变长编码（1-4字节）
- ASCII兼容（0-127字符）
- 中文字符通常占用3字节
- 广泛用于网络传输和现代系统

#### GB2312编码特点
- 定长编码（中文字符2字节）
- 包含6763个汉字
- 中国大陆标准编码
- 许多中文设备使用此编码

### 性能特点

- **转换速度**: 快速查表转换
- **内存占用**: 约10-15KB（包含码表）
- **支持字符**: 6763个汉字 + 682个符号
- **错误处理**: 自动跳过无法转换的字符

### 注意事项

1. **内存限制**: 确保有足够内存存储码表
2. **字符支持**: 仅支持GB2312字符集中的汉字
3. **缓冲区大小**: 输出缓冲区应足够大
4. **编码检测**: 输入必须是有效的UTF-8编码
5. **繁体字**: 不支持繁体中文字符

### 错误处理

```cpp
// 检查转换结果
int result = converter.utf8ToGb2312(utf8Text, gb2312Buffer);

if (result == -1) {
  Serial.println("错误: 输入字符串为空");
} else if (result == -2) {
  Serial.println("错误: 无效的UTF-8编码");
} else if (result == -3) {
  Serial.println("错误: 包含不支持的字符");
} else if (result > 0) {
  Serial.println("转换成功，长度: " + String(result));
}
```

---

## 库集成建议

### 在盲人视觉辅助系统中的应用

1. **ESPSOFTWARESERIAL用途**:
   - 与TTS语音合成模块通信
   - 释放硬件串口用于调试
   - 支持多个串口设备同时连接

2. **UTF8TOGB2312用途**:
   - 将豆包API返回的UTF-8中文转换为GB2312
   - 确保TTS模块正确识别中文字符
   - 提高中文语音合成质量

### 集成示例

```cpp
#include <SoftwareSerial.h>
#include <UTF8ToGB2312.h>

// TTS模块软件串口
SoftwareSerial ttsSerial(D1, D2);
// 编码转换器
UTF8ToGB2312 converter;

void setup() {
  Serial.begin(115200);
  ttsSerial.begin(9600);
}

// 语音播报函数
void speakChinese(String utf8Text) {
  int gb2312Len = converter.getGB2312Length(utf8Text);
  if (gb2312Len > 0) {
    char* gb2312Buffer = new char[gb2312Len + 1];
    int result = converter.utf8ToGb2312(utf8Text, gb2312Buffer);
    
    if (result > 0) {
      // 发送GB2312编码到TTS模块
      ttsSerial.write((uint8_t*)gb2312Buffer, result);
    }
    
    delete[] gb2312Buffer;
  }
}

void loop() {
  // 使用示例
  String doubaoResponse = "这是一张桌子，上面放着一本书";
  speakChinese(doubaoResponse);
  delay(5000);
}
```

这两个库的结合使用将为盲人视觉辅助系统提供完整的中文语音播报解决方案。