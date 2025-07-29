#!/usr/bin/env python3
"""
Arduino MCP Server - 为VS Code中的AI提供Arduino IDE的编译错误和串口输出
"""

import os
import json
import asyncio
import tempfile
import logging
from pathlib import Path
from typing import Optional, Dict, Any, List
import serial
import serial.tools.list_ports
from watchdog.observers import Observer
from watchdog.events import FileSystemEventHandler
import subprocess
import re

# MCP相关导入
from mcp.server.models import InitializationOptions
from mcp.server import NotificationOptions, Server
from mcp.server.stdio import stdio_server
from mcp.types import (
    Resource,
    Tool,
    TextContent,
    ImageContent,
    EmbeddedResource,
    LoggingLevel,
)

# 配置日志
logging.basicConfig(level=logging.INFO)
logger = logging.getLogger("arduino-mcp")

class ArduinoMonitor:
    """Arduino IDE监控类"""
    
    def __init__(self):
        self.serial_connection = None
        self.compile_log = ""
        self.serial_output = ""
        self.observer = None
        self.arduino_temp_dir = None
        self.preferences_path = None
        self._find_arduino_paths()
    
    def _find_arduino_paths(self):
        """查找Arduino IDE相关路径"""
        # Windows路径
        if os.name == 'nt':
            # Arduino配置路径
            appdata = os.environ.get('LOCALAPPDATA', '')
            self.preferences_path = os.path.join(appdata, 'Arduino15', 'preferences.txt')
            
            # 临时文件路径 - 尝试多个可能的位置
            temp_dir = tempfile.gettempdir()
            self.arduino_temp_dir = temp_dir
            
            # 检查Arduino IDE安装路径
            arduino_ide_path = r"C:\Users\liyu\AppData\Local\Programs\Arduino IDE\Arduino IDE.exe"
            if os.path.exists(arduino_ide_path):
                logger.info(f"找到Arduino IDE: {arduino_ide_path}")
                
                # 检查Arduino15目录下的tmp文件夹
                arduino15_tmp = os.path.join(appdata, 'Arduino15', 'tmp')
                if os.path.exists(arduino15_tmp):
                    self.arduino_temp_dir = arduino15_tmp
                    logger.info(f"使用Arduino15临时目录: {arduino15_tmp}")
        else:
            # Linux/Mac路径
            home = os.path.expanduser('~')
            self.preferences_path = os.path.join(home, '.arduino15', 'preferences.txt')
            self.arduino_temp_dir = '/tmp'
    
    def get_available_ports(self) -> List[str]:
        """获取可用串口列表"""
        ports = serial.tools.list_ports.comports()
        return [port.device for port in ports]
    
    def connect_serial(self, port: str, baudrate: int = 9600) -> bool:
        """连接串口"""
        try:
            if self.serial_connection and self.serial_connection.is_open:
                self.serial_connection.close()
            
            self.serial_connection = serial.Serial(port, baudrate, timeout=1)
            logger.info(f"已连接到串口 {port}，波特率 {baudrate}")
            return True
        except Exception as e:
            logger.error(f"连接串口失败: {e}")
            return False
    
    def read_serial_output(self) -> str:
        """读取串口输出"""
        if not self.serial_connection or not self.serial_connection.is_open:
            return ""
        
        try:
            if self.serial_connection.in_waiting > 0:
                data = self.serial_connection.read(self.serial_connection.in_waiting)
                text = data.decode('utf-8', errors='ignore')
                self.serial_output += text
                return text
            return ""
        except Exception as e:
            logger.error(f"读取串口数据失败: {e}")
            return ""
    
    def get_compile_errors(self) -> str:
        """获取编译错误信息"""
        # 查找最新的Arduino编译日志
        if not self.arduino_temp_dir:
            return "无法找到Arduino临时目录"
        
        try:
            # 查找arduino_build_*目录
            temp_path = Path(self.arduino_temp_dir)
            build_dirs = list(temp_path.glob('arduino_build_*'))
            
            # 如果Arduino15/tmp中没有找到，尝试系统临时目录
            if not build_dirs:
                system_temp = tempfile.gettempdir()
                system_temp_path = Path(system_temp)
                build_dirs = list(system_temp_path.glob('arduino_build_*'))
                logger.info(f"在系统临时目录中查找: {system_temp}")
            
            # 如果还是没有找到，尝试Arduino IDE 2.x的新格式
            if not build_dirs:
                system_temp = tempfile.gettempdir()
                system_temp_path = Path(system_temp)
                # Arduino IDE 2.x使用不同的目录格式
                build_dirs = list(system_temp_path.glob('arduino-ide2-*'))
                logger.info(f"在Arduino IDE 2.x目录中查找: {system_temp}")
            
            if not build_dirs:
                return f"未找到Arduino编译目录\n已检查路径:\n- {self.arduino_temp_dir}\n- {tempfile.gettempdir()}"
            
            # 获取最新的编译目录
            latest_dir = max(build_dirs, key=lambda x: x.stat().st_mtime)
            logger.info(f"找到编译目录: {latest_dir}")
            
            # 查找编译日志文件
            log_files = list(latest_dir.glob('*.log')) + list(latest_dir.glob('*.txt'))
            
            if log_files:
                latest_log = max(log_files, key=lambda x: x.stat().st_mtime)
                logger.info(f"找到日志文件: {latest_log}")
                with open(latest_log, 'r', encoding='utf-8', errors='ignore') as f:
                    return f.read()
            
            return f"未找到编译日志文件\n编译目录: {latest_dir}"
            
        except Exception as e:
            logger.error(f"读取编译错误失败: {e}")
            return f"读取编译错误失败: {str(e)}"
    
    def get_arduino_ide_output(self) -> str:
        """尝试从Arduino IDE进程获取输出"""
        try:
            # 检查Arduino IDE是否在运行
            result = subprocess.run(['tasklist', '/FI', 'IMAGENAME eq arduino.exe'], 
                                  capture_output=True, text=True, shell=True)
            
            if 'arduino.exe' in result.stdout:
                return "Arduino IDE正在运行"
            else:
                return "Arduino IDE未运行"
                
        except Exception as e:
            return f"检查Arduino IDE状态失败: {str(e)}"

class CompileLogHandler(FileSystemEventHandler):
    """编译日志文件监控处理器"""
    
    def __init__(self, arduino_monitor):
        self.arduino_monitor = arduino_monitor
    
    def on_modified(self, event):
        if not event.is_directory and (event.src_path.endswith('.log') or 
                                     event.src_path.endswith('.txt')):
            logger.info(f"检测到日志文件变化: {event.src_path}")
            # 可以在这里触发日志更新

# 创建服务器实例
server = Server("arduino-mcp-server")
arduino_monitor = ArduinoMonitor()

@server.list_resources()
async def handle_list_resources() -> list[Resource]:
    """列出可用资源"""
    return [
        Resource(
            uri="arduino://compile-errors",
            name="Arduino编译错误",
            description="获取Arduino IDE的编译错误信息",
            mimeType="text/plain",
        ),
        Resource(
            uri="arduino://serial-output",
            name="串口输出",
            description="获取Arduino串口监视器的输出内容",
            mimeType="text/plain",
        ),
        Resource(
            uri="arduino://available-ports",
            name="可用串口",
            description="获取系统中可用的串口列表",
            mimeType="application/json",
        ),
        Resource(
            uri="arduino://ide-status",
            name="Arduino IDE状态",
            description="检查Arduino IDE的运行状态",
            mimeType="text/plain",
        ),
    ]

@server.read_resource()
async def handle_read_resource(uri: str) -> str:
    """读取资源内容"""
    if uri == "arduino://compile-errors":
        errors = arduino_monitor.get_compile_errors()
        return TextContent(type="text", text=errors)
    
    elif uri == "arduino://serial-output":
        output = arduino_monitor.serial_output
        # 同时读取新的输出
        new_output = arduino_monitor.read_serial_output()
        if new_output:
            output += new_output
        return TextContent(type="text", text=output)
    
    elif uri == "arduino://available-ports":
        ports = arduino_monitor.get_available_ports()
        return TextContent(type="text", text=json.dumps(ports, indent=2))
    
    elif uri == "arduino://ide-status":
        status = arduino_monitor.get_arduino_ide_output()
        return TextContent(type="text", text=status)
    
    else:
        raise ValueError(f"未知资源: {uri}")

@server.list_tools()
async def handle_list_tools() -> list[Tool]:
    """列出可用工具"""
    return [
        Tool(
            name="connect_serial",
            description="连接到指定串口",
            inputSchema={
                "type": "object",
                "properties": {
                    "port": {
                        "type": "string",
                        "description": "串口名称，如COM3或/dev/ttyUSB0"
                    },
                    "baudrate": {
                        "type": "integer",
                        "description": "波特率，默认9600",
                        "default": 9600
                    }
                },
                "required": ["port"]
            }
        ),
        Tool(
            name="read_serial",
            description="读取串口输出数据",
            inputSchema={
                "type": "object",
                "properties": {},
            }
        ),
        Tool(
            name="clear_serial_buffer",
            description="清空串口输出缓存",
            inputSchema={
                "type": "object",
                "properties": {},
            }
        ),
        Tool(
            name="get_compile_status",
            description="获取最新的Arduino编译状态和错误信息",
            inputSchema={
                "type": "object",
                "properties": {},
            }
        ),
    ]

@server.call_tool()
async def handle_call_tool(name: str, arguments: dict) -> list[TextContent]:
    """处理工具调用"""
    
    if name == "connect_serial":
        port = arguments.get("port")
        baudrate = arguments.get("baudrate", 9600)
        
        success = arduino_monitor.connect_serial(port, baudrate)
        if success:
            return [TextContent(type="text", text=f"成功连接到串口 {port}，波特率 {baudrate}")]
        else:
            return [TextContent(type="text", text=f"连接串口 {port} 失败")]
    
    elif name == "read_serial":
        output = arduino_monitor.read_serial_output()
        if output:
            return [TextContent(type="text", text=f"串口输出:\n{output}")]
        else:
            return [TextContent(type="text", text="暂无新的串口输出")]
    
    elif name == "clear_serial_buffer":
        arduino_monitor.serial_output = ""
        return [TextContent(type="text", text="串口输出缓存已清空")]
    
    elif name == "get_compile_status":
        errors = arduino_monitor.get_compile_errors()
        return [TextContent(type="text", text=f"编译状态:\n{errors}")]
    
    else:
        raise ValueError(f"未知工具: {name}")

async def main():
    """主函数"""
    # 启动文件监控
    if arduino_monitor.arduino_temp_dir:
        event_handler = CompileLogHandler(arduino_monitor)
        arduino_monitor.observer = Observer()
        arduino_monitor.observer.schedule(event_handler, arduino_monitor.arduino_temp_dir, recursive=True)
        arduino_monitor.observer.start()
        logger.info(f"开始监控Arduino临时目录: {arduino_monitor.arduino_temp_dir}")
    
    # 运行MCP服务器
    async with stdio_server() as (read_stream, write_stream):
        await server.run(
            read_stream,
            write_stream,
            InitializationOptions(
                server_name="arduino-mcp",
                server_version="1.0.0",
                capabilities=server.get_capabilities(
                    notification_options=NotificationOptions(),
                    experimental_capabilities={},
                ),
            ),
        )

if __name__ == "__main__":
    asyncio.run(main())