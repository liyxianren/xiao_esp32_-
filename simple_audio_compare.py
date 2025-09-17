#!/usr/bin/env python3
"""
简单音频对比分析 - 不依赖外部库
对比ESP32实时音频与成功录音的差异
"""

import wave
import struct
import os
import math

def analyze_wav_file(filename):
    """分析WAV文件的详细信息"""
    if not os.path.exists(filename):
        print(f"❌ 文件不存在: {filename}")
        return None
    
    try:
        with wave.open(filename, 'rb') as wav_file:
            # 基本信息
            frames = wav_file.getnframes()
            sample_rate = wav_file.getframerate()
            channels = wav_file.getnchannels()
            sample_width = wav_file.getsampwidth()
            duration = frames / sample_rate
            
            # 读取音频数据
            raw_audio = wav_file.readframes(frames)
            
            # 转换为数值列表
            if sample_width == 2:  # 16-bit
                # 解包为16位有符号整数
                audio_data = list(struct.unpack('<' + 'h' * frames, raw_audio))
            else:
                print(f"⚠️  未支持的采样位数: {sample_width}")
                return None
            
            # 手动计算统计数据
            min_val = min(audio_data)
            max_val = max(audio_data)
            mean_val = sum(audio_data) / len(audio_data)
            
            # 计算标准差
            variance = sum((x - mean_val) ** 2 for x in audio_data) / len(audio_data)
            std_val = math.sqrt(variance)
            
            # 计算RMS
            rms_val = math.sqrt(sum(x**2 for x in audio_data) / len(audio_data))
            
            # 计算过零率（简化版本）
            zero_crossings = sum(1 for i in range(1, len(audio_data)) 
                                if (audio_data[i] >= 0) != (audio_data[i-1] >= 0))
            
            stats = {
                'filename': filename,
                'duration': duration,
                'sample_rate': sample_rate,
                'channels': channels,
                'sample_width': sample_width,
                'total_samples': len(audio_data),
                'min_value': min_val,
                'max_value': max_val,
                'mean_value': mean_val,
                'std_value': std_val,
                'dynamic_range': max_val - min_val,
                'rms_level': rms_val,
                'zero_crossings': zero_crossings,
                'sample_data_preview': audio_data[:20]  # 前20个样本预览
            }
            
            return stats
            
    except Exception as e:
        print(f"❌ 分析文件失败 {filename}: {e}")
        return None

def compare_audio_files(file1, file2):
    """对比两个音频文件"""
    print("🔍 ESP32音频对比分析 - Linus式诊断")
    print("=" * 60)
    
    # 分析两个文件
    stats1 = analyze_wav_file(file1)
    stats2 = analyze_wav_file(file2)
    
    if not stats1 or not stats2:
        return None
    
    print(f"\n📊 【文件基本信息对比】")
    print(f"文件1 (成功): {os.path.basename(stats1['filename'])}")
    print(f"文件2 (实时): {os.path.basename(stats2['filename'])}")
    print("-" * 40)
    
    # 基本参数对比
    params = [
        ('duration', '时长(秒)'),
        ('sample_rate', '采样率'),
        ('channels', '声道数'), 
        ('total_samples', '总样本数')
    ]
    
    for param, desc in params:
        val1, val2 = stats1[param], stats2[param]
        status = "✅" if val1 == val2 else "❌"
        print(f"{status} {desc:12}: {val1:>10} vs {val2:>10}")
    
    print(f"\n🔊 【音频振幅分析 - 关键诊断】")
    print("-" * 40)
    
    # 振幅对比
    amplitude_params = [
        ('min_value', '最小值'),
        ('max_value', '最大值'),
        ('dynamic_range', '动态范围'),
        ('rms_level', 'RMS电平'),
        ('std_value', '标准差')
    ]
    
    for param, desc in amplitude_params:
        val1, val2 = stats1[param], stats2[param]
        ratio = val2 / val1 if val1 != 0 else float('inf')
        print(f"{desc:12}: {val1:>8.1f} vs {val2:>8.1f} (比值: {ratio:.3f})")
    
    # 样本预览
    print(f"\n🔍 【样本数据预览】")
    print("-" * 40)
    print(f"成功录音前10个样本: {stats1['sample_data_preview'][:10]}")
    print(f"实时录音前10个样本: {stats2['sample_data_preview'][:10]}")
    
    # 关键发现
    print(f"\n🎯 【Linus式关键发现】")
    print("-" * 40)
    
    dynamic_ratio = stats2['dynamic_range'] / stats1['dynamic_range']
    rms_ratio = stats2['rms_level'] / stats1['rms_level']
    
    print(f"动态范围比值: {dynamic_ratio:.3f} ({dynamic_ratio*100:.1f}%)")
    print(f"RMS电平比值: {rms_ratio:.3f} ({rms_ratio*100:.1f}%)")
    
    if dynamic_ratio < 0.1:
        print(f"🚨 致命问题: 实时音频动态范围过小！")
        print(f"   成功录音动态范围: {stats1['dynamic_range']:.0f}")
        print(f"   实时录音动态范围: {stats2['dynamic_range']:.0f}")
        print(f"   差距: {stats1['dynamic_range']/stats2['dynamic_range']:.1f}倍")
    
    if rms_ratio < 0.2:
        amplification = 1 / rms_ratio
        print(f"🚨 振幅不足: RMS电平过低！")
        print(f"   需要放大倍数: {amplification:.1f}倍")
    
    # 检查是否接近直流偏移
    if abs(stats2['mean_value']) > 1000:
        print(f"⚠️  检测到直流偏移: {stats2['mean_value']:.1f}")
        print(f"   可能需要高通滤波或交流耦合")
    
    # 检查数据范围异常
    if stats2['max_value'] < 5000 and stats2['min_value'] > -5000:
        print(f"🚨 数据范围异常小:")
        print(f"   范围: {stats2['min_value']} ~ {stats2['max_value']}")
        print(f"   正常16bit范围应该: -32768 ~ +32767")
    
    print(f"\n🛠️  【修复方案 - 立即行动】")
    print("-" * 40)
    
    amplification_needed = stats1['rms_level'] / stats2['rms_level']
    
    if amplification_needed > 5:
        amp_factor = int(amplification_needed)
        print(f"1. 🔧 音频放大: 放大 {amp_factor}倍")
        print(f"   ESP32代码修改:")
        print(f"   sample = (int16_t)(raw_sample * {amp_factor});")
        
    if stats2['dynamic_range'] < 100:
        print(f"2. 📈 I2S配置检查:")
        print(f"   - 检查I2S增益设置")
        print(f"   - 确认麦克风供电电压")
        print(f"   - 检查模拟增益配置")
    
    print(f"\n✅ 诊断完成")
    print(f"💡 建议优先尝试音频放大 {int(amplification_needed)}倍")
    
    return {
        'amplification_ratio': amplification_needed,
        'dynamic_ratio': dynamic_ratio,
        'rms_ratio': rms_ratio
    }

if __name__ == "__main__":
    # 对比文件
    successful_file = "backup_audio_11657.wav"    # 成功识别的录音
    realtime_file = "realtime_debug_21921.wav"    # 实时录音
    
    print("🎵 ESP32音频诊断工具 - Linus式问题诊断")
    print("找出实时WebSocket音频无法识别的根本原因\n")
    
    result = compare_audio_files(successful_file, realtime_file)
