#include "AdvancedImu.h"
#include "Globals.h"
#include "SoundManager.h"

// ========== Конфигурация ==========
const float g = 9.81f;
const float sampleHz = 200.0f;
const float dt = 1.0f / sampleHz;

AdvancedImu advancedImu;
extern float currentAcceleration; // Глобальная переменная для отображения ускорения

// ========== Реализация AdvancedImu ==========

AdvancedImu::AdvancedImu() : lastMicros(0), setStartTime(0), onRepComplete(nullptr) {}

void AdvancedImu::begin() {
  // IMU уже инициализирован в основном коде, используем настройки по умолчанию
  lastMicros = micros();
}

void AdvancedImu::startNewSet(const String& exerciseName, int setNumber) {
  csvBuffer = "repIndex,point,time,pos\n";
  repCount = 0;
  setStartTime = millis();
  ready = true; // Enable repetition detection when set starts
  isLogging = true; // Start logging
  
  // Store exercise name and set number for filename
  currentExerciseName = exerciseName;
  currentSetNumber = setNumber;
  
  // Initialize log buffer with exercise info, set number and timestamp
  logBuffer = "=== Exercise: " + exerciseName + " - Set: " + String(setNumber) + " - " + String(millis()) + " ===\n";
  logBuffer += "Timestamp,Acceleration,Event\n";
  
  // Reset acceleration-based detection state
  // Reset acceleration buffers
  for (int i = 0; i < 20; i++) accelBuffer[i] = 0;
  accelBufferIndex = 0;
  lastAccelUpdate = 0;
  for (int i = 0; i < 5; i++) accelAvgBuffer[i] = 0;
  accelAvgBufferIndex = 0;
  lastAvgUpdate = 0;
  
  // Reset calibration for new set
  setStartCalibTime = millis(); // Start timing for 1-second delay
  calibrationDone = false;
  accelBias = 0;
  consecutiveUp = 0;
  consecutiveDown = 0;
  wasMovingUp = false;
  wasMovingDown = false;
  repInProgress = false;
  
  Serial.println("New set started - 1-second delay before calibration");
}

void AdvancedImu::endSet() {
  csvBuffer = "";
  
  // Save log file to SPIFFS
  if (logBuffer.length() > 0) {
    // Create filename with exercise name, set number and timestamp
    String safeExerciseName = currentExerciseName;
    safeExerciseName.replace(" ", "_");
    safeExerciseName.replace("/", "_");
    // Упрощаем имя файла для избежания проблем с длинными именами
    String logFilename = "/log_" + String(millis()) + ".txt";
    File logFile = SPIFFS.open(logFilename, "w");
    if (logFile) {
      logFile.print(logBuffer);
      logFile.close();
      Serial.println("Exercise log saved: " + logFilename);
    } else {
      Serial.println("Failed to save exercise log");
    }
    logBuffer = "";
  }
  
  isLogging = false; // Stop logging
  Serial.println("Set ended");
}

void AdvancedImu::update() {
  // Поддерживаем частоту 200 Гц
  while (micros() - lastMicros < (unsigned long)(dt * 1e6)) {}
  lastMicros += (unsigned long)(dt * 1e6);

  // ==== Считываем IMU ====
  float axRaw, ayRaw, azRaw;
  M5.Imu.getAccel(&axRaw, &ayRaw, &azRaw);   // <-- данные в g
  
  // Сохраняем сырые данные в структуру state
  state.ax = axRaw;
  state.ay = ayRaw;
  state.az = azRaw;
  
  // ==== Детекция повторений по векторной сумме ускорений ====
  if (ready) {
    // Вычисляем векторную сумму ускорений (в м/с²)
    float vectorAccel = sqrt(state.ax * state.ax + state.ay * state.ay + state.az * state.az) * g;
    
    // Сохраняем векторную сумму в буфер
    accelBuffer[accelBufferIndex] = vectorAccel;
    accelBufferIndex = (accelBufferIndex + 1) % 20;
    
    // Усредняем ускорение за 0.1 секунды
    float avgAccel = 0;
    for (int i = 0; i < 20; i++) {
      avgAccel += accelBuffer[i];
    }
    avgAccel /= 20.0f;
    
    // Обновляем буфер усреднения каждые 0.1 секунды
    if (millis() - lastAccelUpdate >= 100) {
      accelAvgBuffer[accelAvgBufferIndex] = avgAccel;
      accelAvgBufferIndex = (accelAvgBufferIndex + 1) % 5;
      lastAccelUpdate = millis();
      
      // Логируем ускорение каждые 0.1 секунды если включено логирование
      if (isLogging) {
        // Применяем калибровку к выводу
        float calibratedOutput = avgAccel;
        if (calibrationDone) {
          calibratedOutput = avgAccel - accelBias;
        }
        
        // Log to serial and file
        String logLine = String(millis()) + "," + String(calibratedOutput, 3) + ",ACCEL\n";
        Serial.printf("[%lu] Vector acceleration: %.3f m/s²\n", millis(), calibratedOutput);
        logBuffer += logLine;
      }
    }
    
    // ==== Калибровка ускорения (1 секунда задержки + 2 секунды сбора данных) ====
    if (!calibrationDone) {
      unsigned long elapsed = millis() - setStartCalibTime;
      
      // 1-секундная задержка после нажатия кнопки
      if (elapsed < 1000) {
        static bool delayMessageShown = false;
        if (!delayMessageShown) {
          Serial.println("Calibration delay: 1 second...");
          delayMessageShown = true;
        }
        return; // Пропускаем детекцию во время задержки
      }
      
      // 2-секундный сбор данных для калибровки
      static int calibSampleCount = 0;
      if (elapsed < 3000) {
        static bool calibMessageShown = false;
        if (!calibMessageShown) {
          Serial.println("Collecting calibration data for 2 seconds...");
          calibMessageShown = true;
        }
        accelBias += avgAccel;
        calibSampleCount++;
        if (isLogging) {
          Serial.printf("Calibration sample %d: %.3f m/s²\n", calibSampleCount, avgAccel);
        }
        return; // Пропускаем детекцию во время калибровки
      } else {
        // Завершаем калибровку
        if (calibSampleCount > 0) {
          accelBias /= calibSampleCount; // Правильное среднее арифметическое
        }
        calibrationDone = true;
        if (isLogging) {
          Serial.printf("Acceleration calibration done. Bias: %.1f m/s² (from %d samples)\n", accelBias, calibSampleCount);
          Serial.println("Repetition detection now active!");
          
          // Выводим откалиброванное ускорение для проверки
          Serial.printf("Calibrated acceleration should be near 0: %.1f m/s²\n", avgAccel - accelBias);
        }
        
        // Сбрасываем счетчик для следующей калибровки
        calibSampleCount = 0;
      }
    }
    
    // Применяем калибровку
    float calibratedAccel = avgAccel - accelBias;
    
    // Сохраняем текущее ускорение для отображения
    currentAcceleration = calibratedAccel;
    
    // ==== Детекция повторений по изменению направления ускорения ====
    // Порог для детекции ускорения (м/с²)
    const float ACCEL_THRESHOLD = 0.3f;
    
    // Детекция ускорения вверх
    if (calibratedAccel > ACCEL_THRESHOLD) {
      consecutiveUp++;
      consecutiveDown = 0;
    } 
    // Детекция ускорения вниз
    else if (calibratedAccel < -ACCEL_THRESHOLD) {
      consecutiveDown++;
      consecutiveUp = 0;
    } 
    // Нет значительного ускорения
    else {
      consecutiveUp = 0;
      consecutiveDown = 0;
    }
    
    // Начало повторения: 2 последовательных ускорения вверх
    if (!repInProgress && consecutiveUp >= 2) {
      repInProgress = true;
      wasMovingUp = true;
      if (isLogging) {
        String logLine = String(millis()) + ",0,REP_START\n";
        Serial.printf("[%lu] Repetition started - upward acceleration detected\n", millis());
        logBuffer += logLine;
      }
    }
    
    // Смена направления: ускорение вниз после движения вверх
    if (repInProgress && wasMovingUp && consecutiveDown >= 2) {
      wasMovingUp = false;
      wasMovingDown = true;
      if (isLogging) {
        String logLine = String(millis()) + ",0,DIRECTION_CHANGE\n";
        Serial.printf("[%lu] Direction changed - downward acceleration\n", millis());
        logBuffer += logLine;
      }
    }
    
    // Завершение повторения: ускорение вверх после движения вниз
    if (repInProgress && wasMovingDown && consecutiveUp >= 2) {
      repInProgress = false;
      wasMovingDown = false;
      repCount++;
      playRepCompleteSound();
      if (isLogging) {
        String logLine = String(millis()) + ",0,REP_COMPLETE_" + String(repCount) + "\n";
        Serial.printf("[%lu] Repetition %d completed!\n", millis(), repCount);
        logBuffer += logLine;
      }
      
      // Вызываем колбэк для обновления интерфейса
      if (onRepComplete) {
        onRepComplete(repCount);
      }
      
      // Сбрасываем счетчики для следующего повторения
      consecutiveUp = 0;
      consecutiveDown = 0;
    }
  }
}

void AdvancedImu::startCalibration() {
  calibrated = true; // Skip the first calibration, we'll use the second one
  ready = false;
  csvBuffer = "";
  // Reset all motion tracking state
  state.vx = state.vy = state.vz = 0;
  state.px = state.py = state.pz = 0;
  rawFill = 0;
  bufFill = 0;
  Serial.println("Initial calibration skipped, will use set-specific calibration");
}