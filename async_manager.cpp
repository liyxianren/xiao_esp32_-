#include "async_manager.h"
#include "camera.h"
#include "baidu.h"
#include "doubao.h"
#include "FS.h"
#include "SD.h"
#include "mbedtls/base64.h"
#include <ArduinoJson.h>

// 全局异步管理器实例
AsyncManager asyncManager;

// 任务处理器句柄
static TaskHandle_t taskManagerHandle = NULL;
static TaskHandle_t photoTaskHandle = NULL;
static TaskHandle_t speechTaskHandle = NULL;
static TaskHandle_t doubaoTaskHandle = NULL;

bool AsyncManager::init() {
  Serial.println("🚀 初始化异步管理器...");
  
  // 初始化内存池
  initMemoryPool();
  
  // 创建互斥锁
  memoryMutex = xSemaphoreCreateMutex();
  taskMutex = xSemaphoreCreateMutex();
  
  if (!memoryMutex || !taskMutex) {
    Serial.println("❌ 互斥锁创建失败");
    return false;
  }
  
  // 创建任务队列
  taskQueue = xQueueCreate(TASK_QUEUE_SIZE, sizeof(AsyncTask));
  if (!taskQueue) {
    Serial.println("❌ 任务队列创建失败");
    return false;
  }
  
  // 初始化任务管理
  nextTaskId = 1;
  for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
    activeTasks[i].type = TASK_IDLE;
    activeTasks[i].status = STATUS_PENDING;
    activeTasks[i].taskId = 0;
  }
  
  // 创建任务管理器任务
  xTaskCreatePinnedToCore(
    taskManagerTask,
    "TaskManager",
    8192,  // 8KB stack
    this,
    2,     // 高优先级
    &taskManagerHandle,
    1      // 运行在核心1
  );
  
  if (!taskManagerHandle) {
    Serial.println("❌ 任务管理器创建失败");
    return false;
  }
  
  Serial.println("✅ 异步管理器初始化完成");
  Serial.printf("📊 内存池: %d 块 x %d KB\n", MEMORY_POOL_SIZE, MEMORY_BLOCK_SIZE / 1024);
  Serial.printf("📊 任务队列: %d 个任务槽\n", TASK_QUEUE_SIZE);
  Serial.printf("📊 并发任务: %d 个\n", MAX_CONCURRENT_TASKS);
  
  return true;
}

void AsyncManager::initMemoryPool() {
  Serial.println("💾 初始化内存池...");
  
  for (int i = 0; i < MEMORY_POOL_SIZE; i++) {
    memoryPool[i].data = (uint8_t*)ps_malloc(MEMORY_BLOCK_SIZE);
    memoryPool[i].size = MEMORY_BLOCK_SIZE;
    memoryPool[i].inUse = false;
    memoryPool[i].allocTime = 0;
    
    if (!memoryPool[i].data) {
      Serial.printf("❌ 内存块 %d 分配失败\n", i);
    } else {
      Serial.printf("✅ 内存块 %d: %d KB\n", i, MEMORY_BLOCK_SIZE / 1024);
    }
  }
}

uint8_t* AsyncManager::allocateMemory(size_t size) {
  if (xSemaphoreTake(memoryMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
    return nullptr;
  }
  
  MemoryBlock* block = findFreeMemoryBlock(size);
  if (block) {
    block->inUse = true;
    block->allocTime = millis();
    xSemaphoreGive(memoryMutex);
    return block->data;
  }
  
  xSemaphoreGive(memoryMutex);
  Serial.printf("⚠️ 内存池无可用块 (需要 %d 字节)\n", size);
  return nullptr;
}

void AsyncManager::freeMemory(uint8_t* ptr) {
  if (!ptr) return;
  
  if (xSemaphoreTake(memoryMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
    for (int i = 0; i < MEMORY_POOL_SIZE; i++) {
      if (memoryPool[i].data == ptr) {
        memoryPool[i].inUse = false;
        memoryPool[i].allocTime = 0;
        break;
      }
    }
    xSemaphoreGive(memoryMutex);
  }
}

MemoryBlock* AsyncManager::findFreeMemoryBlock(size_t size) {
  for (int i = 0; i < MEMORY_POOL_SIZE; i++) {
    if (!memoryPool[i].inUse && memoryPool[i].size >= size) {
      return &memoryPool[i];
    }
  }
  return nullptr;
}

size_t AsyncManager::getAvailableMemory() {
  size_t available = 0;
  if (xSemaphoreTake(memoryMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    for (int i = 0; i < MEMORY_POOL_SIZE; i++) {
      if (!memoryPool[i].inUse) {
        available += memoryPool[i].size;
      }
    }
    xSemaphoreGive(memoryMutex);
  }
  return available;
}

int AsyncManager::addTask(TaskType type, const char* filename, const String& question) {
  AsyncTask task;
  task.type = type;
  task.status = STATUS_PENDING;
  task.timestamp = millis();
  task.taskId = nextTaskId++;
  task.question = question;
  
  if (filename) {
    strncpy(task.filename, filename, sizeof(task.filename) - 1);
    task.filename[sizeof(task.filename) - 1] = '\0';
  } else {
    task.filename[0] = '\0';
  }
  
  if (xQueueSend(taskQueue, &task, pdMS_TO_TICKS(1000)) == pdTRUE) {
    Serial.printf("📋 任务已添加: ID=%d, 类型=%d\n", task.taskId, task.type);
    return task.taskId;
  }
  
  Serial.println("❌ 任务队列已满");
  return -1;
}

int AsyncManager::findFreeTaskSlot() {
  for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
    if (activeTasks[i].type == TASK_IDLE) {
      return i;
    }
  }
  return -1;
}

bool AsyncManager::isTaskCompleted(int taskId) {
  if (xSemaphoreTake(taskMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
      if (activeTasks[i].taskId == taskId) {
        bool completed = (activeTasks[i].status == STATUS_COMPLETED || 
                         activeTasks[i].status == STATUS_FAILED);
        xSemaphoreGive(taskMutex);
        return completed;
      }
    }
    xSemaphoreGive(taskMutex);
  }
  return false;
}

String AsyncManager::getTaskResult(int taskId) {
  if (xSemaphoreTake(taskMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
      if (activeTasks[i].taskId == taskId) {
        String result = activeTasks[i].result;
        xSemaphoreGive(taskMutex);
        return result;
      }
    }
    xSemaphoreGive(taskMutex);
  }
  return "";
}

TaskStatus AsyncManager::getTaskStatus(int taskId) {
  if (xSemaphoreTake(taskMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
      if (activeTasks[i].taskId == taskId) {
        TaskStatus status = activeTasks[i].status;
        xSemaphoreGive(taskMutex);
        return status;
      }
    }
    xSemaphoreGive(taskMutex);
  }
  return STATUS_FAILED;
}

bool AsyncManager::isSystemBusy() {
  return getActiveTaskCount() >= MAX_CONCURRENT_TASKS;
}

int AsyncManager::getActiveTaskCount() {
  int count = 0;
  if (xSemaphoreTake(taskMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
      if (activeTasks[i].type != TASK_IDLE) {
        count++;
      }
    }
    xSemaphoreGive(taskMutex);
  }
  return count;
}

void AsyncManager::cleanup() {
  // 清理已完成的任务
  if (xSemaphoreTake(taskMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
    for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
      if (activeTasks[i].status == STATUS_COMPLETED || 
          activeTasks[i].status == STATUS_FAILED) {
        activeTasks[i].type = TASK_IDLE;
        activeTasks[i].taskId = 0;
        activeTasks[i].result = "";
      }
    }
    xSemaphoreGive(taskMutex);
  }
  
  // 清理长时间未释放的内存
  if (xSemaphoreTake(memoryMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
    unsigned long currentTime = millis();
    for (int i = 0; i < MEMORY_POOL_SIZE; i++) {
      if (memoryPool[i].inUse && 
          (currentTime - memoryPool[i].allocTime) > 60000) { // 60秒超时
        Serial.printf("⚠️ 强制释放超时内存块 %d\n", i);
        memoryPool[i].inUse = false;
        memoryPool[i].allocTime = 0;
      }
    }
    xSemaphoreGive(memoryMutex);
  }
}

void AsyncManager::printStatus() {
  Serial.println("📊 异步管理器状态:");
  Serial.printf("   活跃任务: %d/%d\n", getActiveTaskCount(), MAX_CONCURRENT_TASKS);
  Serial.printf("   可用内存: %d KB\n", getAvailableMemory() / 1024);
  Serial.printf("   系统繁忙: %s\n", isSystemBusy() ? "是" : "否");
  
  if (xSemaphoreTake(taskMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    for (int i = 0; i < MAX_CONCURRENT_TASKS; i++) {
      if (activeTasks[i].type != TASK_IDLE) {
        Serial.printf("   任务 %d: 类型=%d, 状态=%d\n", 
                     activeTasks[i].taskId, activeTasks[i].type, activeTasks[i].status);
      }
    }
    xSemaphoreGive(taskMutex);
  }
}

// 任务管理器主任务
void AsyncManager::taskManagerTask(void* parameter) {
  AsyncManager* manager = (AsyncManager*)parameter;
  AsyncTask task;
  
  Serial.println("🎯 任务管理器启动");
  
  while (true) {
    // 从队列接收任务
    if (xQueueReceive(manager->taskQueue, &task, pdMS_TO_TICKS(100)) == pdTRUE) {
      // 查找空闲任务槽
      int slot = manager->findFreeTaskSlot();
      if (slot >= 0) {
        // 复制任务到活跃任务列表
        if (xSemaphoreTake(manager->taskMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
          manager->activeTasks[slot] = task;
          manager->activeTasks[slot].status = STATUS_RUNNING;
          xSemaphoreGive(manager->taskMutex);
          
          // 执行任务
          manager->executeTask(&manager->activeTasks[slot]);
        }
      } else {
        // 没有空闲槽，重新放回队列
        xQueueSendToBack(manager->taskQueue, &task, 0);
      }
    }
    
    // 定期清理
    static unsigned long lastCleanup = 0;
    if (millis() - lastCleanup > 30000) { // 30秒清理一次
      manager->cleanup();
      lastCleanup = millis();
    }
    
    vTaskDelay(pdMS_TO_TICKS(50)); // 50ms延时
  }
}

void AsyncManager::executeTask(AsyncTask* task) {
  TaskHandle_t taskHandle = NULL;
  switch (task->type) {
    case TASK_PHOTO:
      xTaskCreatePinnedToCore(photoTask, "PhotoTask", 4096, task, 1, &taskHandle, 0);
      break;
    case TASK_SPEECH:
      xTaskCreatePinnedToCore(speechTask, "SpeechTask", 8192, task, 1, &taskHandle, 0);
      break;
    case TASK_DOUBAO:
      xTaskCreatePinnedToCore(doubaoTask, "DoubaoTask", 12288, task, 1, &taskHandle, 1);
      break;
    default:
      task->status = STATUS_FAILED;
      task->result = "未知任务类型";
      break;
  }
}

// 拍照任务
void AsyncManager::photoTask(void* parameter) {
  AsyncTask* task = (AsyncTask*)parameter;
  
  Serial.printf("📷 执行拍照任务 ID=%d\n", task->taskId);
  
  bool success = camera_take_photo(task->filename);
  
  task->status = success ? STATUS_COMPLETED : STATUS_FAILED;
  task->result = success ? "拍照成功" : "拍照失败";
  
  Serial.printf("📷 拍照任务完成 ID=%d, 结果=%s\n", task->taskId, task->result.c_str());
  
  vTaskDelete(NULL);
}

// 语音识别任务
void AsyncManager::speechTask(void* parameter) {
  AsyncTask* task = (AsyncTask*)parameter;
  
  Serial.printf("🎤 执行语音识别任务 ID=%d\n", task->taskId);
  
  String result = speech_use();
  
  task->status = (result.length() > 0 && result != "识别失败") ? STATUS_COMPLETED : STATUS_FAILED;
  task->result = result;
  
  Serial.printf("🎤 语音识别任务完成 ID=%d\n", task->taskId);
  
  vTaskDelete(NULL);
}

// 豆包分析任务
void AsyncManager::doubaoTask(void* parameter) {
  AsyncTask* task = (AsyncTask*)parameter;
  
  Serial.printf("🤖 执行豆包分析任务 ID=%d\n", task->taskId);
  
  String result = doubao_analyze_image(task->filename, task->question);
  
  task->status = (result.length() > 0 && result != "分析失败") ? STATUS_COMPLETED : STATUS_FAILED;
  task->result = result;
  
  Serial.printf("🤖 豆包分析任务完成 ID=%d\n", task->taskId);
  
  vTaskDelete(NULL);
}

// 异步API函数实现
int async_take_photo(const char* filename) {
  return asyncManager.addTask(TASK_PHOTO, filename);
}

int async_speech_recognition() {
  return asyncManager.addTask(TASK_SPEECH);
}

int async_doubao_analysis(const char* imagePath, const String& question) {
  return asyncManager.addTask(TASK_DOUBAO, imagePath, question);
}

// 流式Base64编码到文件
bool stream_base64_encode_to_file(const char* imagePath, const char* outputPath) {
  File imageFile = SD.open(imagePath);
  if (!imageFile) {
    Serial.printf("❌ 无法打开图片文件: %s\n", imagePath);
    return false;
  }
  
  File outputFile = SD.open(outputPath, FILE_WRITE);
  if (!outputFile) {
    Serial.printf("❌ 无法创建输出文件: %s\n", outputPath);
    imageFile.close();
    return false;
  }
  
  // 使用内存池分配缓冲区
  uint8_t* buffer = asyncManager.allocateMemory(BASE64_BUFFER_SIZE);
  if (!buffer) {
    Serial.println("❌ 内存分配失败");
    imageFile.close();
    outputFile.close();
    return false;
  }
  
  const size_t CHUNK_SIZE = 3072; // 3KB块，Base64编码后为4KB
  size_t totalProcessed = 0;
  size_t fileSize = imageFile.size();
  
  while (imageFile.available()) {
    size_t bytesRead = imageFile.readBytes((char*)buffer, CHUNK_SIZE);
    if (bytesRead == 0) break;
    
    // 计算Base64编码长度
    size_t base64_len = 0;
    mbedtls_base64_encode(NULL, 0, &base64_len, buffer, bytesRead);
    
    // 使用剩余缓冲区空间进行编码
    unsigned char* base64_buffer = buffer + CHUNK_SIZE;
    size_t actual_len = 0;
    
    int ret = mbedtls_base64_encode(base64_buffer, BASE64_BUFFER_SIZE - CHUNK_SIZE, 
                                   &actual_len, buffer, bytesRead);
    if (ret == 0) {
      base64_buffer[actual_len] = '\0';
      outputFile.print((char*)base64_buffer);
      totalProcessed += bytesRead;
      
      // 显示进度
      if (totalProcessed % (50 * CHUNK_SIZE) == 0) {
        Serial.printf("编码进度: %.1f%%\n", (float)totalProcessed / fileSize * 100.0);
      }
    } else {
      Serial.printf("❌ Base64编码失败: %d\n", ret);
      break;
    }
  }
  
  asyncManager.freeMemory(buffer);
  imageFile.close();
  outputFile.close();
  
  Serial.printf("✅ 流式Base64编码完成: %s\n", outputPath);
  return true;
}

// 流式JSON构建到文件
bool stream_json_build_to_file(const char* imagePath, const String& question, const char* jsonPath) {
  // 使用现有的 create_json_to_sd_file 函数，它已经实现了流式处理
  return create_json_to_sd_file(imagePath, question, jsonPath);
}