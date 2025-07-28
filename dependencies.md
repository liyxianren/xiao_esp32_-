# 项目依赖和库要求

## Arduino IDE 库依赖

### 必需库
以下库需要通过Arduino IDE的库管理器安装：

1. **ESP32 开发板支持包**
   - 在Arduino IDE中添加ESP32开发板URL：`https://dl.espressif.com/dl/package_esp32_index.json`
   - 安装 "ESP32 by Espressif Systems"

2. **ArduinoJson**
   - 版本：6.x 或更高
   - 用途：JSON数据解析和构建
   - 安装：库管理器搜索 "ArduinoJson"

3. **WiFi库**
   - ESP32内置，无需额外安装
   - 用途：WiFi连接管理

4. **HTTPClient库**
   - ESP32内置，无需额外安装
   - 用途：HTTP请求处理

### 系统库（ESP32内置）
以下库是ESP32开发环境内置的，无需额外安装：

1. **esp_camera.h**
   - 用途：相机控制和图像捕获

2. **driver/i2s.h**
   - 用途：I2S音频接口控制

3. **mbedtls/base64.h**
   - 用途：Base64编码/解码

4. **FS.h 和 SD.h**
   - 用途：文件系统和SD卡操作

5. **SPI.h**
   - 用途：SPI通信接口

## 硬件要求

### 开发板
- **XIAO ESP32S3 Sense**
  - 内置相机模块
  - 内置PDM麦克风
  - 支持PSRAM
  - WiFi连接能力

### 外部硬件
1. **MicroSD卡**
   - 容量：建议8GB或以上
   - 格式：FAT32
   - 用途：存储拍摄的图片和录音文件

2. **按钮**
   - 连接到引脚D5（信号）和D6（电源）
   - 用途：触发拍照和语音识别

## 编译配置

### Arduino IDE 设置
1. **开发板选择**："XIAO_ESP32S3"
2. **分区方案**："Huge APP (3MB No OTA/1MB SPIFFS)"
3. **PSRAM**："Enabled"
4. **上传速度**：921600
5. **CPU频率**：240MHz (WiFi/BT)

### 编译器标志
项目会自动定义以下宏：
```cpp
#define CAMERA_MODEL_XIAO_ESP32S3  // 相机模型定义
```

## 内存要求

### 堆内存
- **最小要求**：200KB可用堆内存
- **推荐配置**：300KB或以上
- **用途**：图片缓冲、Base64编码、JSON构建

### PSRAM
- **要求**：必须启用PSRAM
- **用途**：相机帧缓冲区、大文件处理

## 网络要求

### WiFi连接
- **频段**：2.4GHz WiFi网络
- **安全性**：支持WPA/WPA2
- **稳定性**：建议信号强度 > -70dBm

### 互联网访问
项目需要访问以下API端点：
1. **百度语音识别API**
   - `http://vop.baidu.com/server_api`
2. **豆包视觉理解API**
   - `https://ark.cn-beijing.volces.com/api/v3/chat/completions`

## 文件结构

```
take_photos/
├── take_photos.ino          # 主程序文件
├── camera.h                 # 相机功能头文件
├── camera.cpp               # 相机功能实现
├── camera_pins.h            # 相机引脚定义
├── baidu.h                  # 百度语音API头文件
├── baidu.cpp                # 百度语音API实现
├── doubao.h                 # 豆包API头文件
├── doubao.cpp               # 豆包API实现
├── doubao_config.md         # 豆包配置说明
├── dependencies.md          # 本文件
└── douobao.txt             # 豆包API文档
```

## 安装步骤

### 1. 准备Arduino IDE
```bash
# 1. 下载并安装Arduino IDE 2.x
# 2. 添加ESP32开发板支持
# 3. 安装必需的库
```

### 2. 配置开发板
```bash
# 1. 选择正确的开发板型号
# 2. 设置分区方案和PSRAM
# 3. 配置上传参数
```

### 3. 配置API密钥
```cpp
// 在 doubao.h 中修改
#define DOUBAO_API_KEY "your_actual_api_key"
#define DOUBAO_MODEL "your_model_endpoint"
```

### 4. 上传代码
```bash
# 1. 连接XIAO ESP32S3到电脑
# 2. 选择正确的串口
# 3. 编译并上传代码
```

## 故障排除

### 编译错误
1. **库未找到**：检查库是否正确安装
2. **内存不足**：调整分区方案
3. **相机初始化失败**：检查硬件连接

### 运行时错误
1. **WiFi连接失败**：检查网络配置
2. **SD卡错误**：检查SD卡格式和连接
3. **API调用失败**：检查网络和API密钥

### 性能优化
1. **启用PSRAM**：提高内存可用性
2. **调整图片质量**：平衡质量和处理速度
3. **优化网络设置**：确保稳定的WiFi连接

## 版本兼容性

- **Arduino IDE**：2.0 或更高版本
- **ESP32 Core**：2.0.0 或更高版本
- **ArduinoJson**：6.19.0 或更高版本

## 技术支持

如果遇到依赖相关问题：
1. 检查库版本兼容性
2. 验证开发板配置
3. 查看串口输出的错误信息
4. 确认硬件连接正确