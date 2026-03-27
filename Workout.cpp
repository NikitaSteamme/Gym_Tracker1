#include "Workout.h"
#include <SPIFFS.h>
#include <ArduinoJson.h>

Workout loadWorkoutFromFile(const char* filename) {
  File file = SPIFFS.open(filename, "r");
  Workout w;
  
  if (!file) {
    Serial.println("Failed to open file for reading");
    return w;
  }

  String jsonStr = file.readString();
  file.close();

  // Check if JSON string is valid before parsing
  if (jsonStr.length() == 0) {
    Serial.println("ERROR: Empty JSON string");
    return w;
  }
  
  Serial.print("JSON string length: ");
  Serial.println(jsonStr.length());
  
  // Use a larger document if needed, but be careful with memory
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, jsonStr);
  
  Serial.print("JSON parsing result: ");
  if (error) {
    Serial.println(error.f_str());
  } else {
    Serial.println("Success");
  }

  if (error) {
    Serial.print(F("deserializeJson() failed: "));
    Serial.println(error.f_str());
    return w;
  }

  w.title = doc["title"].as<String>();
  w.restBetweenExercisesSec = doc["restBetweenExercisesSec"];
  w.formatVersion = doc["tracker_format"] | 0;

  JsonArray exercises = doc["exercises"];
  Serial.print("Number of exercises: ");
  Serial.println(exercises.size());
  
  for (JsonObject ex : exercises) {
    Exercise e;
    e.name = ex["name"].as<String>();
    e.type = ex["type"].as<String>();
    e.sets = ex["sets"];
    // Handle reps as either string or number
    if (ex["reps"].is<String>()) {
      e.reps = ex["reps"].as<String>();
    } else if (ex["reps"].is<int>()) {
      e.reps = String(ex["reps"].as<int>());
    } else {
      e.reps = "0";
    }
    e.restBetweenRepsSec = ex["restBetweenRepsSec"];
    e.restAfterSetSec = ex["restAfterSetSec"];
    e.inactivityTimeoutMs = ex["inactivityTimeoutMs"];

    // IMU параметры больше не используются в новой системе
    // Старые параметры игнорируются для обратной совместимости файлов

    if (e.type == "cardio" || e.type == "timed") {
      e.durationSec = ex["durationSec"];
    }
    if (e.type == "timed") {
      e.restAfterRepSec = ex["restAfterRepSec"];
      e.repDurationSec = ex["repDurationSec"];
    }
    
    Serial.print("Adding exercise: ");
    Serial.print(e.name);
    Serial.print(" (Type: ");
    Serial.print(e.type);
    Serial.print(", Sets: ");
    Serial.print(e.sets);
    Serial.print(", Reps: ");
    Serial.print(e.reps);
    if (e.type == "cardio" || e.type == "timed") {
      Serial.print(", Duration: ");
      Serial.print(e.durationSec);
    }
    if (e.type == "timed") {
      Serial.print(", RepDuration: ");
      Serial.print(e.repDurationSec);
      Serial.print(", RestAfterRep: ");
      Serial.print(e.restAfterRepSec);
    }
    Serial.println(")");
    
    w.exercises.push_back(e);
    
    // Check memory after each exercise to prevent crashes
    if (w.exercises.size() > 20) { // Reasonable limit
      Serial.println("WARNING: Too many exercises, stopping parsing");
      break;
    }
  }
  return w;
}

bool validateWorkoutFile(const char* filename) {
  Workout w = loadWorkoutFromFile(filename);
  
  // Проверка совместимости версии формата
  if (w.formatVersion > TRACKER_FORMAT_VERSION) {
    Serial.printf("Validation failed: tracker_format %d unsupported (max %d)\n",
                  w.formatVersion, TRACKER_FORMAT_VERSION);
    return false;
  }

  // Базовая валидация
  if (w.title == "" || w.exercises.size() == 0) {
    Serial.println("Validation failed: Empty title or no exercises");
    return false;
  }
  
  for (const Exercise& e : w.exercises) {
    if (e.name == "" || e.type == "" || e.sets <= 0) {
      Serial.print("Validation failed: Exercise ");
      Serial.print(e.name);
      Serial.println(" has invalid name, type, or sets");
      return false;
    }
    
    if (e.type == "cardio") {
      if (e.durationSec <= 0) {
        Serial.print("Validation failed: Exercise ");
        Serial.print(e.name);
        Serial.print(" has invalid duration: ");
        Serial.println(e.durationSec);
        return false;
      }
    }
    if (e.type == "timed") {
      if (e.repDurationSec <= 0) {
        Serial.print("Validation failed: Timed exercise ");
        Serial.print(e.name);
        Serial.print(" has invalid rep duration: ");
        Serial.println(e.repDurationSec);
        return false;
      }
    }
    
    // Additional validation for all exercise types
    if (e.restAfterSetSec < 0) {
      Serial.print("Validation failed: Exercise ");
      Serial.print(e.name);
      Serial.print(" has invalid restAfterSetSec: ");
      Serial.println(e.restAfterSetSec);
      return false;
    }
  }
  
  Serial.println("Validation successful");
  return true;
}