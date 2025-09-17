#ifndef TTS_H
#define TTS_H

#include <Arduino.h>
#include <SoftwareSerial.h>
#include <UTF8ToGB2312.h>

/**
 * TTS模块头文件
 * 功能：文字转GB2312编码，串口通信
 */

// TTS模块配置
#define TTS_SERIAL_BAUD 9600
#define TTS_RX_PIN D1  // D1作为RX
#define TTS_TX_PIN D2  // D2作为TX
#define TTS_BUFFER_SIZE 512
#define GB2312_BUFFER_SIZE 1024

// TTS模块状态
enum TTSStatus {
  TTS_IDLE,
  TTS_RECEIVING,
  TTS_CONVERTING,
  TTS_SENDING,
  TTS_ERROR
};
-

/**
 * TTS模块初始化
 * @return 初始化是否成功
 */
bool tts_init();

/**
 * 处理串口输入并转换为GB2312
 * 在主循环中调用
 */
void tts_process();

/**
 * 处理真实串口输入并进行TTS组包发送
 * 在主循环中调用
 */
void tts_process_serial();

/**
 * 构建TTS数据包
 * @param gb2312_data GB2312编码的数据
 * @param data_length GB2312数据长度
 * @param packet_buffer 输出数据包缓冲区
 * @param buffer_size 缓冲区大小
 * @return 数据包总长度，-1表示失败
 */
int build_tts_packet(const uint8_t* gb2312_data, int data_length, uint8_t* packet_buffer, int buffer_size);

/**
 * 通过虚拟串口发送TTS数据包
 * @param packet_data 数据包
 * @param packet_length 数据包长度
 */
void send_tts_packet(const uint8_t* packet_data, int packet_length);

/**
 * UTF-8字符串转换为GB2312编码
 * @param utf8_str UTF-8编码的输入字符串
 * @param gb2312_buffer GB2312输出缓冲区
 * @param buffer_size 输出缓冲区大小
 * @return 转换后的字节数，-1表示失败
 */
int utf8_to_gb2312(const char* utf8_str, uint8_t* gb2312_buffer, int buffer_size);

/**
 * 获取UTF-8字符的字节数
 * @param first_byte UTF-8字符的第一个字节
 * @return 字符占用的字节数
 */
int get_utf8_char_length(uint8_t first_byte);

/**
 * 检查是否为中文字符
 * @param utf8_char UTF-8字符指针
 * @return 是否为中文字符
 */
bool is_chinese_char(const uint8_t* utf8_char);

/**
 * 打印GB2312编码的十六进制表示
 * @param gb2312_data GB2312数据
 * @param length 数据长度
 */
void print_gb2312_hex(const uint8_t* gb2312_data, int length);

/**
 * 获取TTS模块当前状态
 * @return 当前状态
 */
TTSStatus tts_get_status();

/**
 * 重置TTS模块状态
 */
void tts_reset();

/**
 * 处理QWEN分析结果并通过TTS播报
 * 完整流程：UTF8→GB2312→组包→发送
 * @param qwen_result QWEN分析结果（UTF-8编码）
 * @return 处理是否成功
 */
bool process_qwen_to_tts(const String& qwen_result);

// 外部访问软件串口对象
extern SoftwareSerial ttsSerial;

#endif // TTS_H