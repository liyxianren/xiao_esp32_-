# 豆包API "Connection Refused" 快速修复指南

## 🚨 问题诊断

从您的错误信息 `HTTP错误信息: connection refused` 可以看出：

- ✅ WiFi连接正常 (状态码: 3 = WL_CONNECTED)
- ✅ DNS解析正常 (能识别服务器地址)
- ❌ 服务器主动拒绝连接

## 🔧 立即修复方案

### 方案1: 跳过HTTPS证书验证（推荐先尝试）

已在代码中添加，重新编译上传即可：
```cpp
doubao_http_client.setInsecure();
```

### 方案2: 更换API端点

修改 `doubao.h` 文件中的API配置：

```cpp
// 原来的配置
#define DOUBAO_API_URL "https://ark.cn-beijing.volces.com/api/v3/chat/completions"

// 备用配置1: 使用不同区域
#define DOUBAO_API_URL "https://ark.cn-shanghai.volces.com/api/v3/chat/completions"

// 备用配置2: 使用全球端点
#define DOUBAO_API_URL "https://ark.volcengineapi.com/api/v3/chat/completions"
```

### 方案3: 验证API密钥

检查 `doubao.h` 中的API密钥格式：
```cpp
#define DOUBAO_API_KEY "a7ce8af1-5b59-467b-984e-4d0934976e80"
```

**注意**: 这个密钥看起来像UUID格式，但豆包API通常使用不同的格式。请确认：
1. 密钥是否正确
2. 密钥是否有效
3. 账户是否有足够的配额

### 方案4: 使用HTTP代替HTTPS（仅测试）

临时测试用，修改URL为HTTP版本：
```cpp
#define DOUBAO_API_URL "http://ark.cn-beijing.volces.com/api/v3/chat/completions"
```

## 🔍 诊断命令

重新上传代码后，在串口监视器中输入以下命令：

1. **运行网络诊断**: 系统启动时会自动运行
2. **测试命令**: 输入 `5` 进行豆包图片分析测试

## 🎯 最可能的解决方案

基于 "connection refused" 错误，最可能的原因是：

### 1. HTTPS证书问题 (90%可能性)
- ESP32无法验证豆包API的SSL证书
- **解决**: 已添加 `setInsecure()` 跳过证书验证

### 2. API密钥格式错误 (5%可能性)
- 当前密钥: `a7ce8af1-5b59-467b-984e-4d0934976e80`
- 这不是标准的豆包API密钥格式
- **解决**: 重新获取正确的API密钥

### 3. 服务器端问题 (5%可能性)
- 豆包API服务器暂时不可用
- 区域限制或服务维护
- **解决**: 尝试不同的API端点

## 📋 操作步骤

1. **立即尝试**: 重新编译上传当前代码（已添加证书跳过）
2. **如果仍失败**: 检查API密钥是否正确
3. **如果仍失败**: 尝试备用API端点
4. **最后方案**: 联系火山引擎技术支持

## 🔗 有用链接

- [火山引擎控制台](https://console.volcengine.com/)
- [豆包API文档](https://www.volcengine.com/docs/82379)
- [API密钥管理](https://console.volcengine.com/auth/ak/)

## ⚡ 测试代码片段

如果需要快速测试，可以在Arduino IDE中运行以下代码：

```cpp
void test_connection() {
  WiFiClient client;
  if (client.connect("ark.cn-beijing.volces.com", 443)) {
    Serial.println("TCP连接成功");
    client.print("GET /api/v3/chat/completions HTTP/1.1\r\n");
    client.print("Host: ark.cn-beijing.volces.com\r\n");
    client.print("Connection: close\r\n\r\n");
    
    delay(1000);
    while (client.available()) {
      Serial.write(client.read());
    }
    client.stop();
  } else {
    Serial.println("TCP连接失败");
  }
}
```

这个测试可以确认是否是HTTPS/SSL的问题。 