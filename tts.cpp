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

  // 初始化虚拟串口
  ttsSerial.begin(TTS_SERIAL_BAUD);

  // 清空输入缓冲区
  memset(input_buffer, 0, TTS_BUFFER_SIZE);
  input_index = 0;
  receiving_text = false;
  current_status = TTS_IDLE;

  Serial.println("[TTS] TTS模块初始化完成（虚拟串口已启用）");
  Serial.println("[TTS] GB2312转换功能可用");

  return true;
}

/**
 * 处理串口输入并转换为GB2312
 */
void tts_process() {
  // 检查软件串口是否有数据
  while (ttsSerial.available()) {
    char c = ttsSerial.read();
    
    // 实时显示接收到的字符
    Serial.print("[TTS] 接收字符: '");
    if (c >= 32 && c <= 126) {
      Serial.print(c);
    } else {
      Serial.print("0x");
      Serial.print((uint8_t)c, HEX);
    }
    Serial.println("'");
    
    // 如果收到换行符，处理完整的输入
    if (c == '\n' || c == '\r') {
      if (input_index > 0) {
        input_buffer[input_index] = '\0';  // 添加字符串结束符
        
        Serial.println("\n[TTS] 收到完整消息: " + String(input_buffer));
        Serial.println("[TTS] 消息长度: " + String(input_index) + " 字节");
        
        // 回显数据到软件串口
        ttsSerial.print("Echo: ");
        ttsSerial.println(input_buffer);
        Serial.println("[TTS] 已回显数据到软件串口");
        
        // 转换为GB2312
        uint8_t gb2312_buffer[GB2312_BUFFER_SIZE];
        int gb2312_length = utf8_to_gb2312(input_buffer, gb2312_buffer, GB2312_BUFFER_SIZE);
        
        if (gb2312_length > 0) {
          Serial.println("[TTS] GB2312转换成功，长度: " + String(gb2312_length) + " 字节");
          print_gb2312_hex(gb2312_buffer, gb2312_length);
        } else {
          Serial.println("[TTS] GB2312转换失败");
        }
        
        // 重置输入缓冲区
        memset(input_buffer, 0, TTS_BUFFER_SIZE);
        input_index = 0;
      }
    }
    // 如果是普通字符，添加到缓冲区
    else if (input_index < TTS_BUFFER_SIZE - 1) {
      input_buffer[input_index++] = c;
      Serial.println("[TTS] 字符已添加到缓冲区，当前长度: " + String(input_index));
    } else {
      Serial.println("[TTS] 警告: 输入缓冲区已满，忽略字符");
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
  
  Serial.println("[TTS] 开始通过虚拟串口发送TTS数据包...");
  
  // 通过虚拟串口发送数据包
  for (int i = 0; i < packet_length; i++) {
    ttsSerial.write(packet_data[i]);
  }
  
  Serial.println("[TTS] TTS数据包发送完成，共发送 " + String(packet_length) + " 字节");
  Serial.println("[TTS] 数据包已通过D2(TX)发送到TTS模块");
}

/**
 * 处理QWEN分析结果并通过TTS播报
 * 完整流程：UTF8→GB2312→组包→发送
 */
bool process_qwen_to_tts(const String& qwen_result) {
  if (qwen_result.length() == 0) {
    Serial.println("[TTS] 警告: QWEN结果为空，跳过TTS处理");
    return false;
  }
  
  // 检查是否为失败结果，这些不需要TTS播报
  if (qwen_result == "分析失败" || 
      qwen_result == "WiFi未连接" || 
      qwen_result == "音频质量不足") {
    Serial.printf("[TTS] 跳过TTS播报: %s\n", qwen_result.c_str());
    return false;
  }
  
  Serial.println("🔊 [TTS] 开始处理QWEN结果到TTS的完整流程...");
  Serial.printf("[TTS] QWEN结果: %s\n", qwen_result.c_str());
  Serial.printf("[TTS] 结果长度: %d 字符\n", qwen_result.length());
  
  // 步骤1: UTF8→GB2312转换
  uint8_t gb2312_buffer[GB2312_BUFFER_SIZE];
  int gb2312_length = utf8_to_gb2312(qwen_result.c_str(), gb2312_buffer, GB2312_BUFFER_SIZE);
  
  if (gb2312_length <= 0) {
    Serial.println("[TTS] ❌ UTF8→GB2312转换失败");
    return false;
  }
  
  Serial.printf("[TTS] ✅ UTF8→GB2312转换成功，长度: %d 字节\n", gb2312_length);
  print_gb2312_hex(gb2312_buffer, gb2312_length);
  
  // 步骤2: 构建TTS数据包
  uint8_t packet_buffer[TTS_BUFFER_SIZE];
  int packet_length = build_tts_packet(gb2312_buffer, gb2312_length, packet_buffer, TTS_BUFFER_SIZE);
  
  if (packet_length <= 0) {
    Serial.println("[TTS] ❌ TTS数据包构建失败");
    return false;
  }
  
  Serial.printf("[TTS] ✅ TTS数据包构建成功，长度: %d 字节\n", packet_length);
  
  // 显示数据包内容（用于调试）
  Serial.print("[TTS] 📦 TTS数据包内容: ");
  for (int i = 0; i < packet_length; i++) {
    if (packet_buffer[i] < 0x10) {
      Serial.print("0");
    }
    Serial.print(packet_buffer[i], HEX);
    Serial.print(" ");
  }
  Serial.println();
  
  // 步骤3: 发送TTS数据包
  send_tts_packet(packet_buffer, packet_length);
  
  Serial.println("[TTS] 🎉 QWEN→TTS完整流程处理成功！");
  Serial.println("[TTS] 💬 TTS模块应该开始播报语音...");
  
  return true;
}