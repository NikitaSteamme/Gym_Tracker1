#ifndef WORKOUT_H
#define WORKOUT_H

#include <Arduino.h>
#include <vector>
#include <ArduinoJson.h>

// Версия формата тренировок. Увеличивать при ломающих изменениях схемы.
// Приложение должно включать "tracker_format": 1 в каждый загружаемый файл.
#define TRACKER_FORMAT_VERSION 1

struct Exercise {
  String name;
  String type;
  int sets;
  String reps;
  int restBetweenRepsSec;
  int restAfterSetSec;
  unsigned long inactivityTimeoutMs;
  int durationSec;
  int restAfterRepSec;
  int repDurationSec;
};

struct Workout {
  String title;
  int restBetweenExercisesSec;
  int formatVersion = 0;  // из поля "tracker_format" в JSON, 0 = поле отсутствует
  std::vector<Exercise> exercises;
};

enum AppState {
  STATE_MAIN_MENU,
  STATE_BLE_MANAGER,
  STATE_WORKOUT_SELECTED,
  STATE_EXERCISE_READY,
  STATE_EXERCISE_ACTIVE,
  STATE_EXERCISE_PAUSED,
  STATE_REST,
  STATE_CALIBRATION
};

Workout loadWorkoutFromFile(const char* filename);
bool validateWorkoutFile(const char* filename);

#endif