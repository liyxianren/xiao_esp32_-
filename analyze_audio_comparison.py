#!/usr/bin/env python3
"""
音频对比分析脚本 - 对比ESP32实时音频与成功录音的差异
分析振幅、动态范围、频谱特征等关键参数
"""

import wave
import numpy as np
import os
import struct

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
            
            # 转换为numpy数组
            if sample_width == 2:  # 16-bit
                audio_data = np.frombuffer(raw_audio, dtype=np.int16)
            else:
                print(f"⚠️  未支持的采样位数: {sample_width}")
                return None
            
            # 统计分析
            stats = {
                'filename': filename,
                'duration': duration,
                'sample_rate': sample_rate,
                'channels': channels,
                'sample_width': sample_width,
                'total_samples': len(audio_data),
                'min_value': np.min(audio_data),
                'max_value': np.max(audio_data),
                'mean_value': np.mean(audio_data),
                'std_value': np.std(audio_data),
                'dynamic_range': np.max(audio_data) - np.min(audio_data),
                'rms_level': np.sqrt(np.mean(audio_data**2)),
                'zero_crossings': np.sum(np.diff(np.signbit(audio_data))),
                'audio_data': audio_data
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
        return
    
    print(f"\n📊 【文件基本信息对比】")
    print(f"文件1 (成功): {stats1['filename']}")
    print(f"文件2 (实时): {stats2['filename']}")
    print("-" * 40)
    
    # 基本参数对比
    params = ['duration', 'sample_rate', 'channels', 'total_samples']
    for param in params:
        val1, val2 = stats1[param], stats2[param]
        status = "✅" if val1 == val2 else "❌"
        print(f"{status} {param:15}: {val1:>10} vs {val2:>10}")
    
    print(f"\n🔊 【音频振幅分析 - 关键诊断】")
    print("-" * 40)
    
    # 振幅对比
    amplitude_params = ['min_value', 'max_value', 'dynamic_range', 'rms_level', 'std_value']
    for param in amplitude_params:
        val1, val2 = stats1[param], stats2[param]
        ratio = val2 / val1 if val1 != 0 else float('inf')
        print(f"{param:15}: {val1:>8} vs {val2:>8} (比值: {ratio:.3f})")
    
    # 关键发现
    print(f"\n🎯 【Linus式关键发现】")
    print("-" * 40)
    
    dynamic_ratio = stats2['dynamic_range'] / stats1['dynamic_range']
    rms_ratio = stats2['rms_level'] / stats1['rms_level']
    
    if dynamic_ratio < 0.1:
        print(f"🚨 致命问题: 实时音频动态范围过小 ({dynamic_ratio:.1%})")
        print(f"   成功录音: {stats1['dynamic_range']} 范围")
        print(f"   实时录音: {stats2['dynamic_range']} 范围")
        print(f"   💡 需要增加I2S增益或音频放大")
    
    if rms_ratio < 0.2:
        print(f"🚨 振幅不足: RMS电平过低 ({rms_ratio:.1%})")
        print(f"   💡 音频信号需要放大 {1/rms_ratio:.1f}倍")
    
    # 简单频谱分析
    print(f"\n📈 【频谱特征对比】")
    print("-" * 40)
    
    # 计算前1000个样本的FFT（简单分析）
    n_samples = min(1000, len(stats1['audio_data']), len(stats2['audio_data']))
    
    fft1 = np.abs(np.fft.fft(stats1['audio_data'][:n_samples]))
    fft2 = np.abs(np.fft.fft(stats2['audio_data'][:n_samples]))
    
    # 找到主要频率成分
    peak_freq1_idx = np.argmax(fft1[1:n_samples//2]) + 1
    peak_freq2_idx = np.argmax(fft2[1:n_samples//2]) + 1
    
    peak_freq1 = peak_freq1_idx * stats1['sample_rate'] / n_samples
    peak_freq2 = peak_freq2_idx * stats2['sample_rate'] / n_samples
    
    print(f"主要频率成分:")
    print(f"  成功录音: {peak_freq1:.1f} Hz (幅度: {fft1[peak_freq1_idx]:.1f})")
    print(f"  实时录音: {peak_freq2:.1f} Hz (幅度: {fft2[peak_freq2_idx]:.1f})")
    
    # 生成修复建议
    print(f"\n🛠️  【修复方案 - Linus式解决】")
    print("-" * 40)
    
    amplification_needed = stats1['rms_level'] / stats2['rms_level']
    
    if amplification_needed > 10:
        print(f"1. 🔧 音频放大: 需要放大 {amplification_needed:.1f}倍")
        print(f"   - 修改ESP32代码: sample = (int16_t)(raw_sample * {amplification_needed:.0f});")
        print(f"   - 或调整I2S增益配置")
        
    if stats2['max_value'] < 5000:
        print(f"2. 📈 I2S配置优化:")
        print(f"   - 检查麦克风增益设置")
        print(f"   - 调整I2S采样配置")
        print(f"   - 确认硬件连接和供电")
    
    print(f"\n✅ 分析完成 - 问题定位精确")
    
    return {
        'amplification_ratio': amplification_needed,
        'dynamic_ratio': dynamic_ratio,
        'rms_ratio': rms_ratio,
        'stats1': stats1,
        'stats2': stats2
    }

if __name__ == "__main__":
    # 对比文件
    successful_file = "backup_audio_11657.wav"    # 成功识别的录音
    realtime_file = "realtime_debug_21921.wav"    # 实时录音
    
    print("🎵 ESP32音频诊断工具 - Linus Torvalds风格")
    print("分析实时WebSocket音频与成功HTTP录音的差异\n")
    
    result = compare_audio_files(successful_file, realtime_file)
    
    if result and result['amplification_ratio'] > 5:
        print(f"\n🔥 【立即行动方案】")
        print(f"音频放大系数: {result['amplification_ratio']:.1f}倍")
        print(f"建议在ESP32代码中添加:")
        print(f"sample = (int16_t)(raw_sample * {result['amplification_ratio']:.0f});")
