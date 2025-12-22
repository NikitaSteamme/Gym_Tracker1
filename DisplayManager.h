#ifndef DISPLAYMANAGER_H
#define DISPLAYMANAGER_H

#include <M5Unified.h>
#include "Workout.h"

void initDisplay();
void drawUI();
void drawBatteryIcon(int x, int y);
void updateBatteryStatus();
void drawMainMenu();
void drawBleManager();
void drawWorkoutPreview();
void drawExerciseReady();
void drawExerciseActive();
void drawExercisePaused();
void drawRestScreen();
void drawBluetoothIcon(int x, int y, bool isConnected);
void drawAccelerationValue();

#endif