#!/usr/bin/env python3
"""
测试ESP32生成的新音频文件，使用百度WebSocket API验证
"""

import asyncio
import websockets
import json
import wave
import numpy as np
import os

BAIDU_WS_URL = "ws://vop.baidu.com/realtime_asr"
BAIDU_APP_ID = "120089733"
BAIDU_API_KEY = "k1qQDHVr9374NCzRxxYQMSWj"

def load_wav_file(filename):
    """加载WAV文件并返回音频数据"""
    if not os.path.exists(filename):
        print(f"❌ 文件不存在: {filename}")
        return None, None
    
    try:
        with wave.open(filename, 'rb') as wav_file:
            frames = wav_file.getnframes()
            sample_rate = wav_file.getframerate()
            channels = wav_file.getnchannels()
            sample_width = wav_file.getsampwidth()
            
            print(f"📁 文件信息: {filename}")
            print(f"   采样率: {sample_rate} Hz")
            print(f"   声道数: {channels}")
            print(f"   位深度: {sample_width * 8} bit")
            print(f"   时长: {frames / sample_rate:.2f} 秒")
            
            # 读取音频数据
            raw_audio = wav_file.readframes(frames)
            
            # 转换为numpy数组
            if sample_width == 2:  # 16-bit
                audio_data = np.frombuffer(raw_audio, dtype=np.int16)
                print(f"   数值范围: {np.min(audio_data)} ~ {np.max(audio_data)}")
                print(f"   RMS电平: {np.sqrt(np.mean(audio_data**2)):.1f}")
                print(f"   样本预览: {audio_data[:10]}")
                return audio_data, sample_rate
            else:
                print(f"❌ 不支持的位深度: {sample_width}")
                return None, None
                
    except Exception as e:
        print(f"❌ 读取文件失败: {e}")
        return None, None

async def test_baidu_websocket(audio_data, sample_rate):
    """测试百度WebSocket识别"""
    print(f"\n🌐 连接百度WebSocket服务器...")
    
    try:
        async with websockets.connect(BAIDU_WS_URL) as websocket:
            print(f"✅ WebSocket连接成功")
            
            # 发送START帧
            start_frame = {
                "type": "START",
                "data": {
                    "appid": int(BAIDU_APP_ID),
                    "appkey": BAIDU_API_KEY,
                    "dev_pid": 15372,  # 中文普通话
                    "cuid": "Python-Test-Client",
                    "format": "pcm",
                    "sample": sample_rate
                }
            }
            
            print(f"📤 发送START帧...")
            await websocket.send(json.dumps(start_frame))
            
            # 等待START响应
            try:
                start_response = await asyncio.wait_for(websocket.recv(), timeout=5.0)
                print(f"📥 START响应: {start_response}")
            except asyncio.TimeoutError:
                print("⚠️ START响应超时")
            
            # 分块发送音频数据
            chunk_size = 8000  # 0.5秒的数据 (16000 * 0.5)
            total_chunks = (len(audio_data) + chunk_size - 1) // chunk_size
            
            print(f"🎵 开始发送音频数据 ({total_chunks}个块)...")
            
            for i in range(0, len(audio_data), chunk_size):
                chunk = audio_data[i:i+chunk_size]
                chunk_bytes = chunk.astype(np.int16).tobytes()
                
                await websocket.send(chunk_bytes)
                chunk_num = i // chunk_size + 1
                print(f"📤 发送块 {chunk_num}/{total_chunks} ({len(chunk_bytes)} bytes)")
                
                # 检查是否有实时结果
                try:
                    while True:
                        message = await asyncio.wait_for(websocket.recv(), timeout=0.1)
                        print(f"🔄 实时结果: {message}")
                except asyncio.TimeoutError:
                    pass  # 没有新消息，继续
                
                await asyncio.sleep(0.1)  # 模拟实时流
            
            # 发送FINISH帧
            finish_frame = {"type": "FINISH"}
            print(f"📤 发送FINISH帧...")
            await websocket.send(json.dumps(finish_frame))
            
            # 等待最终结果
            print(f"⏳ 等待最终识别结果...")
            try:
                final_result = await asyncio.wait_for(websocket.recv(), timeout=10.0)
                print(f"✅ 最终结果: {final_result}")
                
                # 解析结果
                try:
                    result_json = json.loads(final_result)
                    if result_json.get("type") == "RESULT":
                        text = result_json.get("result", {}).get("voice_text_str", "")
                        if text:
                            print(f"🗣️ 识别文本: {text}")
                            return text
                        else:
                            print("❌ 无识别文本")
                    else:
                        print(f"⚠️ 非RESULT类型响应: {result_json.get('type')}")
                except json.JSONDecodeError:
                    print(f"⚠️ 响应格式非JSON: {final_result}")
                
            except asyncio.TimeoutError:
                print("❌ 等待最终结果超时")
            
    except Exception as e:
        print(f"❌ WebSocket测试失败: {e}")
    
    return None

async def main():
    print("🧪 ESP32音频文件WebSocket测试")
    print("=" * 50)
    
    # 测试新生成的音频文件
    audio_file = "realtime_debug_70201.wav"
    audio_data, sample_rate = load_wav_file(audio_file)
    
    if audio_data is not None:
        result = await test_baidu_websocket(audio_data, sample_rate)
        
        if result:
            print(f"\n✅ 测试成功！识别结果: {result}")
            print("💡 说明ESP32音频格式修复成功")
        else:
            print(f"\n❌ 测试失败！音频仍无法识别")
            print("💡 需要进一步调试音频格式问题")
    else:
        print("❌ 无法加载音频文件")

if __name__ == "__main__":
    asyncio.run(main())
