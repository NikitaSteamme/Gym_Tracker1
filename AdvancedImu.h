#ifndef ADVANCED_IMU_H
#define ADVANCED_IMU_H

#include <M5Unified.h>
#include <SPIFFS.h>
#include <Arduino.h>

// Структура для хранения данных о повторении
struct RepTrace {
  int repIndex;
  int nPoints;
  float t[20];
  float pos[20];
};

class AdvancedImu {
private:
  // Состояние IMU
  struct State {
    float ax, ay, az;
    float gx, gy, gz;
    float qw, qx, qy, qz;
    float linAx, linAy, linAz;
    float vx, vy, vz;
    float px, py, pz;
  };
  
  State state;
  RepTrace lastTrace;
  String csvBuffer;
  
  // PCA анализ
  static const int PCA_BUF = 200;
  float vxBuf[PCA_BUF], vyBuf[PCA_BUF], vzBuf[PCA_BUF];
  int bufFill = 0;
  float mainAxis[3] = {0, 0, 1};
  
  // Буфер для сырых данных повторения
  static const int RAW_BUF = 1000;
  float rawT[RAW_BUF];
  float rawPos[RAW_BUF];
  int rawFill = 0;
  
  // Калибровка
  bool calibrated = true; // Устройство всегда считается калиброванным, используем set-specific калибровку
  bool ready = false;
  
  // Детектор повторений
  int repCount = 0;
  
  // Ускорение-базированная детекция
  float accelBuffer[20] = {0};
  int accelBufferIndex = 0;
  unsigned long lastAccelUpdate = 0;
  float accelAvgBuffer[5] = {0};
  int accelAvgBufferIndex = 0;
  unsigned long lastAvgUpdate = 0;
  unsigned long setStartCalibTime = 0;
  bool calibrationDone = false;
  float accelBias = 0;
  int consecutiveUp = 0;
  int consecutiveDown = 0;
  bool wasMovingUp = false;
  bool wasMovingDown = false;
  bool repInProgress = false;
  bool isLogging = false;
  String logBuffer;
  String currentExerciseName;
  int currentSetNumber;
  
  unsigned long lastMicros;
  unsigned long setStartTime;
  
  // Вспомогательные функции
  struct Vec3 { float x, y, z; };
  Vec3 rotateBodyToWorld(Vec3 b, float qw, float qx, float qy, float qz);
  void updatePCA();
  void finalizeTrace();
  void saveCsvToSpiffs();
  
public:
  AdvancedImu();
  void begin();
  void update();
  void startCalibration();
  void startNewSet(const String& exerciseName = "", int setNumber = 0);
  void endSet();
  
  int getRepCount() const { return repCount; }
  bool isReady() const { return ready; }
  bool isCalibrated() const { return calibrated; }
  void setReady(bool value) { ready = value; }
  void stopDetection() { ready = false; }
  
  // Колбэк для оповещения о завершении повторения
  void (*onRepComplete)(int repCount);
};

extern AdvancedImu advancedImu;

#endif