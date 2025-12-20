# 盲人视觉辅助系统 (Visual Assistant System for the Blind)

基于 XIAO ESP32S3 Sense 开发板的智能视觉辅助系统，专为盲人用户设计，通过语音交互和图像分析提供环境感知能力。

## 项目概述

本项目是一个完整的盲人视觉辅助解决方案，集成了摄像头拍照、语音识别、图像分析和异步任务管理等功能。用户只需按下按钮，系统会自动拍照并录音，然后将图片和语音问题发送给豆包AI进行分析，最终返回详细的图像描述。

### 核心特性

- **一键操作**: 单按钮触发拍照和语音录制
- **并发处理**: 同时进行拍照和语音识别，提高响应速度
- **智能分析**: 基于豆包AI的图像理解和描述
- **流式传输**: 优化大文件传输，支持高分辨率图像
- **异步架构**: FreeRTOS多任务管理，确保系统稳定性
- **内存优化**: 智能内存池管理，避免内存碎片

## 硬件要求

### 主控板
- **XIAO ESP32S3 Sense** 开发板
  - 双核 Xtensa LX7 处理器
  - 8MB PSRAM
  - 8MB Flash
  - 板载摄像头 (OV2640)
  - 板载PDM麦克风
  - WiFi/蓝牙连接

### 外设
- **按钮**: 连接到 D5 (信号) 和 D6 (电源)
- **SD卡**: 用于存储图片和临时文件
- **WiFi网络**: 用于API通信

## 软件架构

### 模块组成

```
盲人视觉辅助系统
├── 主控制器 (take_photos.ino)
│   ├── 按钮检测与防抖
│   ├── WiFi连接管理
│   └── 系统初始化
├── 摄像头模块 (camera.cpp/h)
│   ├── 相机初始化
│   ├── 图片拍摄
│   └── SD卡存储
├── 语音模块 (baidu.cpp/h)
│   ├── I2S音频采集
│   ├── 百度语音识别
│   └── WAV文件保存
├── 图像分析模块 (doubao.cpp/h)
│   ├── Base64图像编码
│   ├── JSON请求构建
│   ├── 豆包API通信
│   └── 流式数据传输
└── 异步管理器 (async_manager.cpp/h)
    ├── 多任务调度
    ├── 内存池管理
    ├── 任务状态跟踪
    └── 并发控制
```

### 工作流程

1. **用户交互**: 按下按钮触发系统
2. **并发采集**: 同时启动拍照和语音录制任务
3. **数据处理**: 
   - 图片保存到SD卡
   - 音频发送到百度API进行语音识别
4. **智能分析**: 将图片和识别的文字发送给豆包AI
5. **结果返回**: 获取图像描述结果
6. **状态管理**: 异步任务状态跟踪和清理

## 技术特点

### 1. 异步并发架构
- 基于FreeRTOS的多任务设计
- 支持拍照、语音识别、图像分析的并发执行
- 智能任务调度和资源管理

### 2. 内存优化
- 预分配内存池 (4块 x 64KB)
- 流式Base64编码，避免大内存占用
- 智能内存回收和碎片整理

### 3. 流式数据处理
- 大图片分块Base64编码
- 流式JSON构建到SD卡
- 优化网络传输性能

### 4. 音频处理
- ESP-IDF原生I2S驱动
- 16kHz PCM音频采集
- DC偏移移除和音频预处理

### 5. 网络通信
- WiFi自动重连机制
- HTTPS安全传输
- 错误重试和超时处理

## API接口

### 摄像头模块
```cpp
void camerainit();                           // 相机初始化
bool camera_take_photo(const char* fileName); // 拍照功能
```

### 语音模块
```cpp
void speechinit();        // 语音系统初始化
String speech_use();      // 语音识别
void save_wav_file(const char* mode); // 保存WAV文件
```

### 图像分析模块
```cpp
void doubao_init();       // 豆包API初始化
String doubao_analyze_image(const char* imagePath, const String& question);
String encode_image_to_base64(const char* imagePath);
bool create_json_to_sd_file(const char* imagePath, const String& question, const char* jsonFilePath);
```

### 异步管理器
```cpp
bool init();              // 初始化异步管理器
int addTask(TaskType type, const char* filename, const String& question);
bool isTaskCompleted(int taskId);
String getTaskResult(int taskId);
```

## 配置说明

### WiFi配置
```cpp
const char* ssid = "YOUR_WIFI_NAME";     // WiFi名称
const char* password = "YOUR_PASSWORD";  // WiFi密码
```

### API配置
```cpp
// 豆包API配置
#define DOUBAO_API_URL "https://ark.cn-beijing.volces.com/api/v3/chat/completions"
#define DOUBAO_API_KEY "your_api_key"  // 需要替换为实际的API密钥
#define DOUBAO_MODEL "doubao-1-5-vision-pro-32k-250115"
```

### 硬件引脚配置
```cpp
#define button_pwr D6      // 按钮电源引脚
#define button_signal D5   // 按钮信号引脚
```

## 依赖库

### Arduino IDE库
- ESP32开发板支持包 (v2.0.0+)
- ArduinoJson (v6.19.0+)
- WiFi库 (ESP32内置)
- HTTPClient库 (ESP32内置)

### ESP32系统库
- esp_camera.h (摄像头驱动)
- driver/i2s.h (音频驱动)
- mbedtls/base64.h (Base64编码)
- FS.h, SD.h, SPI.h (文件系统)
- freertos/ (多任务系统)

## 安装和使用

### 1. 硬件连接
1. 将按钮连接到D5和D6引脚
2. 插入SD卡到开发板
3. 确保摄像头和麦克风正常工作

### 2. 软件配置
1. 安装Arduino IDE和ESP32开发板支持
2. 安装所需依赖库
3. 修改WiFi和API配置
4. 编译并上传代码

### 3. 使用方法
1. 系统启动后自动连接WiFi
2. 按下按钮触发拍照和录音
3. 等待系统处理和分析
4. 通过串口监视器查看结果

## 性能指标

- **拍照分辨率**: 最高1600x1200 (UXGA)
- **音频采样率**: 16kHz, 16位, 单声道
- **录音时长**: 5秒
- **并发任务**: 最多3个同时执行
- **内存池**: 256KB (4块x64KB)
- **响应时间**: 拍照+语音识别 < 10秒

## 待开发功能

### TTS语音播报模块
当前系统缺少TTS (Text-to-Speech) 语音播报功能，计划添加以下特性：

- **语音合成**: 将豆包AI的分析结果转换为语音
- **音频播放**: 通过I2S DAC或PWM输出音频
- **音量控制**: 可调节播报音量
- **语速控制**: 适合盲人用户的播报速度
- **中断机制**: 支持按钮中断播报

### 建议的TTS实现方案
1. **在线TTS**: 集成百度TTS API或其他云端服务
2. **离线TTS**: 使用ESP32-S3的AI加速功能
3. **混合方案**: 常用词汇离线，复杂内容在线

## 故障排除

### 常见问题
1. **WiFi连接失败**: 检查SSID和密码配置
2. **摄像头初始化失败**: 检查硬件连接和PSRAM
3. **SD卡读写错误**: 确认SD卡格式和容量
4. **语音识别失败**: 检查网络连接和麦克风
5. **内存不足**: 减少并发任务数量

### 调试方法
- 使用串口监视器查看详细日志
- 检查任务状态和内存使用情况
- 验证API密钥和网络连接

## 贡献指南

欢迎提交Issue和Pull Request来改进项目：

1. Fork项目仓库
2. 创建功能分支
3. 提交代码更改
4. 创建Pull Request

## 许可证

本项目采用MIT许可证，详见LICENSE文件。

## 联系方式

如有问题或建议，请通过以下方式联系：
- 项目Issues页面
- 邮箱: [your-email@example.com]

---

**注意**: 本项目仅供学习和研究使用，请确保遵守相关API服务的使用条款和隐私政策。