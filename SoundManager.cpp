#include "SoundManager.h"
#include <M5Unified.h>
#include "Globals.h"

void initSound() {
  // Инициализация динамика - в M5Unified инициализация происходит автоматически
  // Увеличиваем громкость динамика
  M5.Speaker.setVolume(255); // Максимальная громкость
}

void playRepCompleteSound() {
  if (soundMuted) return;
  M5.Speaker.tone(2500, 200);
}

void playSetCompleteSound() {
  if (soundMuted) return;
  // Loud and clear set completion sound
  M5.Speaker.tone(2800, 600);
  delay(100);
  M5.Speaker.tone(2800, 600);
  delay(100);
  M5.Speaker.tone(3500, 1000);  // Very high and long final tone
}

void playRestEndSound() {
  if (soundMuted) return;
  // Attention-grabbing rest end sound
  M5.Speaker.tone(2500, 800);
  delay(300);
  M5.Speaker.tone(2500, 800);
  delay(300);
  M5.Speaker.tone(4000, 1200);  // Very high and very long final tone
}

void playPauseSound() {
  if (soundMuted) return;
  // Distinctive pause sound
  M5.Speaker.tone(2200, 800);  // Long and high frequency
  delay(100);
  M5.Speaker.tone(2200, 800);
}

void playResumeSound() {
  if (soundMuted) return;
  // Energetic resume sound
  M5.Speaker.tone(3000, 500);
  delay(80);
  M5.Speaker.tone(3500, 500);
  delay(80);
  M5.Speaker.tone(4000, 800);  // Ascending tones
}

void playMenuExitSound() {
  if (soundMuted) return;
  // Clear menu exit sound
  M5.Speaker.tone(1800, 500);
  delay(80);
  M5.Speaker.tone(1500, 500);
  delay(80);
  M5.Speaker.tone(1200, 800);   // Descending tones with longer duration
}

void playTimedStartSound() {
  if (soundMuted) return;
  // Короткий сигнал начала повторения (0.2 секунды)
  M5.Speaker.tone(2500, 200);
}

void playTimedRestEndSound() {
  if (soundMuted) return;
  // Тройной сигнал конца отдыха (0.2 + 0.2 + 0.5 секунд)
  M5.Speaker.tone(2500, 200);
  delay(200);
  M5.Speaker.tone(2500, 200);
  delay(200);
  M5.Speaker.tone(3000, 500);
}

void playCalibrationStartSound() {
  if (soundMuted) return;
  // Двойной сигнал начала калибровки
  M5.Speaker.tone(2000, 300);
  delay(150);
  M5.Speaker.tone(2000, 300);
}

void playCalibrationCompleteSound() {
  if (soundMuted) return;
  // Восходящий сигнал завершения калибровки
  M5.Speaker.tone(2000, 200);
  delay(100);
  M5.Speaker.tone(2500, 200);
  delay(100);
  M5.Speaker.tone(3000, 400);
}

void playSkipSound() {
  if (soundMuted) return;
  // Нисходящий сигнал пропуска упражнения
  M5.Speaker.tone(3000, 300);
  delay(100);
  M5.Speaker.tone(2500, 300);
  delay(100);
  M5.Speaker.tone(2000, 500);
}