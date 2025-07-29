# HTTP流式传输优化计划

## 背景
文件名：http_stream_optimization_plan.md
创建于：2025-01-14
创建者：用户
主分支：main
任务分支：task/http_stream_optimization_20250114
目标文件：c:\Users\lenovo\Desktop\take_photos\doubao.cpp

## 任务描述
优化send_doubao_request_from_file函数，使用流式传输替代当前的String拼接方式，解决4.3秒HTTP发送延迟问题。

## 当前问题分析

### 性能瓶颈
1. **String拼接开销**：108KB JSON数据通过String逐步拼接，频繁内存重分配
2. **内存压力**：整个JSON文件加载到内存，占用大量RAM
3. **阻塞式读取**：先完整读取文件，再发送HTTP请求，串行处理
4. **内存碎片**：频繁malloc/free操作导致内存碎片化

### 当前实现分析
- 使用4KB块读取JSON文件
- 通过String += 操作拼接数据
- jsonPayload.reserve()预分配内存
- 最终调用doubao_http_client.POST(jsonPayload)

## 提议的解决方案

### 方案1：WiFiClient流式传输（推荐）
**核心思路**：直接从SD卡读取数据流式传输到HTTP连接

**技术要点**：
- 使用WiFiClient直接管理TCP连接
- 手动构建HTTP请求头
- 分块读取SD卡数据并直接写入TCP流
- 避免中间String缓冲区

**优势**：
- 内存占用最小（仅需8-16KB缓冲区）
- 延迟最低（边读边发）
- 最大兼容性

**风险**：
- 需要手动处理HTTP协议细节
- 错误处理复杂度增加

### 方案2：HTTPClient流式API优化
**核心思路**：使用HTTPClient的流式发送方法

**技术要点**：
- 使用doubao_http_client.sendRequest()方法
- 传入SD文件流作为数据源
- 保持现有错误处理逻辑

**优势**：
- 代码改动最小
- 保持现有架构
- 错误处理简单

**风险**：
- 依赖HTTPClient库实现质量
- 可能存在内部缓冲

### 方案3：分块传输编码
**核心思路**：使用HTTP chunked transfer encoding

**技术要点**：
- 设置Transfer-Encoding: chunked头
- 分块发送数据，每块包含大小信息
- 最后发送0大小块表示结束

**优势**：
- 标准HTTP协议支持
- 服务器端处理简单
- 可以边读边发

**风险**：
- 需要确认豆包API支持chunked编码
- 实现复杂度中等

## 实施计划

### 阶段1：WiFiClientSecure流式传输实现

**文件修改**：
- `c:\Users\lenovo\Desktop\take_photos\doubao.cpp`
- `c:\Users\lenovo\Desktop\take_photos\doubao.h`

**主要函数修改**：`send_doubao_request_from_file`

**新增函数**：`send_doubao_request_stream` (流式传输版本)

**核心架构更改**：
1. **HTTPS连接管理**：使用WiFiClientSecure替代HTTPClient
2. **URL解析**：手动解析DOUBAO_API_URL获取host和path
3. **HTTP协议实现**：手动构建完整HTTP/1.1请求
4. **流式传输**：直接从SD卡读取并写入TCP流
5. **内存优化**：使用固定8KB缓冲区，避免String拼接

**详细实现步骤**：

#### 步骤1：添加新的包含文件和常量
```cpp
#include <WiFiClientSecure.h>

// 流式传输配置
const size_t STREAM_BUFFER_SIZE = 8192;  // 8KB流式缓冲区
const int CONNECT_TIMEOUT = 5000;        // 5秒连接超时
const int SEND_TIMEOUT = 15000;          // 15秒发送超时
const int RECV_TIMEOUT = 20000;          // 20秒接收超时
```

#### 步骤2：实现URL解析函数
```cpp
bool parse_doubao_url(String& host, String& path, int& port) {
  // 解析 "https://ark.cn-beijing.volces.com/api/v3/chat/completions"
  String url = DOUBAO_API_URL;
  if (!url.startsWith("https://")) return false;
  
  url = url.substring(8); // 移除 "https://"
  int pathIndex = url.indexOf('/');
  if (pathIndex == -1) {
    host = url;
    path = "/";
  } else {
    host = url.substring(0, pathIndex);
    path = url.substring(pathIndex);
  }
  port = 443; // HTTPS默认端口
  return true;
}
```

#### 步骤3：实现流式传输核心函数
```cpp
String send_doubao_request_stream(const char* jsonFilePath) {
  // 1. 网络连接检查和文件验证（保持现有逻辑）
  // 2. 创建WiFiClientSecure连接
  // 3. 建立HTTPS连接到豆包API
  // 4. 发送HTTP请求头
  // 5. 流式传输JSON文件内容
  // 6. 接收和解析HTTP响应
  // 7. 清理资源和返回结果
}
```

#### 步骤4：HTTP请求头构建
```cpp
String buildHttpHeaders(size_t contentLength) {
  String headers = "POST /api/v3/chat/completions HTTP/1.1\r\n";
  headers += "Host: ark.cn-beijing.volces.com\r\n";
  headers += "Content-Type: application/json\r\n";
  headers += "Authorization: Bearer " + String(DOUBAO_API_KEY) + "\r\n";
  headers += "Accept: application/json\r\n";
  headers += "Content-Length: " + String(contentLength) + "\r\n";
  headers += "Connection: close\r\n";
  headers += "\r\n";
  return headers;
}
```

#### 步骤5：流式数据传输循环
```cpp
bool streamFileToClient(WiFiClientSecure& client, File& jsonFile, size_t fileSize) {
  uint8_t buffer[STREAM_BUFFER_SIZE];
  size_t totalSent = 0;
  unsigned long startTime = millis();
  
  while (jsonFile.available() && totalSent < fileSize) {
    size_t bytesToRead = min((size_t)STREAM_BUFFER_SIZE, fileSize - totalSent);
    size_t bytesRead = jsonFile.readBytes((char*)buffer, bytesToRead);
    
    if (bytesRead == 0) break;
    
    size_t bytesSent = client.write(buffer, bytesRead);
    if (bytesSent != bytesRead) {
      Serial.printf("❌ 发送数据失败: 期望%d，实际%d\n", bytesRead, bytesSent);
      return false;
    }
    
    totalSent += bytesSent;
    
    // 进度监控
    if (totalSent % (32 * 1024) == 0) { // 每32KB显示进度
      unsigned long elapsed = millis() - startTime;
      float speed = (float)totalSent / elapsed; // KB/s
      Serial.printf("传输进度: %.1f%% (速度: %.1f KB/s)\n", 
                    (float)totalSent / fileSize * 100.0, speed);
    }
  }
  
  return totalSent == fileSize;
}
```

**新增功能**：
- HTTPS证书验证跳过（client.setInsecure()）
- 连接状态实时监控
- 传输速度统计和显示
- 分段进度报告
- 详细错误诊断
- 超时处理优化

### 阶段2：性能监控和调试

**监控指标**：
- 连接建立时间
- 数据传输速度
- 内存使用峰值
- 总传输时间

**调试功能**：
- 详细的传输日志
- 网络状态诊断
- 性能基准测试

## 技术规范

### 缓冲区设计
```cpp
const size_t STREAM_BUFFER_SIZE = 8192; // 8KB流式缓冲区
const size_t HTTP_HEADER_BUFFER = 1024; // 1KB HTTP头缓冲区
```

### 连接参数
```cpp
const int CONNECT_TIMEOUT = 5000;    // 5秒连接超时
const int SEND_TIMEOUT = 15000;      // 15秒发送超时
const int RECV_TIMEOUT = 20000;      // 20秒接收超时
```

### 错误处理策略
- 连接失败：重试3次，间隔1秒
- 发送超时：记录位置，尝试续传
- 接收错误：完整错误信息记录

### 性能目标
- **当前耗时**：4.3秒
- **目标耗时**：1.5-2.0秒
- **内存使用**：从108KB降至16KB以下
- **传输速度**：提升至50-100KB/s

## 风险评估

### 高风险
- WiFiClient API兼容性问题
- 网络不稳定导致传输中断
- 豆包API对流式传输的支持

### 中风险
- HTTP协议实现细节错误
- 内存泄漏风险
- 超时参数调优

### 低风险
- 性能提升不达预期
- 调试信息过多影响性能

## 回滚计划

如果流式传输出现问题：
1. 保留原始String拼接代码作为备份
2. 添加配置开关选择传输方式
3. 快速回滚到稳定版本

## 测试计划

### 功能测试
- 正常图片分析流程
- 大文件传输测试
- 网络中断恢复测试

### 性能测试
- 传输速度基准测试
- 内存使用监控
- 并发请求测试

### 兼容性测试
- 不同网络环境测试
- 不同文件大小测试
- 长时间稳定性测试

## 任务进度

待开始实施...

## 最终审查

待完成...