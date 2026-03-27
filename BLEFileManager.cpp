#include "BLEFileManager.h"
#include "Globals.h"
#include <SPIFFS.h>
#include "Workout.h"
#include <BLE2902.h>

// Forward declarations
void updateWorkoutList();
void processBleCommand(String command);
bool validateWorkoutFile(const char* filename);

#define MAX_TRACKER_WORKOUTS 4

// Стандартный CRC32 (poly 0xEDB88320). BLE link-layer гарантирует
// целостность передачи; CRC32 используется для сравнения версий при синхронизации.
static uint32_t computeFileCrc32(const String& path) {
  File file = SPIFFS.open(path.c_str(), "r");
  if (!file) return 0;
  uint32_t crc = 0xFFFFFFFF;
  uint8_t buf[64];
  while (file.available()) {
    int n = file.read(buf, sizeof(buf));
    for (int i = 0; i < n; i++) {
      crc ^= buf[i];
      for (int j = 0; j < 8; j++) {
        crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
      }
    }
  }
  file.close();
  return ~crc;
}

#define SERVICE_UUID        "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define RX_CHARACTERISTIC_UUID "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define TX_CHARACTERISTIC_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

bool isBleActive = false;
bool isDeviceConnected = false;
bool soundMuted = false;
BLEServer *pServer = NULL;
BLEService *pService = NULL;
BLECharacteristic *pCharacteristic = NULL;
BLECharacteristic *pTxCharacteristic = NULL;

// Global variables for BLE file upload state
String uploadFilename = "";
String uploadData = "";
bool isUploading = false;

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      Serial.println("Device connected");
      isDeviceConnected = true;
      soundMuted = true;
    }

    void onDisconnect(BLEServer* pServer) {
      Serial.println("Device disconnected - resetting BLE state");
      isDeviceConnected = false;
      soundMuted = false;
      
      // Reset all BLE state variables to ensure clean reconnection
      uploadFilename = "";
      uploadData = "";
      isUploading = false;
      
      // Restart advertising for new connections
      if (pServer && isBleActive) {
        pServer->getAdvertising()->start();
        Serial.println("BLE advertising restarted after disconnect");
      }
    }
};

class MyCharacteristicCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String command = pCharacteristic->getValue().c_str();
      command.trim();
      
      Serial.print("BLE Command: ");
      Serial.println(command);
      
      // Process the BLE command
      processBleCommand(command);
    }
};


static int countWorkoutFiles() {
  int count = 0;
  File root = SPIFFS.open("/");
  File f = root.openNextFile();
  while (f) {
    if (String(f.name()).endsWith(".json")) count++;
    f = root.openNextFile();
  }
  return count;
}

void processBleCommand(String command) {
  if (command.startsWith("UPLOAD")) {
    if (isUploading) {
      pTxCharacteristic->setValue("FAIL:Already uploading a file");
      pTxCharacteristic->notify();
      return;
    }
    
    String filename = command.substring(7);
    filename.trim();
    
    // Automatically add .json extension if not present
    if (!filename.endsWith(".json")) {
      filename += ".json";
    }

    // Проверяем лимит: если файла с таким именем ещё нет — считаем как новый слот
    String fullPathCheck = "/" + filename;
    if (!SPIFFS.exists(fullPathCheck.c_str()) && countWorkoutFiles() >= MAX_TRACKER_WORKOUTS) {
      pTxCharacteristic->setValue("FAIL:Workout limit reached (max 4)");
      pTxCharacteristic->notify();
      return;
    }

    // Start upload process - set upload flag immediately to catch any incoming data
    uploadFilename = filename;
    uploadData = "";
    isUploading = true;
    
    pTxCharacteristic->setValue("READY");
    pTxCharacteristic->notify();
  }
  else if (isUploading || (uploadFilename != "" && command != "UPLOAD" && command != "END")) {
    // This is data for the current upload, or data that arrived right after UPLOAD command
    // but before isUploading was set (race condition handling)
    if (command == "END") {
      // Save the uploaded file
      String fullPath = "/" + uploadFilename;
      File file = SPIFFS.open(fullPath.c_str(), "w");
      if (!file) {
        pTxCharacteristic->setValue("FAIL:Cannot create file");
        pTxCharacteristic->notify();
        isUploading = false;
        uploadFilename = "";
        uploadData = "";
        return;
      }
      
      file.print(uploadData);
      file.close();
      
      // Debug: Print first 100 chars of saved content BEFORE clearing
      Serial.print("First 100 chars of saved file: ");
      Serial.println(uploadData.substring(0, 100));
      
      // Debug: Print the complete JSON to check for syntax issues
      Serial.println("Complete uploaded JSON:");
      Serial.println(uploadData);
      
      // Validate the workout file
      Serial.print("Saving file: ");
      Serial.println(uploadFilename);
      Serial.print("File size: ");
      Serial.println(uploadData.length());
      
      // Small delay to ensure file is fully written to SPIFFS
      delay(10);
      
      // Clear upload data to free memory immediately
      uploadData = "";
      
      // Check if file exists before validation
      if (!SPIFFS.exists(fullPath.c_str())) {
        Serial.println("ERROR: File doesn't exist after saving!");
        pTxCharacteristic->setValue("FAIL:File save failed");
        pTxCharacteristic->notify();
        isUploading = false;
        uploadFilename = "";
        return;
      }
      
      // Reuse the existing fullPath variable
      Serial.print("Validating file: ");
      Serial.println(fullPath);
      
      bool isValid = validateWorkoutFile(fullPath.c_str());
      
      if (isValid) {
        Serial.println("File validation successful");
        pTxCharacteristic->setValue("OK:UPLOADED " + uploadFilename);
        updateWorkoutList();
      } else {
        Serial.println("File validation failed");
        pTxCharacteristic->setValue("FAIL:Invalid workout file");
        SPIFFS.remove(fullPath.c_str());
      }
      pTxCharacteristic->notify();
      
      isUploading = false;
      uploadFilename = "";
    } else {
      // Append data to current upload
      uploadData += command;
      Serial.print("Received data chunk: ");
      Serial.println(command.length());
      Serial.print("Total data received: ");
      Serial.println(uploadData.length());
      
      pTxCharacteristic->setValue("ACK:" + String(uploadData.length()) + " bytes received");
      pTxCharacteristic->notify();
    }
  }
  else if (command.startsWith("DELETE")) {
    String filename = command.substring(7);
    filename.trim();
    
    // Automatically add .json extension if not present
    if (!filename.endsWith(".json")) {
      filename += ".json";
    }
    
    if (SPIFFS.exists("/" + filename)) {
      SPIFFS.remove("/" + filename);
      pTxCharacteristic->setValue("OK:DELETED " + filename);
      updateWorkoutList();
    } else {
      pTxCharacteristic->setValue("FAIL:File not found");
    }
    pTxCharacteristic->notify();
  }
  else if (command == "LIST") {
    String fileList = "";
    File root = SPIFFS.open("/");
    File file = root.openNextFile();
    
    while (file) {
      if (String(file.name()).endsWith(".json")) {
        fileList += String(file.name()) + " (" + String(file.size()) + " bytes)\n";
      }
      file = root.openNextFile();
    }
    
    if (fileList.length() == 0) {
      fileList = "No workout files found";
    }
    
    // Send file list in chunks if too long
    if (fileList.length() > 20) {
      pTxCharacteristic->setValue(fileList.substring(0, 20).c_str());
      pTxCharacteristic->notify();
      delay(100);
      pTxCharacteristic->setValue(fileList.substring(20).c_str());
    } else {
      pTxCharacteristic->setValue(fileList.c_str());
    }
    pTxCharacteristic->notify();
  }
  else if (command.startsWith("DOWNLOAD")) {
    String filename = command.substring(9);
    filename.trim();

    // Add .json only if no extension present (preserve .txt for log files)
    if (!filename.endsWith(".json") && !filename.endsWith(".txt")) {
      filename += ".json";
    }
    
    if (SPIFFS.exists("/" + filename)) {
      File file = SPIFFS.open("/" + filename, "r");
      if (file) {
        String fileContent = file.readString();
        file.close();
        
        // Send file content in reasonable chunks
        int chunkSize = 100;
        for (int i = 0; i < fileContent.length(); i += chunkSize) {
          String chunk = fileContent.substring(i, i + chunkSize);
          pTxCharacteristic->setValue(chunk.c_str());
          pTxCharacteristic->notify();
          delay(50); // Small delay between chunks
        }
        pTxCharacteristic->setValue("END");
        pTxCharacteristic->notify();
      } else {
        pTxCharacteristic->setValue("FAIL:Cannot read file");
        pTxCharacteristic->notify();
      }
    } else {
      pTxCharacteristic->setValue("FAIL:File not found");
      pTxCharacteristic->notify();
    }
  }
  else if (command == "LIST_DETAIL") {
    // Возвращает: "filename.json:size:crc32hex\n" для каждой тренировки + "END"
    String result = "";
    File root = SPIFFS.open("/");
    File file = root.openNextFile();
    while (file) {
      String fname = String(file.name());
      if (fname.endsWith(".json")) {
        if (fname.startsWith("/")) fname = fname.substring(1);
        uint32_t crc = computeFileCrc32("/" + fname);
        char line[80];
        snprintf(line, sizeof(line), "%s:%d:%08x\n", fname.c_str(), (int)file.size(), crc);
        result += line;
      }
      file = root.openNextFile();
    }
    for (int i = 0; i < (int)result.length(); i += 100) {
      pTxCharacteristic->setValue(result.substring(i, i + 100).c_str());
      pTxCharacteristic->notify();
      delay(50);
    }
    pTxCharacteristic->setValue("END");
    pTxCharacteristic->notify();
  }
  else if (command.startsWith("CHECKSUM")) {
    String filename = command.substring(9);
    filename.trim();
    if (!filename.endsWith(".json") && !filename.endsWith(".txt")) {
      filename += ".json";
    }
    String path = "/" + filename;
    if (SPIFFS.exists(path.c_str())) {
      uint32_t crc = computeFileCrc32(path);
      char resp[32];
      snprintf(resp, sizeof(resp), "CRC32:%08x", crc);
      pTxCharacteristic->setValue(resp);
    } else {
      pTxCharacteristic->setValue("FAIL:File not found");
    }
    pTxCharacteristic->notify();
  }
  else if (command.startsWith("MUTE")) {
    String val = command.substring(5);
    val.trim();
    soundMuted = (val == "1");
    pTxCharacteristic->setValue(soundMuted ? "OK:MUTED" : "OK:UNMUTED");
    pTxCharacteristic->notify();
  }
  else if (command == "LIST_LOGS") {
    String fileList = "";
    File root = SPIFFS.open("/");
    File file = root.openNextFile();
    while (file) {
      if (String(file.name()).endsWith(".txt")) {
        fileList += String(file.name()) + " (" + String(file.size()) + " bytes)\n";
      }
      file = root.openNextFile();
    }
    if (fileList.length() == 0) fileList = "No log files found";
    for (int i = 0; i < (int)fileList.length(); i += 100) {
      pTxCharacteristic->setValue(fileList.substring(i, i + 100).c_str());
      pTxCharacteristic->notify();
      delay(50);
    }
  }
  else if (command == "CLEAR_LOGS") {
    int deletedCount = 0;
    File root = SPIFFS.open("/");
    File file = root.openNextFile();
    while (file) {
      String fname = String(file.name());
      file = root.openNextFile();
      if (fname.endsWith(".txt")) {
        SPIFFS.remove("/" + fname);
        deletedCount++;
      }
    }
    pTxCharacteristic->setValue(("OK:DELETED " + String(deletedCount) + " logs").c_str());
    pTxCharacteristic->notify();
  }
  else if (command == "HELP") {
    pTxCharacteristic->setValue("UPLOAD,DELETE,LIST,LIST_DETAIL,CHECKSUM,LIST_LOGS,CLEAR_LOGS,DOWNLOAD,MUTE 0/1,HELP");
    pTxCharacteristic->notify();
  }
  else {
    pTxCharacteristic->setValue("FAIL:Unknown command. Use HELP for commands list");
    pTxCharacteristic->notify();
  }
}

void sendBleEvent(const char* json) {
  if (isDeviceConnected && pTxCharacteristic) {
    pTxCharacteristic->setValue((uint8_t*)json, strlen(json));
    pTxCharacteristic->notify();
  }
}

void setupBle() {
  if (!isBleActive) {
    Serial.println("Starting BLE initialization...");
    
    try {
      BLEDevice::init("M5 Gym Tracker");
      Serial.println("BLE device initialized");
      
      pServer = BLEDevice::createServer();
      pServer->setCallbacks(new MyServerCallbacks());
      Serial.println("BLE server created");
      
      pService = pServer->createService(SERVICE_UUID);
      Serial.println("BLE service created");
      
      // Create RX characteristic (for receiving data)
      pCharacteristic = pService->createCharacteristic(
                        RX_CHARACTERISTIC_UUID,
                        BLECharacteristic::PROPERTY_WRITE
                      );
      
      pCharacteristic->setCallbacks(new MyCharacteristicCallbacks());
      Serial.println("RX characteristic created");
      
      // Create TX characteristic (for sending data)
      pTxCharacteristic = pService->createCharacteristic(
                        TX_CHARACTERISTIC_UUID,
                        BLECharacteristic::PROPERTY_NOTIFY
                      );
      
      // Add CCCD descriptor for notifications
      pTxCharacteristic->addDescriptor(new BLE2902());
      Serial.println("TX characteristic created");
      
      pService->start();
      Serial.println("Service started");
      
      BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
      pAdvertising->addServiceUUID(SERVICE_UUID);
      pAdvertising->setScanResponse(true);
      pAdvertising->setMinPreferred(0x06);
      pAdvertising->setMinPreferred(0x12);
      
      BLEDevice::startAdvertising();
      Serial.println("Advertising started");
      
      isBleActive = true;
      Serial.println("BLE started successfully with UART service");
      
    } catch (...) {
      Serial.println("BLE initialization failed with exception");
      isBleActive = false;
    }
  }
}

void toggleBle() {
  if (isBleActive) {
    Serial.println("Stopping BLE...");
    
    // First stop advertising
    if (pServer) {
      pServer->getAdvertising()->stop();
      Serial.println("Advertising stopped");
      delay(100);
      
      // Remove service
      pServer->removeService(pService);
      Serial.println("Service removed");
      delay(100);
    }
    
    // Clear characteristics
    pTxCharacteristic = NULL;
    pCharacteristic = NULL;
    pService = NULL;
    
    // Soft deinit - preserve BLE stack for restart
    BLEDevice::deinit(false);
    delay(200);
    
    isBleActive = false;
    pServer = NULL;
    
    // Complete BLE state reset - return to initial state
    uploadFilename = "";
    uploadData = "";
    isUploading = false;
    isDeviceConnected = false;
    
    // Reset all BLE pointers to ensure clean state
    pTxCharacteristic = NULL;
    pCharacteristic = NULL;
    pService = NULL;
    
    Serial.println("BLE completely reset to initial state");
  } else {
    Serial.println("Starting BLE...");
    
    // Full clean restart
    if (pServer) {
      delete pServer;
      pServer = NULL;
    }
    
    // Complete deinit and delay for cleanup
    BLEDevice::deinit(true);
    delay(500);
    
    // Fresh setup
    setupBle();
    Serial.println("BLE started successfully");
  }
}

void handleUartCommand() {
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    
    if (command.startsWith("UPLOAD_START")) {
      String filename = command.substring(13);
      filename.trim();
      
      // Automatically add .json extension if not present
      if (!filename.endsWith(".json")) {
        filename += ".json";
      }
      
      // Start upload process
      uploadFilename = filename;
      uploadData = "";
      isUploading = true;
      
      Serial.println("READY");
    }
    else if (isUploading && command == "UPLOAD_END") {
      // Save the uploaded file
      String fullPath = "/" + uploadFilename;
      File file = SPIFFS.open(fullPath.c_str(), "w");
      if (!file) {
        Serial.println("FAIL: Cannot create file");
        isUploading = false;
        uploadFilename = "";
        uploadData = "";
        return;
      }
      
      file.print(uploadData);
      file.close();
      
      // Validate the workout file
      bool isValid = validateWorkoutFile(fullPath.c_str());
      
      if (isValid) {
        Serial.println("OK: UPLOADED " + uploadFilename);
        updateWorkoutList();
      } else {
        Serial.println("FAIL: Invalid workout file");
        SPIFFS.remove(fullPath.c_str());
      }
      
      isUploading = false;
      uploadFilename = "";
      uploadData = "";
    }
    else if (isUploading) {
      // Append data to current upload
      uploadData += command;
      Serial.println("ACK: " + String(uploadData.length()) + " bytes received");
    }
    else if (command.startsWith("UPLOAD")) {
      // Legacy UPLOAD command (single line)
      String filename = command.substring(7);
      filename.trim();
      
      // Ждем данные JSON
      String jsonData = Serial.readStringUntil('\n');
      jsonData.trim();
      
      // Сохраняем файл
      File file = SPIFFS.open("/" + filename, "w");
      if (!file) {
        Serial.println("FAIL: Can't create file");
        return;
      }
      
      file.print(jsonData);
      file.close();
      
      // Валидация
      if (validateWorkoutFile(("/" + filename).c_str())) {
        Serial.println("OK");
        updateWorkoutList();
      } else {
        Serial.println("FAIL: Invalid workout file");
        SPIFFS.remove("/" + filename);
      }
    }
    else if (command.startsWith("DELETE")) {
      String filename = command.substring(7);
      filename.trim();
      
      // Automatically add .json extension if not present
      if (!filename.endsWith(".json")) {
        filename += ".json";
      }
      
      if (SPIFFS.exists("/" + filename)) {
        SPIFFS.remove("/" + filename);
        Serial.println("OK: DELETED " + filename);
        updateWorkoutList();
      } else {
        Serial.println("FAIL: File not found");
      }
    }
    else if (command == "LIST") {
      File root = SPIFFS.open("/");
      File file = root.openNextFile();
      
      while (file) {
        if (String(file.name()).endsWith(".json")) {
          Serial.println(String(file.name()) + " (" + String(file.size()) + " bytes)");
        }
        file = root.openNextFile();
      }
    }
    else if (command.startsWith("DOWNLOAD")) {
      String filename = command.substring(9);
      filename.trim();
      
      // Automatically add .json extension if not present for workout files
      // For log files, keep .txt extension
      if (!filename.endsWith(".json") && !filename.endsWith(".txt")) {
        filename += ".json";
      }
      
      if (SPIFFS.exists("/" + filename)) {
        File file = SPIFFS.open("/" + filename, "r");
        if (file) {
          String fileContent = file.readString();
          file.close();
          
          // Send file content in reasonable chunks
          int chunkSize = 100;
          for (int i = 0; i < fileContent.length(); i += chunkSize) {
            String chunk = fileContent.substring(i, i + chunkSize);
            Serial.println(chunk);
            delay(10); // Small delay between chunks
          }
          Serial.println("END");
        } else {
          Serial.println("FAIL: Cannot read file");
        }
      } else {
        Serial.println("FAIL: File not found");
      }
    }
    else if (command == "LIST_LOGS") {
      String fileList = "";
      File root = SPIFFS.open("/");
      File file = root.openNextFile();
      
      while (file) {
        if (String(file.name()).endsWith(".txt")) {
          fileList += String(file.name()) + " (" + String(file.size()) + " bytes)\n";
        }
        file = root.openNextFile();
      }
      
      if (fileList.length() == 0) {
        fileList = "No log files found";
      }
      
      Serial.println(fileList);
    }
    else if (command == "CLEAR_LOGS") {
      int deletedCount = 0;
      File root = SPIFFS.open("/");
      File file = root.openNextFile();
      
      while (file) {
        if (String(file.name()).endsWith(".txt")) {
          String filename = String(file.name());
          SPIFFS.remove("/" + filename);
          deletedCount++;
          Serial.println("Deleted: " + filename);
        }
        file = root.openNextFile();
      }
      
      Serial.println("OK: Deleted " + String(deletedCount) + " log files");
    }
    else if (command == "SPIFFS_INFO") {
      // Get SPIFFS information
      size_t totalBytes = SPIFFS.totalBytes();
      size_t usedBytes = SPIFFS.usedBytes();
      size_t freeBytes = totalBytes - usedBytes;
      
      Serial.println("=== SPIFFS Information ===");
      Serial.println("Total: " + String(totalBytes) + " bytes");
      Serial.println("Used: " + String(usedBytes) + " bytes");
      Serial.println("Free: " + String(freeBytes) + " bytes");
      Serial.println("Usage: " + String((usedBytes * 100) / totalBytes) + "%");
    }
    else if (command == "HELP") {
      Serial.println("Available commands:");
      Serial.println("UPLOAD_START filename - Start file upload (multi-line)");
      Serial.println("UPLOAD_END - Finish file upload");
      Serial.println("UPLOAD filename - Legacy single-line upload");
      Serial.println("DELETE filename - Delete workout file");
      Serial.println("LIST - List all workout files");
      Serial.println("LIST_LOGS - List all log files");
      Serial.println("CLEAR_LOGS - Delete all log files");
      Serial.println("DOWNLOAD filename - Download workout or log file");
      Serial.println("SPIFFS_INFO - Show SPIFFS storage information");
      Serial.println("HELP - Show this help");
    }
    else {
      Serial.println("FAIL: Unknown command. Use HELP for commands list");
    }
  }
}