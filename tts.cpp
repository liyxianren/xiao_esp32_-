#include "tts.h"

// 全局变量
SoftwareSerial ttsSerial(TTS_RX_PIN, TTS_TX_PIN);  // 使用软件串口，D1为RX，D2为TX

TTSStatus current_status = TTS_IDLE;
char input_buffer[TTS_BUFFER_SIZE];
int input_index = 0;
bool receiving_text = false;

// 真实串口处理相关变量
char serial_input_buffer[TTS_BUFFER_SIZE];
int serial_input_index = 0;
bool waiting_for_start = true;  // 等待'1'开始标志

// UTF8ToGB2312库使用GB全局对象

/**
 * TTS模块初始化
 */
bool tts_init() {
  Serial.println("[TTS] 初始化TTS模块...");

  // 使用SoftwareSerial初始化
  ttsSerial.begin(TTS_SERIAL_BAUD);

  Serial.printf("[TTS] 软件串口初始化: RX=D%d, TX=D%d, 波特率=%d\n",
                TTS_RX_PIN, TTS_TX_PIN, TTS_SERIAL_BAUD);

  // 清空输入缓冲区
  memset(input_buffer, 0, TTS_BUFFER_SIZE);
  input_index = 0;
  receiving_text = false;
  current_status = TTS_IDLE;

  // 发送测试数据验证串口工作
  Serial.println("[TTS] 发送测试字节 0xAA...");
  ttsSerial.write(0xAA);
  delay(10);

  Serial.println("[TTS] TTS模块初始化完成（SoftwareSerial）");
  Serial.println("[TTS] GB2312转换功能可用");

  return true;
}

// 接收包缓冲区
static uint8_t rx_packet_buffer[64];
static int rx_packet_index = 0;
static unsigned long last_rx_time = 0;

/**
 * 处理TTS模块返回的数据（接收包）
 */
void tts_process() {
  // 检查软件串口是否有数据
  while (ttsSerial.available()) {
    uint8_t c = ttsSerial.read();
    unsigned long now = millis();

    // 如果超过100ms没有数据，重置接收缓冲区（新的数据包开始）
    if (rx_packet_index > 0 && (now - last_rx_time) > 100) {
      rx_packet_index = 0;
    }
    last_rx_time = now;

    // 存储接收到的字节
    if (rx_packet_index < sizeof(rx_packet_buffer)) {
      rx_packet_buffer[rx_packet_index++] = c;
    }

    // 检查是否收到完整的响应包（帧头0xFD + 至少1字节）
    if (rx_packet_index >= 1 && rx_packet_buffer[0] == 0xFD) {
      // 如果收到足够的字节来判断长度
      if (rx_packet_index >= 3) {
        int expected_len = (rx_packet_buffer[1] << 8) | rx_packet_buffer[2];
        int total_expected = 3 + expected_len;  // 帧头(1) + 长度(2) + 数据(expected_len)

        // 收到完整包
        if (rx_packet_index >= total_expected) {
          // ========== 2. 接收包 ==========
          Serial.println("\n========== [TTS] 接收包 ==========");
          Serial.printf("[TTS] 接收时间: %lu ms\n", now);
          Serial.printf("[TTS] 接收长度: %d 字节\n", rx_packet_index);
          Serial.print("[TTS] 接收数据(HEX): ");
          for (int i = 0; i < rx_packet_index; i++) {
            if (rx_packet_buffer[i] < 0x10) Serial.print("0");
            Serial.print(rx_packet_buffer[i], HEX);
            Serial.print(" ");
          }
          Serial.println();

          // 解析接收包结构
          Serial.println("[TTS] 接收包解析:");
          Serial.printf("[TTS]   帧头: 0x%02X\n", rx_packet_buffer[0]);
          Serial.printf("[TTS]   长度: %d (0x%02X 0x%02X)\n", expected_len, rx_packet_buffer[1], rx_packet_buffer[2]);
          if (rx_packet_index >= 4) {
            uint8_t status = rx_packet_buffer[3];
            Serial.printf("[TTS]   状态: 0x%02X", status);
            // 解析状态码含义
            switch (status) {
              case 0x00: Serial.println(" (命令执行成功)"); break;
              case 0x01: Serial.println(" (命令执行失败)"); break;
              case 0x02: Serial.println(" (芯片忙)"); break;
              case 0x03: Serial.println(" (数据校验错误)"); break;
              case 0x4F: Serial.println(" (播放完成)"); break;
              default: Serial.println(" (未知状态)"); break;
            }
          }
          Serial.println("====================================\n");

          // 重置接收缓冲区
          rx_packet_index = 0;
        }
      }
    } else if (rx_packet_buffer[0] != 0xFD && rx_packet_index == 1) {
      // 如果第一个字节不是0xFD，可能是单字节响应
      Serial.println("\n========== [TTS] 接收包 ==========");
      Serial.printf("[TTS] 接收时间: %lu ms\n", now);
      Serial.printf("[TTS] 单字节响应: 0x%02X", c);
      switch (c) {
        case 0x00: Serial.println(" (命令执行成功)"); break;
        case 0x01: Serial.println(" (命令执行失败)"); break;
        case 0x02: Serial.println(" (芯片忙)"); break;
        case 0x03: Serial.println(" (数据校验错误)"); break;
        case 0x4F: Serial.println(" (播放完成)"); break;
        case 0x41: Serial.println(" (收到合成命令)"); break;
        default: Serial.println(" (未知响应)"); break;
      }
      Serial.println("====================================\n");
      rx_packet_index = 0;
    }
  }
}

/**
 * UTF-8字符串转换为GB2312编码
 */
int utf8_to_gb2312(const char* utf8_str, uint8_t* gb2312_buffer, int buffer_size) {
  if (!utf8_str || !gb2312_buffer || buffer_size <= 0) {
    return -1;
  }
  
  Serial.println("[TTS] 开始UTF-8到GB2312转换...");
  
  // 使用UTF8ToGB2312库的GB.get()方法进行转换
  String gb2312_result = GB.get(utf8_str);
  
  if (gb2312_result.length() > 0 && gb2312_result.length() < buffer_size) {
    // 将String结果复制到缓冲区
    memcpy(gb2312_buffer, gb2312_result.c_str(), gb2312_result.length());
    Serial.println("[TTS] UTF-8到GB2312转换完成，输出长度: " + String(gb2312_result.length()) + " 字节");
    return gb2312_result.length();
  } else {
    Serial.println("[TTS] UTF-8到GB2312转换失败或缓冲区不足");
    return -1;
  }
}

/**
 * 获取UTF-8字符的字节数
 */
int get_utf8_char_length(uint8_t first_byte) {
  // 基于位运算判断UTF-8字符字节数
  if ((first_byte & 0x80) == 0) return 1;      // 0xxxxxxx
  if ((first_byte & 0xE0) == 0xC0) return 2;  // 110xxxxx
  if ((first_byte & 0xF0) == 0xE0) return 3;  // 1110xxxx
  if ((first_byte & 0xF8) == 0xF0) return 4;  // 11110xxx
  return 1; // 默认返回1
}

/**
 * 检查是否为中文字符
 */
bool is_chinese_char(const uint8_t* utf8_char) {
  if (!utf8_char) return false;
  
  // 简单的中文字符判断（基于UTF-8编码范围0x4E00-0x9FFF）
  if (utf8_char[0] == 0xE4 || utf8_char[0] == 0xE5 || 
      utf8_char[0] == 0xE6 || utf8_char[0] == 0xE7 || 
      utf8_char[0] == 0xE8 || utf8_char[0] == 0xE9) {
    return true;
  }
  return false;
}

/**
 * 打印GB2312编码的十六进制表示
 */
void print_gb2312_hex(const uint8_t* gb2312_data, int length) {
  if (!gb2312_data || length <= 0) {
    Serial.println("[TTS] 无效的GB2312数据");
    return;
  }
  
  Serial.print("[TTS] GB2312十六进制: ");
  for (int i = 0; i < length; i++) {
    if (gb2312_data[i] < 0x10) {
      Serial.print("0");
    }
    Serial.print(gb2312_data[i], HEX);
    Serial.print(" ");
  }
  Serial.println();
  
  // 同时打印字符表示（仅用于调试）
  Serial.print("[TTS] GB2312字符: ");
  for (int i = 0; i < length; i++) {
    if (gb2312_data[i] >= 0x20 && gb2312_data[i] <= 0x7E) {
      Serial.print((char)gb2312_data[i]);
    } else {
      Serial.print(".");
    }
  }
  Serial.println();
}

/**
 * 获取TTS模块当前状态
 */
TTSStatus tts_get_status() {
  return current_status;
}

/**
 * 重置TTS模块状态
 */
void tts_reset() {
  current_status = TTS_IDLE;
  memset(input_buffer, 0, TTS_BUFFER_SIZE);
  input_index = 0;
  receiving_text = false;
  
  // 重置真实串口相关状态
  memset(serial_input_buffer, 0, TTS_BUFFER_SIZE);
  serial_input_index = 0;
  waiting_for_start = true;
  
  Serial.println("[TTS] TTS模块状态已重置");
}

/**
 * 处理真实串口输入并进行TTS组包发送
 */
void tts_process_serial() {
  // 检查真实串口是否有数据
  while (Serial.available()) {
    char c = Serial.read();
    
    // 实时显示接收到的字符
    Serial.print("[TTS] 真实串口接收字符: '");
    if (c >= 32 && c <= 126) {
      Serial.print(c);
    } else {
      Serial.print("0x");
      Serial.print((uint8_t)c, HEX);
    }
    Serial.println("'");
    
    // 如果正在等待开始标志
    if (waiting_for_start) {
      if (c == '1') {
        waiting_for_start = false;
        serial_input_index = 0;
        Serial.println("[TTS] 检测到开始标志'1'，开始接收文本");
        continue;
      } else {
        // 忽略非'1'字符
        continue;
      }
    }
    
    // 如果收到换行符，处理完整的输入
    if (c == '\n' || c == '\r') {
      if (serial_input_index > 0) {
        serial_input_buffer[serial_input_index] = '\0';  // 添加字符串结束符
        
        Serial.println("\n[TTS] 收到完整TTS文本: " + String(serial_input_buffer));
        Serial.println("[TTS] 文本长度: " + String(serial_input_index) + " 字节");
        
        // 转换为GB2312
        uint8_t gb2312_buffer[GB2312_BUFFER_SIZE];
        int gb2312_length = utf8_to_gb2312(serial_input_buffer, gb2312_buffer, GB2312_BUFFER_SIZE);
        
        if (gb2312_length > 0) {
          Serial.println("[TTS] GB2312转换成功，长度: " + String(gb2312_length) + " 字节");
          print_gb2312_hex(gb2312_buffer, gb2312_length);
          
          // 构建TTS数据包
          uint8_t packet_buffer[TTS_BUFFER_SIZE];
          int packet_length = build_tts_packet(gb2312_buffer, gb2312_length, packet_buffer, TTS_BUFFER_SIZE);
          
          if (packet_length > 0) {
            Serial.println("[TTS] TTS数据包构建成功，长度: " + String(packet_length) + " 字节");
            
            // 打印数据包十六进制
            Serial.print("[TTS] TTS数据包: ");
            for (int i = 0; i < packet_length; i++) {
              if (packet_buffer[i] < 0x10) {
                Serial.print("0");
              }
              Serial.print(packet_buffer[i], HEX);
              Serial.print(" ");
            }
            Serial.println();
            
            // 通过虚拟串口发送数据包
            send_tts_packet(packet_buffer, packet_length);
          } else {
            Serial.println("[TTS] TTS数据包构建失败");
          }
        } else {
          Serial.println("[TTS] GB2312转换失败");
        }
        
        // 重置输入缓冲区，准备接收下一个'1'开始的命令
        memset(serial_input_buffer, 0, TTS_BUFFER_SIZE);
        serial_input_index = 0;
        waiting_for_start = true;
        Serial.println("[TTS] 等待下一个'1'开始标志");
      }
    }
    // 如果是普通字符，添加到缓冲区
    else if (serial_input_index < TTS_BUFFER_SIZE - 1) {
      serial_input_buffer[serial_input_index++] = c;
      Serial.println("[TTS] 字符已添加到真实串口缓冲区，当前长度: " + String(serial_input_index));
    } else {
      Serial.println("[TTS] 警告: 真实串口输入缓冲区已满，忽略字符");
    }
  }
}

/**
 * 构建TTS数据包
 * 数据包格式：帧头(0xFD) + 长度(高字节+低字节) + 命令(0x01) + 参数(0x01) + GB2312数据
 */
int build_tts_packet(const uint8_t* gb2312_data, int data_length, uint8_t* packet_buffer, int buffer_size) {
  if (!gb2312_data || !packet_buffer || data_length <= 0) {
    return -1;
  }
  
  // 计算数据包总长度：帧头(1) + 长度(2) + 命令(1) + 参数(1) + 数据(data_length)
  int total_length = 5 + data_length;
  
  if (total_length > buffer_size) {
    Serial.println("[TTS] 错误: 数据包长度超出缓冲区大小");
    return -1;
  }
  
  int index = 0;
  
  // 帧头
  packet_buffer[index++] = 0xFD;
  
  // 长度（数据长度 + 命令 + 参数 = data_length + 2）
  int payload_length = data_length + 2;
  packet_buffer[index++] = (payload_length >> 8) & 0xFF;  // 高字节
  packet_buffer[index++] = payload_length & 0xFF;         // 低字节
  
  // 命令
  packet_buffer[index++] = 0x01;
  
  // 参数
  packet_buffer[index++] = 0x01;
  
  // GB2312数据
  memcpy(&packet_buffer[index], gb2312_data, data_length);
  index += data_length;
  
  Serial.println("[TTS] 数据包构建详情:");
  Serial.println("[TTS] - 帧头: 0xFD");
  Serial.println("[TTS] - 长度: 0x" + String(payload_length >> 8, HEX) + " 0x" + String(payload_length & 0xFF, HEX) + " (" + String(payload_length) + ")");
  Serial.println("[TTS] - 命令: 0x01");
  Serial.println("[TTS] - 参数: 0x01");
  Serial.println("[TTS] - 数据长度: " + String(data_length) + " 字节");
  
  return total_length;
}

/**
 * 通过虚拟串口发送TTS数据包
 */
void send_tts_packet(const uint8_t* packet_data, int packet_length) {
  if (!packet_data || packet_length <= 0) {
    Serial.println("[TTS] 错误: 无效的数据包");
    return;
  }

  // ========== 1. 发送包 ==========
  Serial.println("\n========== [TTS] 发送包 ==========");
  Serial.printf("[TTS] 发送时间: %lu ms\n", millis());
  Serial.printf("[TTS] 发送长度: %d 字节\n", packet_length);
  Serial.print("[TTS] 发送数据(HEX): ");
  for (int i = 0; i < packet_length; i++) {
    if (packet_data[i] < 0x10) Serial.print("0");
    Serial.print(packet_data[i], HEX);
    Serial.print(" ");
  }
  Serial.println();

  // 解析发送包结构
  Serial.println("[TTS] 发送包解析:");
  Serial.printf("[TTS]   帧头: 0x%02X\n", packet_data[0]);
  if (packet_length >= 3) {
    int payload_len = (packet_data[1] << 8) | packet_data[2];
    Serial.printf("[TTS]   长度: %d (0x%02X 0x%02X)\n", payload_len, packet_data[1], packet_data[2]);
  }
  if (packet_length >= 4) {
    Serial.printf("[TTS]   命令: 0x%02X\n", packet_data[3]);
  }
  if (packet_length >= 5) {
    Serial.printf("[TTS]   参数: 0x%02X\n", packet_data[4]);
  }
  if (packet_length > 5) {
    Serial.printf("[TTS]   数据: %d 字节\n", packet_length - 5);
  }
  Serial.println("====================================\n");

  // 发送前清空接收缓冲区，避免残留数据干扰
  while (ttsSerial.available()) {
    ttsSerial.read();
  }

  // 通过虚拟串口发送数据包
  // SoftwareSerial在高波特率下需要适当延时确保稳定
  for (int i = 0; i < packet_length; i++) {
    ttsSerial.write(packet_data[i]);
    delayMicroseconds(500);  // 每字节间加500微秒延时，提高稳定性
  }

  // 等待数据发送完成
  delay(10);

  Serial.println("[TTS] 发送完成，等待TTS模块响应...");
}

/**
 * 直接播报UTF-8文本（主要接口）
 */
bool tts_speak(const char* text) {
  if (!text || strlen(text) == 0) {
    Serial.println("[TTS] 错误: 文本为空");
    return false;
  }

  Serial.println("\n[TTS] ========== 开始播报 ==========");
  Serial.printf("[TTS] 原始文本: %s\n", text);
  Serial.printf("[TTS] 文本长度: %d 字节\n", strlen(text));

  // 转换为GB2312
  uint8_t gb2312_buffer[GB2312_BUFFER_SIZE];
  int gb2312_length = utf8_to_gb2312(text, gb2312_buffer, GB2312_BUFFER_SIZE);

  if (gb2312_length <= 0) {
    Serial.println("[TTS] 错误: GB2312转换失败");
    return false;
  }

  Serial.printf("[TTS] GB2312长度: %d 字节\n", gb2312_length);
  print_gb2312_hex(gb2312_buffer, gb2312_length);

  // 构建TTS数据包
  uint8_t packet_buffer[TTS_BUFFER_SIZE];
  int packet_length = build_tts_packet(gb2312_buffer, gb2312_length, packet_buffer, TTS_BUFFER_SIZE);

  if (packet_length <= 0) {
    Serial.println("[TTS] 错误: 数据包构建失败");
    return false;
  }

  // 发送数据包
  send_tts_packet(packet_buffer, packet_length);

  Serial.println("[TTS] ========== 播报完成 ==========\n");
  return true;
}

/**
 * 直接播报String文本（便捷接口）
 */
bool tts_speak(const String& text) {
  return tts_speak(text.c_str());
}