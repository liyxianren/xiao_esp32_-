# MCP Serial Tool

一个基于Model Context Protocol (MCP)的串口通信工具，提供串口列表、连接和数据读取功能。

## 功能特性

- **串口列表**: 列出系统中所有可用的串口设备
- **串口连接**: 连接到指定的串口，支持自定义波特率和超时设置
- **数据读取**: 持续读取串口数据并缓存，支持按行数获取最新数据
- **连接管理**: 支持断开连接和重新连接

## 安装依赖

```bash
pip install -r requirements.txt
```

## 配置MCP客户端

### Claude Desktop配置

1. 找到Claude Desktop的配置文件：
   - Windows: `%APPDATA%\Claude\claude_desktop_config.json`
   - macOS: `~/Library/Application Support/Claude/claude_desktop_config.json`
   - Linux: `~/.config/Claude/claude_desktop_config.json`

2. 添加以下配置到配置文件中：

```json
{
  "mcpServers": {
    "serial-tool": {
      "command": "python",
      "args": ["c:\\Users\\lenovo\\Desktop\\take_photos\\mcp_serial_server.py"],
      "env": {
        "PYTHONPATH": "c:\\Users\\lenovo\\Desktop\\take_photos"
      }
    }
  }
}
```

**注意**: 请将路径替换为实际的文件路径。

3. 重启Claude Desktop

## 使用方法

配置完成后，在Claude Desktop中可以使用以下工具：

### 1. 列出串口设备

```
请列出所有可用的串口设备
```

### 2. 连接串口

```
请连接到COM3串口，波特率115200
```

### 3. 读取数据

```
请读取串口的最新10行数据
```

### 4. 断开连接

```
请断开当前的串口连接
```

## 工具详细说明

### list_serial_ports
- **功能**: 列出系统中所有可用的串口
- **参数**: 无
- **返回**: 串口列表，包含设备名、描述、硬件ID等信息

### connect_serial_port
- **功能**: 连接到指定串口
- **参数**:
  - `port` (必需): 串口名称 (如 "COM3", "/dev/ttyUSB0")
  - `baudrate` (可选): 波特率，默认115200
  - `timeout` (可选): 读取超时时间(秒)，默认1.0
- **返回**: 连接状态信息

### read_serial_data
- **功能**: 从当前连接的串口读取数据
- **参数**:
  - `lines` (可选): 要读取的行数，默认10
- **返回**: 最新的串口数据

### disconnect_serial_port
- **功能**: 断开当前串口连接
- **参数**: 无
- **返回**: 断开状态信息

## 技术实现

- **MCP协议**: 使用标准的Model Context Protocol进行通信
- **串口通信**: 基于pySerial库实现跨平台串口通信
- **异步处理**: 使用asyncio实现非阻塞的数据读取
- **数据缓存**: 维护最近1000行数据的环形缓冲区

## 注意事项

1. 确保Python环境已安装所需依赖
2. 在Windows上，串口名称通常为COM1, COM2等
3. 在Linux/macOS上，串口名称通常为/dev/ttyUSB0, /dev/ttyACM0等
4. 某些串口可能需要管理员权限才能访问
5. 同一时间只能连接一个串口

## 故障排除

### 常见问题

1. **找不到串口**: 检查设备是否正确连接，驱动是否安装
2. **连接失败**: 检查串口是否被其他程序占用
3. **权限错误**: 在Linux/macOS上可能需要将用户添加到dialout组
4. **数据乱码**: 检查波特率设置是否正确

### 调试方法

可以直接运行MCP服务器进行测试：

```bash
python mcp_serial_server.py
```

然后通过标准输入发送MCP协议消息进行调试。

## 许可证

本项目采用MIT许可证。