#include "Globals.h"
#include "Workout.h"
#include "DisplayManager.h"
#include "BLEFileManager.h"
#include "SoundManager.h"
#include "AdvancedImu.h"
#include <M5Unified.h>
#include <SPIFFS.h>

// Определение глобальных переменных
AppState currentState = STATE_MAIN_MENU;
int currentMenuIndex = 0;
std::vector<String> workoutFiles;
Workout currentWorkout;
int currentExerciseIndex = 0;
int currentSet = 1;
int currentRep = 0;
unsigned long restStartTime = 0;
int restDuration = 0;
unsigned long lastActivityTime = 0;
extern bool isBleActive;
extern bool isDeviceConnected;
bool isExercisePaused = false;
int prevMenuSize = 0; // Track previous menu size for pointer adjustment
unsigned long repStartTime = 0; // For timed exercises - HOLD phase
bool isRepActive = false; // For timed exercises
unsigned long relaxStartTime = 0; // For timed exercises - RELAX phase
float currentAcceleration = 0.0f; // Текущее ускорение с поправкой (м/с²)

// Forward declarations
void handleExercisePaused();
void handleCalibration();

void updateWorkoutList() {
  workoutFiles.clear();
  File root = SPIFFS.open("/");
  File file = root.openNextFile();
  while (file) {
    String fileName = String(file.name());
    if (fileName.endsWith(".json")) {
      // Extract just the filename from the full path
      int lastSlash = fileName.lastIndexOf('/');
      String displayName = fileName;
      if (lastSlash != -1) {
        displayName = fileName.substring(lastSlash + 1);
      }
      
      // Debug: print what we're storing
      Serial.print("Storing file: ");
      Serial.println(displayName);
      workoutFiles.push_back(displayName);
    }
    file = root.openNextFile();
  }
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);
  
  // Инициализация компонентов
  // NOTE: Upload data files to SPIFFS using Arduino IDE's "ESP32 Sketch Data Upload" tool
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS initialization failed!");
    Serial.println("Make sure to upload data files using 'ESP32 Sketch Data Upload'");
    while (1);
  }
  
  initDisplay();
  initSound();
  updateWorkoutList();
  prevMenuSize = workoutFiles.size(); // Initialize menu size tracking
  
  // Start BLE with error handling
  Serial.println("Initializing BLE...");
  setupBle();
  if (isBleActive) {
    Serial.println("BLE initialized successfully");
  } else {
    Serial.println("BLE initialization failed, but continuing without BLE");
  }
  
  // Инициализация IMU
  if (!M5.Imu.begin()) {
    Serial.println("IMU initialization failed!");
  }
  
  // Инициализация расширенного IMU модуля
  advancedImu.begin();
  advancedImu.onRepComplete = [](int repCount) {
    currentRep = repCount;
    playRepCompleteSound();
    lastActivityTime = millis();
    char evt[64];
    snprintf(evt, sizeof(evt), "{\"e\":\"rep\",\"n\":%d,\"set\":%d}", repCount, currentSet);
    sendBleEvent(evt);
  };
}

void loop() {
  M5.update();
  
  // Обновление статуса батареи
  updateBatteryStatus();
  
  // Always handle UART commands
  handleUartCommand();
  
  // Управление детекцией повторений - только в активном состоянии упражнения
  static AppState prevState = STATE_MAIN_MENU;
  if (currentState != prevState) {
    if (currentState == STATE_EXERCISE_ACTIVE) {
      // Детекция включена только в активном состоянии упражнения
      advancedImu.setReady(true);
    } else {
      // Во всех остальных состояниях детекция отключена
      advancedImu.setReady(false);
    }
    prevState = currentState;
  }
  
  // Основная логика состояний
  switch (currentState) {
    case STATE_MAIN_MENU:
      handleMainMenu();
      break;
      
      
    case STATE_WORKOUT_SELECTED:
      handleWorkoutSelected();
      break;
      
    case STATE_EXERCISE_READY:
      handleExerciseReady();
      break;
      
    case STATE_EXERCISE_ACTIVE:
      handleExerciseActive();
      break;
      
    case STATE_EXERCISE_PAUSED:
      handleExercisePaused();
      break;
      
    case STATE_REST:
      handleRest();
      break;
      
    case STATE_CALIBRATION:
      handleCalibration();
      break;
  }
  
  // Обновление расширенного IMU
  advancedImu.update();
  
  // Отрисовка интерфейса
  drawUI();
  
  delay(50);
}

// Обработчики состояний
void handleMainMenu() {
  if (M5.BtnA.wasPressed()) {
    if (currentMenuIndex >= 0 && currentMenuIndex < workoutFiles.size()) {
      String filename = workoutFiles[currentMenuIndex];
      String fullPath = "/" + filename;
      
      // Check if file exists before trying to load it
      if (SPIFFS.exists(fullPath.c_str())) {
        currentWorkout = loadWorkoutFromFile(fullPath.c_str());
        if (currentWorkout.exercises.size() > 0) {
          currentExerciseIndex = 0;
          currentSet = 1;
          currentRep = 0;
          currentState = STATE_WORKOUT_SELECTED;
        }
      } else {
        Serial.println("Workout file not found: " + fullPath);
      }
    }
  }
  
  if (M5.BtnB.wasPressed()) {
    // Adjust menu index if menu size changed
    if (workoutFiles.size() != prevMenuSize) {
      currentMenuIndex = 0;
      prevMenuSize = workoutFiles.size();
    }
    currentMenuIndex = (currentMenuIndex + 1) % workoutFiles.size();
  }
}


void handleWorkoutSelected() {
  drawWorkoutPreview();
  if (M5.BtnA.wasPressed()) {
    currentState = STATE_EXERCISE_READY;
  }
  if (M5.BtnB.wasPressed()) {
    currentState = STATE_MAIN_MENU;
  }
}

void handleExerciseReady() {
  drawExerciseReady();
  
  Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
  
  // Кнопка A - начать упражнение
  if (M5.BtnA.wasPressed()) {
    if (currentEx.type == "imu") {
      // Запускаем детекцию повторений с set-specific калибровкой
      advancedImu.startNewSet(currentEx.name, currentSet); // Передаем название упражнения и номер сета
      currentState = STATE_EXERCISE_ACTIVE;
      lastActivityTime = millis();
    } else {
      // Для не-IMU упражнений просто переходим в активное состояние
      currentState = STATE_EXERCISE_ACTIVE;
      lastActivityTime = millis();

      // Для timed упражнений начинаем с фазы HOLD
      if (currentEx.type == "timed") {
        isRepActive = true; // Начинаем с фазы HOLD
        repStartTime = millis();
        playTimedStartSound(); // Сигнал начала удержания
      } else {
        isRepActive = false; // Reset rep state for other exercises
        relaxStartTime = 0; // Reset relax timer
      }
    }
    char evt[96];
    snprintf(evt, sizeof(evt), "{\"e\":\"ex_start\",\"ex\":\"%s\",\"set\":%d,\"sets\":%d}",
             currentEx.name.c_str(), currentSet, currentEx.sets);
    sendBleEvent(evt);
  }
  
  // Кнопка B - пропустить упражнение
  if (M5.BtnB.wasPressed()) {
    skipExercise();
  }
}

void handleExerciseActive() {
  Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
  
  // Кнопка A - пауза (короткое нажатие)
  if (M5.BtnA.wasPressed()) {
    isExercisePaused = true;
    currentState = STATE_EXERCISE_PAUSED;
    playPauseSound();
    sendBleEvent("{\"e\":\"paused\"}");
    return;
  }
  
  // Кнопка B - пропустить упражнение (долгое нажатие 2 секунды)
  if (M5.BtnB.pressedFor(2000)) {
    skipExercise();
    return;
  }
  
  if (currentEx.type == "imu") {
    // Для AdvancedImu обработка происходит автоматически в главном цикле
    // Проверка на завершение подхода
    if (currentRep >= currentEx.reps.toInt() ||
        (currentEx.reps == "MAX" && (millis() - lastActivityTime) > currentEx.inactivityTimeoutMs)) {
      playSetCompleteSound();
      advancedImu.endSet(); // Сохраняем CSV данные
      advancedImu.stopDetection(); // Останавливаем детекцию

      int completedSet = currentSet;
      int completedReps = currentRep;
      currentRep = 0;
      currentSet++;

      if (currentSet > currentEx.sets) {
        currentSet = 1;
        currentExerciseIndex++;
        if (currentExerciseIndex >= currentWorkout.exercises.size()) {
          char evt[96];
          snprintf(evt, sizeof(evt), "{\"e\":\"set_done\",\"set\":%d,\"reps\":%d,\"rest\":0}", completedSet, completedReps);
          sendBleEvent(evt);
          delay(30);
          sendBleEvent("{\"e\":\"workout_done\"}");
          currentState = STATE_MAIN_MENU;
          return;
        }
      }

      char evt[96];
      snprintf(evt, sizeof(evt), "{\"e\":\"set_done\",\"set\":%d,\"reps\":%d,\"rest\":%d}",
               completedSet, completedReps, currentEx.restAfterSetSec);
      sendBleEvent(evt);
      restDuration = currentEx.restAfterSetSec;
      restStartTime = millis();
      currentState = STATE_REST;
    }
  } else if (currentEx.type == "cardio") {
    // Логика для кардио упражнений
    unsigned long elapsed = (millis() - lastActivityTime) / 1000;
    if (elapsed >= currentEx.durationSec) {
      playSetCompleteSound();

      int completedSet = currentSet;
      currentSet++;

      if (currentSet > currentEx.sets) {
        currentSet = 1;
        currentExerciseIndex++;
        if (currentExerciseIndex >= currentWorkout.exercises.size()) {
          char evt[64];
          snprintf(evt, sizeof(evt), "{\"e\":\"set_done\",\"set\":%d,\"reps\":0,\"rest\":0}", completedSet);
          sendBleEvent(evt);
          delay(30);
          sendBleEvent("{\"e\":\"workout_done\"}");
          currentState = STATE_MAIN_MENU;
          return;
        }
      }

      char evt[96];
      snprintf(evt, sizeof(evt), "{\"e\":\"set_done\",\"set\":%d,\"reps\":0,\"rest\":%d}",
               completedSet, currentEx.restAfterSetSec);
      sendBleEvent(evt);
      restDuration = currentEx.restAfterSetSec;
      restStartTime = millis();
      currentState = STATE_REST;
    }
  } else if (currentEx.type == "timed") {
    // Логика для таймерных упражнений - автоматическое переключение между HOLD и RELAX
    if (isRepActive) {
      // Фаза HOLD - удержание
      unsigned long elapsedRep = (millis() - repStartTime) / 1000;
      unsigned long remainingRep = (currentEx.repDurationSec > elapsedRep) ? currentEx.repDurationSec - elapsedRep : 0;
      
      if (remainingRep == 0) {
        // Завершение фазы HOLD, начало фазы RELAX
        isRepActive = false;
        relaxStartTime = millis();
        playRepCompleteSound(); // Короткий сигнал завершения удержания
        lastActivityTime = millis();
      }
    } else {
      // Фаза RELAX - отдых между повторениями
      unsigned long elapsedRest = (millis() - relaxStartTime) / 1000;
      unsigned long remainingRest = (currentEx.restAfterRepSec > elapsedRest) ? currentEx.restAfterRepSec - elapsedRest : 0;
      
      if (remainingRest == 0) {
        // Завершение отдыха, увеличение счётчика повторений
        currentRep++;
        
        // Проверка на завершение подхода
        if (currentRep >= currentEx.reps.toInt()) {
          playSetCompleteSound();

          int completedSet = currentSet;
          int completedReps = currentRep;
          currentRep = 0;
          currentSet++;

          if (currentSet > currentEx.sets) {
            currentSet = 1;
            currentExerciseIndex++;
            if (currentExerciseIndex >= currentWorkout.exercises.size()) {
              char evt[96];
              snprintf(evt, sizeof(evt), "{\"e\":\"set_done\",\"set\":%d,\"reps\":%d,\"rest\":0}", completedSet, completedReps);
              sendBleEvent(evt);
              delay(30);
              sendBleEvent("{\"e\":\"workout_done\"}");
              currentState = STATE_MAIN_MENU;
              return;
            }
          }

          char evt[96];
          snprintf(evt, sizeof(evt), "{\"e\":\"set_done\",\"set\":%d,\"reps\":%d,\"rest\":%d}",
                   completedSet, completedReps, currentEx.restAfterSetSec);
          sendBleEvent(evt);
          // Отдых между подходами - переходим в состояние REST
          restDuration = currentEx.restAfterSetSec;
          restStartTime = millis();
          currentState = STATE_REST;
        } else {
          // Начинаем новое повторение (HOLD фаза)
          isRepActive = true;
          repStartTime = millis();
          playTimedStartSound(); // Короткий сигнал начала нового удержания
        }
      }
    }
  }
}

void handleRest() {
  // Отключаем детекцию повторений во время отдыха
  advancedImu.setReady(false);
  
  // Кнопка B - пропустить ожидание (долгое нажатие 2 секунды)
  if (M5.BtnB.pressedFor(2000)) {
    playSkipSound();
    currentState = STATE_EXERCISE_READY;
    return;
  }
  
  unsigned long elapsed = (millis() - restStartTime) / 1000;
  if (elapsed >= restDuration) {
    playRestEndSound();

    // For timed exercises, play triple beep to signal ready for next set
    Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
    if (currentEx.type == "timed") {
      playTimedRestEndSound(); // Тройной сигнал готовности к следующему подходу

      // Сбрасываем состояние timed упражнения при возврате из отдыха
      isRepActive = false;
      relaxStartTime = 0;
    }

    // Включаем детекцию повторений только когда возвращаемся к упражнению
    if (currentEx.type == "imu") {
      advancedImu.setReady(true);
    }

    char evt[96];
    snprintf(evt, sizeof(evt), "{\"e\":\"rest_end\",\"ex\":\"%s\",\"set\":%d,\"sets\":%d}",
             currentEx.name.c_str(), currentSet, currentEx.sets);
    sendBleEvent(evt);

    currentState = STATE_EXERCISE_READY;
  }
}

// Колбэк для подсчета повторений (теперь обрабатывается через AdvancedImu)
void completeRep() {
  // Функция оставлена для обратной совместимости
  // Реальное подсчет повторений теперь в AdvancedImu
}

// Обработчик состояния паузы
void handleExercisePaused() {
  drawExercisePaused();
  
  // Кнопка A - возобновить упражнение
  if (M5.BtnA.wasPressed()) {
    isExercisePaused = false;
    currentState = STATE_EXERCISE_ACTIVE;
    playResumeSound();
    sendBleEvent("{\"e\":\"resumed\"}");
  }
  
  // Кнопка B - выйти в меню (долгое нажатие)
  if (M5.BtnB.pressedFor(2000)) {
    currentState = STATE_MAIN_MENU;
    isExercisePaused = false;
    playMenuExitSound();
  }
}

void handleCalibration() {
  // Проверяем завершение калибровки
  if (advancedImu.isCalibrated()) {
    playCalibrationCompleteSound();
    // НЕ запускаем детекцию повторений здесь - только после подтверждения пользователем
    // advancedImu.startNewSet(); // Убрали эту строку
    currentState = STATE_EXERCISE_READY; // Возвращаемся в состояние готовности, а не сразу в активное
    return;
  }
  
  // Если калибровка еще не завершена, просто показываем экран калибровки
  // Основная логика калибровки выполняется в AdvancedImu.update()
}

// Функция пропуска текущего подхода
void skipExercise() {
  playSkipSound();
  
  // Сбрасываем состояние timed упражнений при пропуске
  Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
  if (currentEx.type == "timed") {
    isRepActive = false;
    relaxStartTime = 0;
  }
  
  // Пропускаем только текущий подход, а не всё упражнение
  currentSet++;
  currentRep = 0;
  
  if (currentSet > currentWorkout.exercises[currentExerciseIndex].sets) {
    // Все подходы текущего упражнения завершены
    currentSet = 1;
    currentExerciseIndex++;
    
    if (currentExerciseIndex >= currentWorkout.exercises.size()) {
      // Тренировка завершена
      sendBleEvent("{\"e\":\"workout_done\"}");
      currentState = STATE_MAIN_MENU;
      Serial.println("Workout completed by skipping last set");
    } else {
      // Переходим к следующему упражнению - очищаем экран
      M5.Lcd.fillScreen(BLACK);
      currentState = STATE_EXERCISE_READY;
      Serial.println("All sets skipped, moving to next exercise");
    }
  } else {
    // Переходим к следующему подходу текущего упражнения
    restDuration = currentWorkout.exercises[currentExerciseIndex].restAfterSetSec;
    restStartTime = millis();
    currentState = STATE_REST;
    Serial.println("Set skipped, moving to rest");
  }
}