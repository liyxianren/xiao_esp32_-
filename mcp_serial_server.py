#!/usr/bin/env python3
"""
简化的MCP串口工具服务器
提供两个核心功能：连接串口和读取串口数据
"""

import asyncio
import sys
from typing import List, Optional, Any

import serial
from mcp.server.models import InitializationOptions
from mcp.server.stdio import stdio_server
from mcp.server.lowlevel import NotificationOptions, Server
from mcp.types import (
    CallToolRequest,
    CallToolResult,
    ListToolsRequest,
    TextContent,
    Tool,
)

# 全局变量管理串口连接
current_serial_connection: Optional[serial.Serial] = None
reading_task: Optional[asyncio.Task] = None
read_buffer: List[str] = []
MAX_BUFFER_SIZE = 1000

# 创建MCP服务器实例
server = Server("serial-tool")


@server.list_tools()
async def handle_list_tools(request: ListToolsRequest) -> List[Tool]:
    """
    列出可用的串口通信工具
    """
    return [
        Tool(
            name="connect_serial_port",
            description="连接到指定串口和波特率",
            inputSchema={
                "type": "object",
                "properties": {
                    "port": {
                        "type": "string",
                        "description": "串口名称 (例如: COM3, COM7)"
                    },
                    "baudrate": {
                        "type": "integer",
                        "description": "波特率",
                        "default": 115200
                    }
                },
                "required": ["port", "baudrate"]
            }
        ),
        Tool(
            name="read_serial_data",
            description="获取串口打印的数据",
            inputSchema={
                "type": "object",
                "properties": {
                    "lines": {
                        "type": "integer",
                        "description": "要读取的行数",
                        "default": 10
                    }
                },
                "required": []
            }
        )
    ]


# 不使用装饰器，直接定义处理函数
async def handle_connect_serial_port(port: str, baudrate: int) -> CallToolResult:
    """连接串口处理函数"""
    global current_serial_connection, reading_task, read_buffer
    
    try:
        if not port or not baudrate:
            return CallToolResult(
                content=[
                    TextContent(
                        type="text",
                        text="错误: 必须指定串口号和波特率"
                    )
                ]
            )
        
        # 断开现有连接
        if current_serial_connection and current_serial_connection.is_open:
            current_serial_connection.close()
        
        if reading_task and not reading_task.done():
            reading_task.cancel()
        
        # 创建新的串口连接
        current_serial_connection = serial.Serial(
            port=port,
            baudrate=int(baudrate),
            timeout=1.0
        )
        
        # 清空缓冲区并开始读取任务
        read_buffer.clear()
        reading_task = asyncio.create_task(continuous_read())
        
        return CallToolResult(
            content=[
                TextContent(
                    type="text",
                    text=f"成功连接到 {port}，波特率: {baudrate}"
                )
            ]
        )
    
    except serial.SerialException as e:
        return CallToolResult(
            content=[
                TextContent(
                    type="text",
                    text=f"连接失败 {port}: {str(e)}"
                )
            ]
        )
    except Exception as e:
        return CallToolResult(
            content=[
                TextContent(
                    type="text",
                    text=f"连接错误: {str(e)}"
                )
            ]
        )


async def handle_read_serial_data(lines: int = 10) -> CallToolResult:
    """读取串口数据处理函数"""
    global current_serial_connection, read_buffer
    
    try:
        if not current_serial_connection or not current_serial_connection.is_open:
            return CallToolResult(
                content=[
                    TextContent(
                        type="text",
                        text="错误: 没有活动的串口连接。请先连接串口。"
                    )
                ]
            )
        
        # 获取缓冲区中最近的数据
        recent_data = read_buffer[-lines:] if len(read_buffer) >= lines else read_buffer
        
        if not recent_data:
            return CallToolResult(
                content=[
                    TextContent(
                        type="text",
                        text="缓冲区中没有数据"
                    )
                ]
            )
        
        return CallToolResult(
            content=[
                TextContent(
                    type="text",
                    text=f"串口数据 (最近 {len(recent_data)} 行):\n" + 
                         "\n".join(recent_data)
                )
            ]
        )
    
    except Exception as e:
        return CallToolResult(
            content=[
                TextContent(
                    type="text",
                    text=f"读取数据错误: {str(e)}"
                )
            ]
        )


@server.call_tool()
async def handle_call_tool(request: CallToolRequest) -> CallToolResult:
    """
    处理工具调用请求
    """
    try:
        if request.name == "connect_serial_port":
            port = request.arguments.get("port", "")
            baudrate = request.arguments.get("baudrate", 115200)
            return await handle_connect_serial_port(port, baudrate)
        
        elif request.name == "read_serial_data":
            lines = request.arguments.get("lines", 10)
            return await handle_read_serial_data(lines)
        
        else:
            return CallToolResult(
                content=[
                    TextContent(
                        type="text",
                        text=f"未知工具: {request.name}"
                    )
                ]
            )
    
    except Exception as e:
        return CallToolResult(
            content=[
                TextContent(
                    type="text",
                    text=f"执行工具 {request.name} 时出错: {str(e)}"
                )
            ]
        )


async def continuous_read():
    """
    持续从串口读取数据并存储到缓冲区
    """
    global current_serial_connection, read_buffer
    
    try:
        while current_serial_connection and current_serial_connection.is_open:
            try:
                # 从串口读取一行数据
                line = current_serial_connection.readline()
                if line:
                    decoded_line = line.decode('utf-8', errors='ignore').strip()
                    if decoded_line:  # 只添加非空行
                        read_buffer.append(decoded_line)
                        
                        # 维护缓冲区大小限制
                        if len(read_buffer) > MAX_BUFFER_SIZE:
                            read_buffer = read_buffer[-MAX_BUFFER_SIZE:]
                
                # 小延迟防止过度占用CPU
                await asyncio.sleep(0.01)
                
            except serial.SerialException:
                # 串口连接丢失
                break
            except Exception as e:
                # 记录错误但继续读取
                print(f"读取错误: {e}", file=sys.stderr)
                await asyncio.sleep(0.1)
    
    except asyncio.CancelledError:
        # 任务被取消，正常退出
        pass


async def main():
    """
    运行MCP服务器的主函数
    """
    async with stdio_server() as (read_stream, write_stream):
        await server.run(
            read_stream,
            write_stream,
            InitializationOptions(
                server_name="serial-tool",
                server_version="1.0.0",
                capabilities=server.get_capabilities(
                    notification_options=NotificationOptions(),
                    experimental_capabilities={}
                )
            )
        )


if __name__ == "__main__":
    asyncio.run(main())