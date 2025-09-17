#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
测试ESP32采集的音频文件（backup_audio_11657.wav）
通过WebSocket发送到百度，验证音频质量和格式
"""

import asyncio
import websockets
import json
import numpy as np
import wave
import time

# 百度WebSocket配置
BAIDU_APP_ID = 120089733
BAIDU_API_KEY = "k1qQDHVr9374NCzRxxYQMSWj"
BAIDU_WS_URL = "ws://vop.baidu.com/realtime_asr"

# ESP32音频参数
CHUNK_MS = 160
CHUNK_SAMPLES = int(16000 * CHUNK_MS / 1000)  # 2560样本
CHUNK_BYTES = CHUNK_SAMPLES * 2               # 5120字节

def load_esp32_audio(filename):
    """加载ESP32采集的WAV音频文件"""
    print(f"📁 加载ESP32音频文件: {filename}")
    
    try:
        with wave.open(filename, 'rb') as wf:
            # 获取音频参数
            channels = wf.getnchannels()
            sample_width = wf.getsampwidth()
            sample_rate = wf.getframerate()
            frames = wf.getnframes()
            
            print(f"📊 音频文件信息:")
            print(f"   采样率: {sample_rate} Hz")
            print(f"   声道数: {channels}")
            print(f"   位深度: {sample_width * 8} bit")
            print(f"   总帧数: {frames}")
            print(f"   时长: {frames / sample_rate:.2f} 秒")
            
            # 读取所有音频数据
            audio_data = wf.readframes(frames)
            print(f"   数据大小: {len(audio_data)} 字节")
            
            return audio_data, sample_rate, channels, sample_width
            
    except Exception as e:
        print(f"❌ 加载音频文件失败: {e}")
        return None, 0, 0, 0

async def test_esp32_audio_websocket(audio_data):
    """使用ESP32音频数据测试WebSocket"""
    print("🚀 开始ESP32音频WebSocket测试...")
    
    # 生成会话ID
    session_id = f"ESP32-REAL-{int(time.time())}"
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
                    "cuid": "ESP32-Real-Audio-Test",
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
            print(f"📤 开始发送ESP32音频数据，分块大小: {CHUNK_BYTES}字节")
            
            chunks_sent = 0
            recognition_results = []
            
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
                            if "result" in result_data and result_data["result"]:
                                result_text = result_data["result"]
                                result_type = result_data.get("type", "")
                                print(f"🎯 识别内容 ({result_type}): {result_text}")
                                recognition_results.append(result_text)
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
            final_result = ""
            
            try:
                timeout_count = 0
                while timeout_count < 50:  # 最多等5秒
                    try:
                        result = await asyncio.wait_for(websocket.recv(), timeout=0.1)
                        print(f"📥 最终响应: {result}")
                        
                        # 解析最终结果
                        try:
                            result_data = json.loads(result)
                            if result_data.get("type") == "FIN_TEXT":
                                final_text = result_data.get("result", "")
                                if final_text:
                                    final_result = final_text
                                    print(f"🎉 最终识别结果: {final_result}")
                                    return True, final_result
                        except json.JSONDecodeError:
                            pass
                            
                        timeout_count = 0  # 重置超时计数
                    except asyncio.TimeoutError:
                        timeout_count += 1
                        
            except Exception as e:
                print(f"❌ 接收结果时出错: {e}")
            
            if recognition_results:
                print("📊 收到的识别结果:")
                for i, result in enumerate(recognition_results):
                    print(f"   {i+1}. {result}")
                return True, recognition_results[-1]  # 返回最后一个结果
            else:
                print("❌ 未收到任何识别结果")
                return False, ""
                
    except Exception as e:
        print(f"❌ WebSocket连接错误: {e}")
        return False, ""

def main():
    """主函数"""
    print("🧪 ESP32真实音频WebSocket测试工具")
    print("=" * 60)
    print("📋 测试目标:")
    print("   - 使用ESP32采集的真实音频文件")
    print("   - 验证音频质量是否能被百度识别")
    print("   - 确定问题是否在实时传输过程")
    print()
    
    # 加载ESP32音频文件
    audio_file = "backup_audio_11657.wav"
    audio_data, sample_rate, channels, sample_width = load_esp32_audio(audio_file)
    
    if audio_data is None:
        print("❌ 无法加载音频文件")
        return
    
    # 验证音频格式
    if sample_rate != 16000:
        print(f"⚠️ 采样率不匹配: {sample_rate} Hz (期望16000 Hz)")
    if channels != 1:
        print(f"⚠️ 声道数不匹配: {channels} (期望1个声道)")
    if sample_width != 2:
        print(f"⚠️ 位深度不匹配: {sample_width*8} bit (期望16 bit)")
    
    try:
        # 运行WebSocket测试
        print("\n🚀 开始WebSocket测试...")
        success, result = asyncio.run(test_esp32_audio_websocket(audio_data))
        
        print("\n" + "=" * 60)
        if success and result:
            print("🎉 ESP32音频WebSocket测试成功！")
            print(f"🎯 识别结果: {result}")
            print("\n💡 结论：")
            print("   ✅ ESP32音频质量正常，能被百度识别")
            print("   ❌ 问题在ESP32实时WebSocket传输过程中")
            print("\n🔧 需要检查ESP32代码:")
            print("   - WebSocket发送的数据格式")
            print("   - 实时音频缓冲区处理")
            print("   - 数据类型转换问题")
        else:
            print("❌ ESP32音频测试失败")
            print("💡 可能原因:")
            print("   - 音频文件格式不符合百度要求")
            print("   - WebSocket协议问题")
            print("   - 网络连接问题")
            
    except KeyboardInterrupt:
        print("\n⚡ 用户中断测试")
    except Exception as e:
        print(f"\n❌ 测试异常: {e}")

if __name__ == "__main__":
    main()
