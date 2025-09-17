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
BAIDU_WS_URL = "wss://vop.baidu.com/realtime_asr"

# 测试用音频数据（200ms的16kHz PCM静音，模拟ESP32发送的数据）
def generate_test_audio():
    """生成测试用音频数据"""
    samples = int(16000 * 0.2)  # 200ms @ 16kHz
    audio_data = b'\x00\x00' * samples  # 静音PCM数据
    return audio_data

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
        
        # 连接WebSocket服务器
        async with websockets.connect(
            ws_url,
            extra_headers={
                'User-Agent': 'Python-BaiduASR-Test/1.0',
                'Origin': 'https://console.bce.baidu.com'
            }
        ) as websocket:
            print("✅ WebSocket连接成功！")
            
            # 构建START帧
            start_frame = {
                "type": "START",
                "data": {
                    "appid": BAIDU_APP_ID,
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
            
            # 等待服务器响应
            print("⏳ 等待服务器响应...")
            
            try:
                response = await asyncio.wait_for(websocket.recv(), timeout=5.0)
                print(f"📥 收到响应: {response}")
                
                # 解析响应
                try:
                    response_data = json.loads(response)
                    response_type = response_data.get("type", "UNKNOWN")
                    
                    if response_type == "CONNECTED":
                        print("✅ 认证成功！服务器确认连接")
                        
                        # 发送测试音频数据
                        print("📤 发送测试音频数据...")
                        test_audio = generate_test_audio()
                        await websocket.send(test_audio)
                        print(f"📤 音频数据长度: {len(test_audio)} bytes")
                        
                        # 发送FINISH帧
                        finish_frame = {"type": "FINISH"}
                        await websocket.send(json.dumps(finish_frame))
                        print("📤 发送FINISH帧")
                        
                        # 等待识别结果
                        print("⏳ 等待识别结果...")
                        while True:
                            try:
                                result = await asyncio.wait_for(websocket.recv(), timeout=3.0)
                                print(f"📥 识别结果: {result}")
                                
                                # 解析结果
                                result_data = json.loads(result)
                                if result_data.get("type") == "FIN_TEXT":
                                    break
                                    
                            except asyncio.TimeoutError:
                                print("⏰ 等待识别结果超时")
                                break
                        
                        print("🎯 测试完成 - 认证和通信成功！")
                        return True
                        
                    elif "err_no" in response_data:
                        err_no = response_data.get("err_no")
                        err_msg = response_data.get("err_msg", "未知错误")
                        print(f"❌ 认证失败: 错误码={err_no}, 错误信息={err_msg}")
                        
                        # 常见错误码解释
                        error_explanations = {
                            3307: "AppID不存在或无效",
                            3308: "AppKey错误",
                            3309: "AppID和AppKey不匹配",
                            3310: "账户余额不足或API调用超限",
                            3311: "服务未开通"
                        }
                        
                        if err_no in error_explanations:
                            print(f"💡 错误解释: {error_explanations[err_no]}")
                            
                        return False
                        
                    else:
                        print(f"❓ 未知响应类型: {response_type}")
                        return False
                        
                except json.JSONDecodeError:
                    print(f"❌ 响应JSON解析失败: {response}")
                    return False
                    
            except asyncio.TimeoutError:
                print("⏰ 服务器响应超时")
                return False
                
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
