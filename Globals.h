#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <vector>
#include "Workout.h"
#include "AdvancedImu.h"

// Объявления глобальных переменных
extern AppState currentState;
extern int currentMenuIndex;
extern std::vector<String> workoutFiles;
extern Workout currentWorkout;
extern int currentExerciseIndex;
extern int currentSet;
extern int currentRep;
extern unsigned long restStartTime;
extern int restDuration;
extern unsigned long lastActivityTime;
extern bool isBleActive;
extern bool isDeviceConnected;
extern bool isExercisePaused;
extern unsigned long repStartTime;
extern bool isRepActive;
extern unsigned long relaxStartTime;
extern float currentAcceleration; // Текущее ускорение с поправкой (м/с²)
extern bool soundMuted;           // Звук выключен пока подключён BLE клиент

#endif