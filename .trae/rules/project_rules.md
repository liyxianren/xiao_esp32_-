# 盲人视觉辅助系统项目规则

## 项目概述

本项目是基于XIAO ESP32S3 Sense开发板的盲人视觉辅助系统，集成摄像头拍照、语音识别、图像分析和异步任务管理等功能。

## 代码组织规范

### 文件结构

```
take_photos/
├── take_photos.ino          # 主控制器文件
├── camera.cpp/h             # 摄像头模块
├── baidu.cpp/h              # 语音识别模块
├── doubao.cpp/h             # 图像分析模块
├── async_manager.cpp/h      # 异步任务管理器
├── camera_pins.h            # 摄像头引脚定义
├── camera_index.h           # 摄像头索引定义
└── README.md                # 项目说明文档
```

### 模块职责

- **主控制器**: 负责系统初始化、按钮检测、WiFi管理
- **摄像头模块**: 负责相机初始化、拍照、SD卡存储
- **语音模块**: 负责I2S音频采集、百度语音识别、WAV文件保存
- **图像分析模块**: 负责Base64编码、JSON构建、豆包API通信
- **异步管理器**: 负责多任务调度、内存池管理、任务状态跟踪

## 编码规范

### 命名约定

#### 函数命名
- 使用小写字母和下划线：`camera_take_photo()`
- 模块前缀：`camera_`, `speech_`, `doubao_`, `async_`
- 初始化函数：`modulename_init()` 或 `modulenameinit()`

#### 变量命名
- 全局变量使用小写字母和下划线：`button_signal`, `button_pwr`
- 常量使用大写字母和下划线：`DOUBAO_API_URL`, `MEMORY_POOL_SIZE`
- 布尔变量使用描述性名称：`isTaskCompleted`, `isSystemBusy`

#### 文件命名
- 头文件使用`.h`扩展名
- 实现文件使用`.cpp`扩展名
- 主文件使用`.ino`扩展名

### 代码风格

#### 缩进和格式
- 使用2个空格进行缩进
- 大括号采用K&R风格
- 函数参数过长时换行对齐

#### 注释规范
- 函数注释说明功能、参数、返回值
- 复杂逻辑添加行内注释
- 模块顶部添加功能说明注释

```cpp
/**
 * 拍照功能
 * @param fileName 图片文件名
 * @return 拍照是否成功
 */
bool camera_take_photo(const char* fileName);
```

## 硬件配置规范

### 引脚定义
- 按钮信号引脚：`D5`
- 按钮电源引脚：`D6`
- 所有引脚定义集中在头文件中

### 硬件要求
- 主控板：XIAO ESP32S3 Sense
- 存储：SD卡（用于图片和临时文件）
- 网络：WiFi连接（用于API通信）

## API配置规范

### WiFi配置
```cpp
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_PASSWORD";
```

### 豆包API配置
```cpp
#define DOUBAO_API_URL "https://ark.cn-beijing.volces.com/api/v3/chat/completions"
#define DOUBAO_API_KEY "your_api_key"
#define DOUBAO_MODEL "doubao-1-5-vision-pro-32k-250115"
```

### 安全规范
- API密钥不得硬编码在代码中
- 敏感信息应通过配置文件或环境变量管理
- 网络通信使用HTTPS加密

## 内存管理规范

### 内存池配置
- 内存池大小：4块 × 64KB
- Base64缓冲区：32KB
- JSON缓冲区：16KB

### 内存使用原则
- 优先使用内存池分配
- 及时释放不再使用的内存
- 避免内存碎片化
- 监控内存使用情况

## 异步任务规范

### 任务类型
```cpp
enum TaskType {
  TASK_PHOTO,    // 拍照任务
  TASK_SPEECH,   // 语音识别任务
  TASK_DOUBAO,   // 图像分析任务
  TASK_IDLE      // 空闲状态
};
```

### 任务状态
```cpp
enum TaskStatus {
  STATUS_PENDING,    // 等待执行
  STATUS_RUNNING,    // 正在执行
  STATUS_COMPLETED,  // 执行完成
  STATUS_FAILED      // 执行失败
};
```

### 并发控制
- 最大并发任务数：3个
- 任务队列大小：10个
- 使用FreeRTOS信号量进行同步

## 错误处理规范

### 错误类型
- 硬件初始化错误
- 网络连接错误
- API调用错误
- 内存分配错误
- 文件操作错误

### 错误处理策略
- 关键错误立即返回错误码
- 网络错误实现重试机制
- 内存错误触发清理操作
- 记录详细错误信息用于调试

## 性能要求

### 响应时间
- 按钮响应：< 100ms
- 拍照完成：< 3秒
- 语音识别：< 5秒
- 图像分析：< 10秒

### 资源限制
- 最大图片分辨率：1600×1200 (UXGA)
- 音频采样率：16kHz, 16位, 单声道
- 录音时长：5秒
- WiFi连接超时：30秒

## 测试规范

### 单元测试
- 每个模块提供测试函数
- 测试覆盖核心功能
- 模拟异常情况

### 集成测试
- 端到端功能测试
- 并发任务测试
- 长时间运行稳定性测试

### 硬件测试
- 摄像头功能测试
- 麦克风录音测试
- SD卡读写测试
- 按钮响应测试

## 调试规范

### 日志级别
- ERROR：系统错误
- WARN：警告信息
- INFO：一般信息
- DEBUG：调试信息

### 调试工具
- 串口监视器查看日志
- 任务状态监控
- 内存使用统计
- 网络连接状态

## 版本控制规范

### 分支策略
- `main`：主分支，稳定版本
- `develop`：开发分支
- `feature/*`：功能分支
- `bugfix/*`：修复分支

### 提交规范
- 提交信息使用中文
- 格式：`[模块] 功能描述`
- 例如：`[camera] 添加高分辨率拍照支持`

## 文档规范

### 代码文档
- 每个模块提供详细的API文档
- 函数参数和返回值说明
- 使用示例和注意事项

### 项目文档
- README.md：项目概述和使用指南
- 安装配置文档
- 故障排除指南
- 性能优化建议

## 依赖管理

### Arduino库依赖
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

## 安全规范

### 数据安全
- 图片和音频文件本地存储
- API通信使用HTTPS加密
- 不在代码中硬编码敏感信息

### 隐私保护
- 遵守相关API服务使用条款
- 用户数据不做永久存储
- 临时文件及时清理

## 扩展规范

### 模块扩展
- 新增模块遵循现有命名规范
- 提供标准的初始化和清理接口
- 集成到异步任务管理器

### 功能扩展
- TTS语音播报模块（待开发）
- 离线图像识别功能
- 多语言支持
- 用户个性化设置

## 维护规范

### 定期维护
- 检查依赖库更新
- 性能监控和优化
- 安全漏洞扫描
- 文档更新

### 问题反馈
- 使用GitHub Issues跟踪问题
- 提供详细的错误信息和复现步骤
- 及时响应用户反馈

---

**注意**: 本项目规则文档应与项目发展同步更新，确保规范的时效性和实用性。