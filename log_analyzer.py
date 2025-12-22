#!/usr/bin/env python3
"""
Скрипт для анализа логов упражнений и построения графиков ускорений
"""

import os
import glob
import re
import matplotlib.pyplot as plt
import numpy as np
from datetime import datetime


class LogAnalyzer:
    def __init__(self, logs_dir="fixed_logs", output_dir="graphs"):
        self.logs_dir = logs_dir
        self.output_dir = output_dir
        
        # Создаем папку для графиков
        if not os.path.exists(self.output_dir):
            os.makedirs(self.output_dir)
    
    def get_log_files(self):
        """Получает список исправленных файлов логов"""
        pattern = os.path.join(self.logs_dir, "fixed_log_*.txt")
        log_files = glob.glob(pattern)
        return sorted(log_files)
    
    def parse_log_file(self, filepath):
        """Парсит исправленный файл лога"""
        print(f"Анализ файла: {os.path.basename(filepath)}")
        
        with open(filepath, 'r', encoding='utf-8') as f:
            lines = f.readlines()
        
        timestamps = []
        accelerations = []
        events = []
        exercise_info = ""
        
        for line in lines:
            line = line.strip()
            if not line:
                continue
            
            # Извлекаем информацию об упражнении
            if line.startswith('==='):
                exercise_info = line
                continue
            
            # Пропускаем заголовок
            if line.startswith('Timestamp'):
                continue
            
            # Парсим строку данных
            parts = line.split(',')
            if len(parts) >= 2:
                try:
                    timestamp = int(parts[0])
                    acceleration = float(parts[1])
                    event = parts[2] if len(parts) > 2 else ""
                    
                    timestamps.append(timestamp)
                    accelerations.append(acceleration)
                    events.append(event)
                    
                except (ValueError, IndexError):
                    # Пропускаем строки, которые не удалось распарсить
                    continue
        
        return {
            'filename': os.path.basename(filepath),
            'exercise_info': exercise_info,
            'timestamps': np.array(timestamps),
            'accelerations': np.array(accelerations),
            'events': events
        }
    
    def plot_acceleration(self, data):
        """Строит график ускорений от времени"""
        if len(data['timestamps']) == 0:
            print(f"Нет данных для построения графика в файле {data['filename']}")
            return
        
        # Нормализуем время (начинаем с 0)
        start_time = data['timestamps'][0]
        normalized_time = (data['timestamps'] - start_time) / 1000.0  # переводим в секунды
        
        plt.figure(figsize=(12, 6))
        
        # Основной график ускорений
        plt.plot(normalized_time, data['accelerations'], 'b-', linewidth=1, alpha=0.7, label='Ускорение')
        
        # Отмечаем только важные события (исключая ACCEL)
        event_colors = {
            'REP_START': 'red',        # Красный - начало подхода
            'REP_COMPLETE': 'green',   # Зеленый - окончание повторения
            'DIRECTION_CHANGE': 'yellow'  # Желтый - смена направления
        }
        
        # Отмечаем события на графике
        for i, event in enumerate(data['events']):
            if event and event != 'ACCEL':
                time_point = normalized_time[i]
                accel_point = data['accelerations'][i]
                
                # Определяем тип события (ищем по началу строки)
                event_type = None
                for event_key in event_colors.keys():
                    if event.startswith(event_key):
                        event_type = event_key
                        break
                
                print(f"Событие: '{event}', распознано как: {event_type}")
                
                if event_type:
                    color = event_colors[event_type]
                    
                    # Отмечаем точку на графике
                    plt.scatter(time_point, accel_point, color=color, s=50, zorder=5, marker='o')
                    
                    # Добавляем аннотацию для важных событий
                    if event_type == 'REP_COMPLETE':
                        # Извлекаем номер повторения
                        rep_num = event.split('_')[-1] if event.split('_')[-1].isdigit() else ""
                        annotation_text = f"Rep {rep_num}" if rep_num else "Rep Complete"
                        plt.annotate(annotation_text, (time_point, accel_point),
                                    xytext=(10, 10), textcoords='offset points',
                                    fontsize=8, color='green')
                    elif event_type == 'REP_START':
                        plt.annotate("Start", (time_point, accel_point),
                                    xytext=(10, 10), textcoords='offset points',
                                    fontsize=8, color='red')
                    elif event_type == 'DIRECTION_CHANGE':
                        plt.annotate("Direction", (time_point, accel_point),
                                    xytext=(10, -15), textcoords='offset points',
                                    fontsize=8, color='orange')
                else:
                    # Если событие не распознано, отмечаем фиолетовым
                    print(f"Событие '{event}' не распознано, отмечаем фиолетовым")
                    plt.scatter(time_point, accel_point, color='purple', s=50, zorder=5, marker='o')
        
        # Добавляем таблицу с условными обозначениями
        legend_elements = [
            plt.Line2D([0], [0], marker='o', color='w', markerfacecolor='red', markersize=8, label='Начало подхода'),
            plt.Line2D([0], [0], marker='o', color='w', markerfacecolor='yellow', markersize=8, label='Смена направления'),
            plt.Line2D([0], [0], marker='o', color='w', markerfacecolor='green', markersize=8, label='Окончание повторения')
        ]
        plt.legend(handles=legend_elements, loc='upper right', fontsize=8)
        
        # Устанавливаем диапазон по оси Y от -2 до 2 G
        plt.ylim(-2, 2)
        
        # Настройки графика
        plt.xlabel('Время (секунды)')
        plt.ylabel('Ускорение (G)')
        
        # Заголовок с информацией об упражнении
        title = f"Ускорение во времени - {data['filename']}"
        if data['exercise_info']:
            title += f"\n{data['exercise_info']}"
        plt.title(title)
        
        plt.grid(True, alpha=0.3)
        
        # Сохраняем график
        output_filename = os.path.join(self.output_dir, f"graph_{data['filename'].replace('.txt', '.png')}")
        plt.tight_layout()
        plt.savefig(output_filename, dpi=150, bbox_inches='tight')
        plt.close()
        
        print(f"График сохранен: {output_filename}")
    
    def analyze_single_file(self, filepath):
        """Анализирует один исправленный файл лога"""
        data = self.parse_log_file(filepath)
        if len(data['timestamps']) > 0:
            self.plot_acceleration(data)
            return True
        return False
    
    def analyze_all_files(self):
        """Анализирует все исправленные файлы логов"""
        log_files = self.get_log_files()
        
        if not log_files:
            print(f"Исправленные файлы логов не найдены в папке {self.logs_dir}")
            print("Сначала запустите log_fixer_improved.py для исправления логов")
            return
        
        print(f"Найдено исправленных файлов логов: {len(log_files)}")
        
        success_count = 0
        for log_file in log_files:
            if self.analyze_single_file(log_file):
                success_count += 1
        
        print(f"Успешно проанализировано файлов: {success_count}/{len(log_files)}")
    
    def interactive_analysis(self):
        """Интерактивный режим анализа исправленных логов"""
        log_files = self.get_log_files()
        
        if not log_files:
            print(f"Исправленные файлы логов не найдены в папке {self.logs_dir}")
            print("Сначала запустите log_fixer_improved.py для исправления логов")
            return
        
        while True:
            print("\nДоступные исправленные файлы логов:")
            for i, log_file in enumerate(log_files, 1):
                filename = os.path.basename(log_file)
                print(f"{i} - {filename}")
            
            print(f"{len(log_files) + 1} - Анализировать все файлы")
            print(f"{len(log_files) + 2} - Выход")
            
            try:
                choice = input("\nВыберите файл для анализа: ").strip()
                if not choice:
                    continue
                
                choice_num = int(choice)
                
                if 1 <= choice_num <= len(log_files):
                    # Анализ одного файла
                    selected_file = log_files[choice_num - 1]
                    self.analyze_single_file(selected_file)
                
                elif choice_num == len(log_files) + 1:
                    # Анализ всех файлов
                    self.analyze_all_files()
                
                elif choice_num == len(log_files) + 2:
                    # Выход
                    break
                else:
                    print("Неверный выбор")
            
            except ValueError:
                print("Введите число")
            except KeyboardInterrupt:
                print("\nПрервано пользователем")
                break


def main():
    """Основная функция"""
    print("=== Gym Tracker Log Analyzer ===")
    print("Скрипт для анализа ИСПРАВЛЕННЫХ логов упражнений и построения графиков")
    print("Перед использованием убедитесь, что логи исправлены с помощью log_fixer_improved.py")
    print()
    
    analyzer = LogAnalyzer()
    
    while True:
        print("Режимы работы:")
        print("1 - Интерактивный анализ (выбор файлов)")
        print("2 - Анализ всех файлов")
        print("3 - Выход")
        
        choice = input("\nВыберите режим (1-3): ").strip()
        
        if choice == '1':
            analyzer.interactive_analysis()
        elif choice == '2':
            analyzer.analyze_all_files()
        elif choice == '3':
            print("Выход...")
            break
        else:
            print("Неверный выбор")


if __name__ == "__main__":
    main()