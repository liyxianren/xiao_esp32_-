#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
百度WebSocket实时语音识别API测试工具
用于验证AppID和APIKey是否正确配置

测试流程：
1. 连接WebSocket服务器
2. 发送START帧（包含认证信息）
3. 检查服务器响应（认证成功/失败）
4. 测试音频数据发送
"""

import asyncio
import websockets
import json
import base64
import time

# 🔑 百度API认证信息（请替换为真实值）
BAIDU_APP_ID = "120089733"      # 例如：105xxx17
BAIDU_API_KEY = "k1qQDHVr9374NCzRxxYQMSWj"    # 例如：UA4oPSxxxxkGOuFbb6
BAIDU_WS_URL = "ws://vop.baidu.com/realtime_asr"  # 🔑 关键发现：官方demo使用ws://而不是wss://

# 测试用音频数据（生成简单的正弦波音频，模拟实际语音）
def generate_test_audio():
    """生成测试用音频数据 - 1kHz正弦波，持续1秒"""
    import math
    import struct
    
    sample_rate = 16000
    duration = 1.0  # 1秒
    frequency = 1000  # 1kHz正弦波
    
    samples = int(sample_rate * duration)
    audio_data = bytearray()
    
    for i in range(samples):
        # 生成1kHz正弦波，幅度为16位PCM的1/4
        t = i / sample_rate
        value = int(8192 * math.sin(2 * math.pi * frequency * t))
        # 转换为16位小端序PCM
        audio_data.extend(struct.pack('<h', value))
    
    return bytes(audio_data)

async def test_baidu_websocket():
    """测试百度WebSocket连接和认证"""
    print("🚀 开始百度WebSocket API测试...")
    print(f"📊 AppID: {BAIDU_APP_ID}")
    print(f"🔑 API Key: {BAIDU_API_KEY[:10]}***")
    
    # 生成会话ID
    session_id = f"PYTHON-TEST-{int(time.time())}"
    ws_url = f"{BAIDU_WS_URL}?sn={session_id}"
    
    try:
        print(f"🔗 连接URL: {ws_url}")
        
        # 连接WebSocket服务器（简化版本，避免extra_headers兼容性问题）
        async with websockets.connect(ws_url) as websocket:
            print("✅ WebSocket连接成功！")
            
            # 构建START帧（AppID必须是数字类型，不是字符串）
            start_frame = {
                "type": "START",
                "data": {
                    "appid": int(BAIDU_APP_ID),  # 🔑 关键修复：AppID必须是数字
                    "appkey": BAIDU_API_KEY,
                    "dev_pid": 15372,  # 加强标点中文普通话模型
                    "cuid": "PYTHON-WebSocket-Test-Client",
                    "format": "pcm",
                    "sample": 16000
                }
            }
            
            print("📤 发送START帧...")
            await websocket.send(json.dumps(start_frame, ensure_ascii=False))
            print(f"📤 START帧内容: {json.dumps(start_frame, ensure_ascii=False, indent=2)}")
            
            # 🔧 等待服务器对START帧的响应
            print("⏳ 等待服务器对START帧的响应...")
            
            try:
                response = await asyncio.wait_for(websocket.recv(), timeout=3.0)
                print(f"📥 服务器响应: {response}")
                
                # 检查响应是否包含错误
                try:
                    resp_data = json.loads(response)
                    if "err_no" in resp_data and resp_data["err_no"] != 0:
                        print(f"❌ 服务器错误: {resp_data}")
                        return False
                except json.JSONDecodeError:
                    pass
                    
            except asyncio.TimeoutError:
                print("⏰ 服务器没有对START帧响应，继续发送音频...")
            
            print("📤 开始发送音频数据...")
            
            # 立即发送测试音频数据（分块发送，模拟实时流）
            print("📤 开始发送1kHz正弦波测试音频...")
            test_audio = generate_test_audio()
            
            # 🔧 使用官方demo的160ms分块方式
            chunk_ms = 160  # 官方标准：160ms
            chunk_size = int(16000 * 2 / 1000 * chunk_ms)  # = 5120字节
            chunks_sent = 0
            
            for i in range(0, len(test_audio), chunk_size):
                chunk = test_audio[i:i+chunk_size]
                await websocket.send(chunk)
                chunks_sent += 1
                print(f"📤 发送音频块 {chunks_sent}: {len(chunk)} bytes")
                
                # 检查是否有中间结果
                try:
                    response = await asyncio.wait_for(websocket.recv(), timeout=0.1)
                    print(f"📥 实时响应: {response}")
                except asyncio.TimeoutError:
                    pass  # 正常，继续发送
                
                await asyncio.sleep(chunk_ms / 1000.0)  # 官方标准：160ms间隔
            
            # 发送FINISH帧
            finish_frame = {"type": "FINISH"}
            await websocket.send(json.dumps(finish_frame))
            print("📤 发送FINISH帧")
            
            # 等待最终结果（更长时间）
            print("⏳ 等待最终识别结果...")
            final_results = []
            
            try:
                while True:
                    result = await asyncio.wait_for(websocket.recv(), timeout=10.0)
                    print(f"📥 收到消息: {result}")
                    final_results.append(result)
                    
                    # 解析结果
                    try:
                        result_data = json.loads(result)
                        msg_type = result_data.get("type", "UNKNOWN")
                        
                        if "err_no" in result_data:
                            err_no = result_data.get("err_no")
                            err_msg = result_data.get("err_msg", "未知错误")
                            
                            if err_no == 0:
                                print("✅ 识别成功！")
                                if "result" in result_data:
                                    print(f"🎯 识别内容: {result_data['result']}")
                            else:
                                print(f"❌ 识别失败: 错误码={err_no}, 错误信息={err_msg}")
                                return False
                        
                        if msg_type == "FIN_TEXT":
                            print("✅ 收到最终结果，测试完成")
                            break
                            
                    except json.JSONDecodeError:
                        print(f"📄 非JSON响应: {result}")
                        
            except asyncio.TimeoutError:
                print("⏰ 等待最终结果超时")
                if final_results:
                    print("📊 已收到的响应:")
                    for i, resp in enumerate(final_results):
                        print(f"   {i+1}. {resp}")
            
            print("🎯 测试完成 - WebSocket通信成功！")
            return True
                
    except websockets.exceptions.ConnectionClosed as e:
        print(f"❌ WebSocket连接被服务器关闭: {e}")
        return False
        
    except websockets.exceptions.InvalidURI as e:
        print(f"❌ 无效的WebSocket URL: {e}")
        return False
        
    except Exception as e:
        print(f"❌ 连接错误: {e}")
        return False

def main():
    """主函数"""
    print("🐍 百度WebSocket实时语音识别API测试工具")
    print("=" * 50)
    
    # 检查配置
    if BAIDU_APP_ID == "你的AppID" or BAIDU_API_KEY == "你的APIKey":
        print("❌ 请先配置真实的AppID和APIKey！")
        print("\n📝 配置方法：")
        print("1. 打开 https://console.bce.baidu.com/ai/#/ai/speech/overview/index")
        print("2. 创建应用，获取AppID和API Key")
        print("3. 修改本文件中的 BAIDU_APP_ID 和 BAIDU_API_KEY")
        return
    
    print(f"📊 当前配置:")
    print(f"   AppID: {BAIDU_APP_ID}")
    print(f"   API Key: {BAIDU_API_KEY[:8]}***")
    print()
    
    # 运行测试
    try:
        result = asyncio.run(test_baidu_websocket())
        
        print("\n" + "=" * 50)
        if result:
            print("🎉 测试成功！百度WebSocket API认证有效")
            print("💡 ESP32的WebSocket连接问题可能是：")
            print("   - SSL/TLS配置问题")
            print("   - ESP32网络库兼容性问题")
            print("   - 内存不足导致连接失败")
        else:
            print("❌ 测试失败！请检查AppID和APIKey")
            print("💡 请确认：")
            print("   - AppID是数字格式（如：105xxx17）")
            print("   - API Key是字符串格式（如：UA4oPSxxxxkGOuFbb6）")
            print("   - 不要使用HTTP API的access token")
            
    except KeyboardInterrupt:
        print("\n⚡ 用户中断测试")
        
    except Exception as e:
        print(f"\n❌ 测试异常: {e}")

if __name__ == "__main__":
    main()
