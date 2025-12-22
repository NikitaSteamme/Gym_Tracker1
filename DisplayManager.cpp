#include "DisplayManager.h"
#include "Globals.h"
#include "AdvancedImu.h"
#include "SoundManager.h"

float batteryVoltage = 0;
int batteryPercentage = 0;
int smoothedBatteryPercentage = 0;
unsigned long lastBatteryUpdate = 0;
const unsigned long BATTERY_UPDATE_INTERVAL = 5000; // Update every 5 seconds
extern float currentAcceleration; // Глобальная переменная для ускорения
unsigned long lastAccelDisplayUpdate = 0;
const unsigned long ACCEL_DISPLAY_INTERVAL = 500; // Update every 0.5 seconds

void initDisplay() {
  M5.Lcd.setRotation(1);
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setTextColor(WHITE);
  M5.Lcd.setTextSize(2);  // Увеличиваем размер шрифта в 2 раза
}

void updateBatteryStatus() {
  // Update battery status only every 5 seconds to reduce flickering
  if (millis() - lastBatteryUpdate < BATTERY_UPDATE_INTERVAL) {
    return;
  }
  
  lastBatteryUpdate = millis();
  
  // Try different methods to get battery status
  batteryVoltage = M5.Power.getBatteryVoltage();
  
  // Debug battery voltage - the value is likely in millivolts
  static unsigned long lastBatteryDebug = 0;
  if (millis() - lastBatteryDebug > 10000) {
    lastBatteryDebug = millis();
  }
  
  int newPercentage = 0;
  
  // Check if we have valid battery voltage
  if (batteryVoltage > 1000.0f) { // Likely in millivolts
    // Convert millivolts to percentage (typical Li-ion range: 3200mV - 4200mV)
    newPercentage = constrain(map(batteryVoltage, 3200, 4200, 0, 100), 0, 100);
  } else if (batteryVoltage > 0.1f) { // If in volts
    // Convert volts to percentage (typical Li-ion range: 3.2V - 4.2V)
    newPercentage = constrain(map(batteryVoltage * 1000, 3200, 4200, 0, 100), 0, 100);
  } else {
    // If no battery voltage available, try alternative method
    newPercentage = M5.Power.getBatteryLevel();
    
    // If still no valid reading, show 100% as fallback
    if (newPercentage < 0) {
      newPercentage = 100;
    }
  }
  
  // Apply smoothing: only update if change is significant (more than 2%)
  if (abs(newPercentage - smoothedBatteryPercentage) > 2) {
    smoothedBatteryPercentage = newPercentage;
  }
  
  batteryPercentage = newPercentage;
}

void drawBatteryIcon(int x, int y) {
  // First draw the percentage text using smoothed value
  M5.Lcd.setCursor(x, y);
  M5.Lcd.printf("%d%%", smoothedBatteryPercentage);
  
  // Calculate text width (approximate for font size 2)
  int textWidth = String(smoothedBatteryPercentage).length() * 12 + 12; // 12px per digit + 12px for %
  
  // Configurable gap - define this as a constant
  const int GAP_PIXELS = 5; // This is where you configure the gap size
  
  // Draw battery icon after text with gap
  int iconX = x + textWidth + GAP_PIXELS;
  M5.Lcd.drawRect(iconX, y, 20, 10, WHITE);
  M5.Lcd.fillRect(iconX + 20, y + 3, 2, 4, WHITE);
  
  // Fill battery level using smoothed value
  int fillWidth = map(smoothedBatteryPercentage, 0, 100, 0, 18);
  M5.Lcd.fillRect(iconX + 1, y + 1, fillWidth, 8, GREEN);
}

// Переменные для отслеживания предыдущего состояния
static AppState prevState = STATE_MAIN_MENU;
static int prevMenuIndex = -1;
static int prevBatteryPercentage = -1;
static bool exerciseHintsDrawn = false;

void drawUI() {
  // Обновляем статус батареи только если изменилось
  updateBatteryStatus();
  
  // Очищаем только если изменилось состояние, батарея или соединение
  static bool prevDeviceConnected = false;
  if (currentState != prevState || batteryPercentage != prevBatteryPercentage || isDeviceConnected != prevDeviceConnected) {
    prevDeviceConnected = isDeviceConnected;
    M5.Lcd.fillScreen(BLACK);
    prevState = currentState;
    prevBatteryPercentage = batteryPercentage;
    prevMenuIndex = -1; // Сбрасываем при смене состояния
    exerciseHintsDrawn = false; // Сбрасываем флаг подсказок при смене состояния
  }
  
  // Status bar with acceleration, battery and Bluetooth icons
  int statusX = M5.Lcd.width() - 80;
  drawBatteryIcon(statusX, 5);
  drawBluetoothIcon(statusX - 30, 5, isDeviceConnected);
  
  // Draw acceleration value in status bar
  drawAccelerationValue();
  
  switch (currentState) {
    case STATE_MAIN_MENU:
      drawMainMenu();
      break;
      
    case STATE_BLE_MANAGER:
      drawBleManager();
      break;
      
    case STATE_WORKOUT_SELECTED:
      drawWorkoutPreview();
      break;
      
    case STATE_EXERCISE_READY:
      drawExerciseReady();
      break;
      
    case STATE_EXERCISE_ACTIVE:
      drawExerciseActive();
      break;
      
    case STATE_EXERCISE_PAUSED:
      drawExercisePaused();
      break;
      
    case STATE_REST:
      drawRestScreen();
      break;
  }
}

void drawMainMenu() {
  // Очищаем только область меню если изменился выбор
  if (currentMenuIndex != prevMenuIndex) {
    // Стираем старый курсор - очищаем всю область стрелки
    M5.Lcd.fillRect(5, 25 + prevMenuIndex * 30, 15, 25, BLACK);
    
    // Обновляем новый курсор
    M5.Lcd.setCursor(5, 25 + currentMenuIndex * 30);
    M5.Lcd.print(">");
    
    prevMenuIndex = currentMenuIndex;
  }
  
  // Рисуем статический контент всегда (не только при первом отображении)
  // Сдвигаем названия пунктов меню вправо, чтобы оставить место для стрелки
  
  for (int i = 0; i < workoutFiles.size(); i++) {
    M5.Lcd.drawString(workoutFiles[i], 25, 30 + i * 30);  // Start at 30px instead of 50px
  }
}

void drawBleManager() {
  M5.Lcd.drawString("BLE File Manager", 10, 30);
  
  // Очищаем область статуса перед отрисовкой
  M5.Lcd.fillRect(10, 60, 200, 25, BLACK);
  
  // Use printf for better text formatting to avoid "ORF" issue
  M5.Lcd.setCursor(10, 60);
  M5.Lcd.printf("Status: %s", isBleActive ? "ON" : "OFF");
  
  M5.Lcd.drawString("Press A to toggle", 10, 90);
  M5.Lcd.drawString("Press B to back", 10, 110);
}

void drawWorkoutPreview() {
  M5.Lcd.drawString("Workout: " + currentWorkout.title, 10, 30);
  M5.Lcd.drawString("Exercises: " + String(currentWorkout.exercises.size()), 10, 50);
  M5.Lcd.drawString("Press A to start", 10, 90);
  M5.Lcd.drawString("Press B to cancel", 10, 110);
}

void drawExerciseReady() {
  Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
  M5.Lcd.drawString("Exercise: " + currentEx.name, 10, 30);
  M5.Lcd.drawString("SET " + String(currentSet) + "/" + String(currentEx.sets), 10, 50);
  
  if (currentEx.reps != "MAX") {
    M5.Lcd.drawString("REPS: " + currentEx.reps, 10, 70);
  } else {
    M5.Lcd.drawString("REPS: MAX", 10, 70);
  }
  
  M5.Lcd.drawString("Press A to start", 10, 90);
  M5.Lcd.drawString("Press B to skip", 10, 110);
}

void drawExerciseActive() {
  // Static variables to track previous values and prevent flickering
  static String prevName = "";
  static int prevSet = -1;
  static int prevRep = -1;
  static String prevRepsText = "";
  static String prevTimeText = "";
  static bool prevRepActive = false;
  
  Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
  
  // Draw exercise name only if changed
  if (currentEx.name != prevName) {
    M5.Lcd.fillRect(10, 30, 200, 20, BLACK);
    M5.Lcd.drawString(currentEx.name, 10, 30);
    prevName = currentEx.name;
  }
  
  // Draw set info only if changed
  String setText = "SET " + String(currentSet) + "/" + String(currentEx.sets);
  if (currentSet != prevSet) {
    M5.Lcd.fillRect(10, 50, 200, 20, BLACK);
    M5.Lcd.drawString(setText, 10, 50);
    prevSet = currentSet;
  }
  
  // Draw reps info only if changed
  String repsText;
  if (currentEx.reps != "MAX") {
    repsText = "REPS " + String(currentRep) + "/" + currentEx.reps;
  } else {
    repsText = "REPS " + String(currentRep) + "/MAX";
  }
  
  if (currentRep != prevRep || repsText != prevRepsText) {
    M5.Lcd.fillRect(10, 70, 200, 20, BLACK);
    M5.Lcd.drawString(repsText, 10, 70);
    prevRep = currentRep;
    prevRepsText = repsText;
  }
  
  // Draw time info for cardio and timed exercises
  if (currentEx.type == "cardio") {
    unsigned long elapsed = (millis() - lastActivityTime) / 1000;
    unsigned long remaining = (currentEx.durationSec > elapsed) ? currentEx.durationSec - elapsed : 0;
    String timeText = "Time: " + String(remaining) + "s";
    
    if (timeText != prevTimeText) {
      M5.Lcd.fillRect(10, 90, 200, 20, BLACK);
      M5.Lcd.drawString(timeText, 10, 90);
      prevTimeText = timeText;
    }
  } else if (currentEx.type == "timed") {
    String timeText;
    if (isRepActive) {
      unsigned long elapsed = (millis() - repStartTime) / 1000;
      unsigned long remaining = (currentEx.repDurationSec > elapsed) ? currentEx.repDurationSec - elapsed : 0;
      timeText = "HOLD " + String(remaining) + "s";
    } else {
      unsigned long elapsed = (millis() - relaxStartTime) / 1000;
      unsigned long remaining = (currentEx.restAfterRepSec > elapsed) ? currentEx.restAfterRepSec - elapsed : 0;
      timeText = "RELAX " + String(remaining) + "s";
    }
    
    if (timeText != prevTimeText || isRepActive != prevRepActive) {
      M5.Lcd.fillRect(10, 90, 200, 20, BLACK);
      M5.Lcd.drawString(timeText, 10, 90);
      prevTimeText = timeText;
      prevRepActive = isRepActive;
    }
  } else {
    // For IMU exercises, clear the time area
    if (!prevTimeText.isEmpty()) {
      M5.Lcd.fillRect(10, 90, 200, 20, BLACK);
      prevTimeText = "";
    }
  }
  
  // Draw button hints only once (they don't change)
  if (!exerciseHintsDrawn) {
    // Clear only the specific areas where hints will be drawn
    M5.Lcd.fillRect(10, 90, 200, 20, BLACK); // Clear area for "A: Pause"
    M5.Lcd.fillRect(10, 110, 200, 20, BLACK); // Clear area for "Hold B: Skip set"
    M5.Lcd.drawString("A: Pause", 10, 90);
    M5.Lcd.drawString("Hold B: Skip set", 10, 110);
    exerciseHintsDrawn = true;
  }
}

void drawRestScreen() {
  unsigned long elapsed = (millis() - restStartTime) / 1000;
  unsigned long remaining = (restDuration > elapsed) ? restDuration - elapsed : 0;
  
  M5.Lcd.drawString("REST", 10, 30);
  
  // Clear only the time area before drawing new time
  M5.Lcd.fillRect(10, 50, 200, 25, BLACK);
  M5.Lcd.drawString("Time: " + String(remaining) + "s", 10, 50);
  
  if (currentExerciseIndex < currentWorkout.exercises.size()) {
    Exercise nextEx = currentWorkout.exercises[currentExerciseIndex];
    M5.Lcd.drawString("Next: " + nextEx.name, 10, 70);
  }
  
  // Draw button hint for skipping rest
  M5.Lcd.drawString("Hold B: Skip", 10, 90);
}

void drawExercisePaused() {
  // Очищаем область экрана паузы перед отрисовкой
  M5.Lcd.fillRect(10, 30, 200, 120, BLACK);
  
  Exercise currentEx = currentWorkout.exercises[currentExerciseIndex];
  M5.Lcd.drawString("PAUSED", 10, 30);
  M5.Lcd.drawString(currentEx.name, 10, 50);
  
  if (currentEx.reps != "MAX") {
    M5.Lcd.drawString("REPS " + String(currentRep) + "/" + currentEx.reps, 10, 70);
  } else {
    M5.Lcd.drawString("REPS " + String(currentRep) + "/MAX", 10, 70);
  }
  
  M5.Lcd.drawString("Press A to resume", 10, 90);
  M5.Lcd.drawString("Hold B 2s to skip", 10, 110);
}

void drawThickLine(int x0, int y0, int x1, int y1, int color, int thickness = 2) {
    for (int i = -thickness/2; i <= thickness/2; i++) {
        if (abs(x1 - x0) > abs(y1 - y0)) {
            M5.Display.drawLine(x0, y0 + i, x1, y1 + i, color);
        } else {
            M5.Display.drawLine(x0 + i, y0, x1 + i, y1, color);
        }
    }
}

void drawBluetoothIcon(int x, int y, bool isConnected) {
  int h = 14;           // высота значка
  int w = 8;            // половина ширины
  int lineColor = isConnected ? BLUE : WHITE;
  int offColor  = RED;  // цвет перечёркивания
  int t = 2;            // толщина

  int cx = x;             // вертикальная ось
  int cy = y + h/2;       // центр по Y

  // Вертикаль
  drawThickLine(cx, y, cx, y + h, lineColor, t);

  // Лучи из центра
  drawThickLine(cx, cy, cx + w, y, lineColor, t);       // вправо вверх
  drawThickLine(cx, cy, cx + w, y + h, lineColor, t);   // вправо вниз
  drawThickLine(cx, cy, cx - w, y, lineColor, t);       // влево вверх (хвостик)
  drawThickLine(cx, cy, cx - w, y + h, lineColor, t);   // влево вниз (хвостик)

  // Соединения верхнего угла с верхом оси
  drawThickLine(cx, y, cx + w, y, lineColor, t);
  // Соединения нижнего угла с низом оси
  drawThickLine(cx, y + h, cx + w, y + h, lineColor, t);

  // Перечёркивание если нет соединения
  if (!isConnected) {
      drawThickLine(cx - w, y, cx + w, y + h, offColor, 2);
  }
}

void drawAccelerationValue() {
  // Update acceleration display only every 0.5 seconds
  if (millis() - lastAccelDisplayUpdate < ACCEL_DISPLAY_INTERVAL) {
    return;
  }
  lastAccelDisplayUpdate = millis();
  
  // Clear previous acceleration text area
  M5.Lcd.fillRect(10, 5, 80, 15, BLACK);
  
  // Set smaller font for acceleration display
  M5.Lcd.setTextSize(1);
  
  // Draw acceleration value
  M5.Lcd.setCursor(10, 5);
  M5.Lcd.printf("Acc:%.1f", currentAcceleration);
  
  // Restore default text size
  M5.Lcd.setTextSize(2);
}