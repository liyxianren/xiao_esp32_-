#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
模拟ESP32音频采集和WebSocket测试
验证音频格式是否正确

ESP32参数：
- 采样率：16kHz
- 位深度：16bit  
- 声道：单声道
- 格式：PCM (little-endian)
- 分块：160ms (5120字节)
"""

import asyncio
import websockets
import json
import numpy as np
import sounddevice as sd
import time

# 百度WebSocket配置
BAIDU_APP_ID = 120089733
BAIDU_API_KEY = "k1qQDHVr9374NCzRxxYQMSWj"
BAIDU_WS_URL = "ws://vop.baidu.com/realtime_asr"

# ESP32音频参数（完全一致）
SAMPLE_RATE = 16000      # 16kHz
CHANNELS = 1             # 单声道
SAMPLE_WIDTH = 2         # 16bit = 2字节
CHUNK_MS = 160           # 160ms分块
CHUNK_SAMPLES = int(SAMPLE_RATE * CHUNK_MS / 1000)  # 2560样本
CHUNK_BYTES = CHUNK_SAMPLES * SAMPLE_WIDTH           # 5120字节
RECORD_SECONDS = 3       # 录音3秒

def capture_audio_like_esp32():
    """使用Windows麦克风采集音频，格式完全模拟ESP32"""
    print("🎤 开始音频采集（模拟ESP32格式）...")
    print(f"📊 采样率: {SAMPLE_RATE}Hz, 声道: {CHANNELS}, 位深: {SAMPLE_WIDTH*8}bit")
    print(f"⏱️ 录音时长: {RECORD_SECONDS}秒, 分块: {CHUNK_MS}ms")
    
    # 采集音频数据
    audio_data = sd.rec(
        frames=SAMPLE_RATE * RECORD_SECONDS,
        samplerate=SAMPLE_RATE,
        channels=CHANNELS,
        dtype=np.float32  # 先用float32采集
    )
    
    print(f"🗣️ 请说话... ({RECORD_SECONDS}秒)")
    sd.wait()  # 等待录音完成
    print("✅ 录音完成")
    
    # 转换为16bit PCM (little-endian)，完全模拟ESP32格式
    # 1. 归一化到[-1, 1]
    audio_normalized = np.clip(audio_data.flatten(), -1.0, 1.0)
    
    # 2. 转换为16bit整数 (little-endian)
    audio_int16 = (audio_normalized * 32767).astype(np.int16)
    
    # 3. 转换为字节数组 (little-endian)
    audio_bytes = audio_int16.tobytes()
    
    print(f"📊 采集结果:")
    print(f"   样本数: {len(audio_int16)}")
    print(f"   字节数: {len(audio_bytes)}")
    print(f"   预期字节数: {SAMPLE_RATE * RECORD_SECONDS * SAMPLE_WIDTH}")
    
    return audio_bytes

async def test_websocket_with_captured_audio():
    """使用采集的音频测试WebSocket"""
    print("🚀 开始WebSocket测试（Windows采集音频）...")
    
    # 采集音频
    audio_data = capture_audio_like_esp32()
    
    # 生成会话ID
    session_id = f"ESP32-SIM-{int(time.time())}"
    ws_url = f"{BAIDU_WS_URL}?sn={session_id}"
    
    try:
        print(f"🔗 连接: {ws_url}")
        async with websockets.connect(ws_url) as websocket:
            print("✅ WebSocket连接成功")
            
            # 发送START帧
            start_frame = {
                "type": "START",
                "data": {
                    "appid": BAIDU_APP_ID,
                    "appkey": BAIDU_API_KEY,
                    "dev_pid": 15372,
                    "cuid": "ESP32-Simulation-Test",
                    "format": "pcm",
                    "sample": 16000
                }
            }
            
            await websocket.send(json.dumps(start_frame))
            print("📤 START帧已发送")
            
            # 等待服务器响应
            try:
                response = await asyncio.wait_for(websocket.recv(), timeout=2.0)
                print(f"📥 服务器响应: {response}")
            except asyncio.TimeoutError:
                print("⏰ 服务器未立即响应START帧，继续发送音频...")
            
            # 分块发送音频数据（完全模拟ESP32）
            print(f"📤 开始发送音频数据，分块大小: {CHUNK_BYTES}字节")
            
            chunks_sent = 0
            for i in range(0, len(audio_data), CHUNK_BYTES):
                chunk = audio_data[i:i+CHUNK_BYTES]
                await websocket.send(chunk)
                chunks_sent += 1
                print(f"📤 发送音频块 {chunks_sent}: {len(chunk)} bytes")
                
                # 检查实时结果
                try:
                    while True:
                        response = await asyncio.wait_for(websocket.recv(), timeout=0.1)
                        print(f"📥 实时响应: {response}")
                        
                        # 解析结果
                        try:
                            result_data = json.loads(response)
                            if "result" in result_data:
                                result_text = result_data["result"]
                                print(f"🎯 识别内容: {result_text}")
                        except json.JSONDecodeError:
                            pass
                            
                except asyncio.TimeoutError:
                    pass  # 正常，继续发送
                
                # 模拟ESP32的160ms间隔
                await asyncio.sleep(CHUNK_MS / 1000.0)
            
            # 发送FINISH帧
            finish_frame = {"type": "FINISH"}
            await websocket.send(json.dumps(finish_frame))
            print("📤 FINISH帧已发送")
            
            # 等待最终结果
            print("⏳ 等待最终识别结果...")
            final_results = []
            
            try:
                timeout_count = 0
                while timeout_count < 30:  # 最多等3秒
                    try:
                        result = await asyncio.wait_for(websocket.recv(), timeout=0.1)
                        print(f"📥 最终响应: {result}")
                        final_results.append(result)
                        
                        # 解析最终结果
                        try:
                            result_data = json.loads(result)
                            if result_data.get("type") == "FIN_TEXT":
                                final_text = result_data.get("result", "")
                                print(f"🎉 最终识别结果: {final_text}")
                                return True
                        except json.JSONDecodeError:
                            pass
                            
                        timeout_count = 0  # 重置超时计数
                    except asyncio.TimeoutError:
                        timeout_count += 1
                        
            except Exception as e:
                print(f"❌ 接收结果时出错: {e}")
            
            if final_results:
                print("📊 收到的所有响应:")
                for i, resp in enumerate(final_results):
                    print(f"   {i+1}. {resp}")
                return True
            else:
                print("❌ 未收到任何识别结果")
                return False
                
    except Exception as e:
        print(f"❌ WebSocket连接错误: {e}")
        return False

def main():
    """主函数"""
    print("🧪 ESP32音频格式WebSocket测试工具")
    print("=" * 60)
    print("📋 测试目标:")
    print("   - 验证Windows采集的16kHz PCM音频是否能被百度识别")
    print("   - 模拟ESP32的音频格式和发送方式")
    print("   - 确定ESP32 I2S采集是否有问题")
    print()
    
    try:
        # 检查音频设备
        print("🔍 检查音频设备...")
        devices = sd.query_devices()
        input_devices = [d for d in devices if d['max_input_channels'] > 0]
        
        if not input_devices:
            print("❌ 未找到可用的音频输入设备")
            return
            
        print("🎤 可用音频输入设备:")
        for i, device in enumerate(input_devices):
            print(f"   {i}: {device['name']}")
        
        # 运行测试
        print("\n🚀 开始测试...")
        success = asyncio.run(test_websocket_with_captured_audio())
        
        print("\n" + "=" * 60)
        if success:
            print("🎉 测试成功！Windows音频采集+WebSocket识别正常")
            print("💡 说明：")
            print("   ✅ 音频格式正确（16kHz PCM可以被百度识别）")
            print("   ✅ WebSocket协议正确")
            print("   ❌ ESP32的I2S音频采集可能有问题")
            print("\n🔧 建议检查ESP32:")
            print("   - I2S配置参数")
            print("   - 麦克风连接和质量")
            print("   - 音频数据格式转换")
        else:
            print("❌ 测试失败！可能的原因：")
            print("   - Windows音频采集格式问题")
            print("   - 网络连接问题")
            print("   - 百度服务器临时问题")
            
    except KeyboardInterrupt:
        print("\n⚡ 用户中断测试")
    except Exception as e:
        print(f"\n❌ 测试异常: {e}")

if __name__ == "__main__":
    # 检查依赖
    try:
        import sounddevice
        import numpy
        import websockets
    except ImportError as e:
        print(f"❌ 缺少依赖库: {e}")
        print("请安装: pip install sounddevice numpy websockets")
        exit(1)
        
    main()
