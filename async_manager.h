#ifndef ASYNC_MANAGER_H
#define ASYNC_MANAGER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <WiFi.h>

// 任务类型定义
enum TaskType {
  TASK_PHOTO,
  TASK_SPEECH,
  TASK_DOUBAO,
  TASK_IDLE
};

// 任务状态定义
enum TaskStatus {
  STATUS_PENDING,
  STATUS_RUNNING,
  STATUS_COMPLETED,
  STATUS_FAILED
};

// 任务数据结构
struct AsyncTask {
  TaskType type;
  TaskStatus status;
  char filename[64];
  String question;
  String result;
  unsigned long timestamp;
  int taskId;
};

// 内存池配置
#define MEMORY_POOL_SIZE 4
#define MEMORY_BLOCK_SIZE (64 * 1024)  // 64KB per block
#define BASE64_BUFFER_SIZE (32 * 1024)  // 32KB for Base64 encoding
#define JSON_BUFFER_SIZE (16 * 1024)   // 16KB for JSON construction

// 任务队列配置
#define TASK_QUEUE_SIZE 10
#define MAX_CONCURRENT_TASKS 3

// 内存池管理结构
struct MemoryBlock {
  uint8_t* data;
  size_t size;
  bool inUse;
  unsigned long allocTime;
};

class AsyncManager {
public:
  // 初始化异步管理器
  bool init();
  
  // 任务管理
  int addTask(TaskType type, const char* filename = nullptr, const String& question = "");
  bool isTaskCompleted(int taskId);
  String getTaskResult(int taskId);
  TaskStatus getTaskStatus(int taskId);
  
  // 内存池管理
  uint8_t* allocateMemory(size_t size);
  void freeMemory(uint8_t* ptr);
  size_t getAvailableMemory();
  
  // 任务执行状态
  bool isSystemBusy();
  int getActiveTaskCount();
  
  // 清理和维护
  void cleanup();
  void printStatus();
  
private:
  // FreeRTOS 组件
  QueueHandle_t taskQueue;
  SemaphoreHandle_t memoryMutex;
  SemaphoreHandle_t taskMutex;
  
  // 任务管理
  AsyncTask activeTasks[MAX_CONCURRENT_TASKS];
  int nextTaskId;
  
  // 内存池
  MemoryBlock memoryPool[MEMORY_POOL_SIZE];
  
  // 任务处理函数
  static void taskManagerTask(void* parameter);
  static void photoTask(void* parameter);
  static void speechTask(void* parameter);
  static void doubaoTask(void* parameter);
  
  // 内部辅助函数
  int findFreeTaskSlot();
  MemoryBlock* findFreeMemoryBlock(size_t size);
  void initMemoryPool();
  void executeTask(AsyncTask* task);
};

// 全局异步管理器实例
extern AsyncManager asyncManager;

// 异步API函数
int async_take_photo(const char* filename);
int async_speech_recognition();
int async_doubao_analysis(const char* imagePath, const String& question);

// 流式处理函数
bool stream_base64_encode_to_file(const char* imagePath, const char* outputPath);
bool stream_json_build_to_file(const char* imagePath, const String& question, const char* jsonPath);

#endif // ASYNC_MANAGER_H