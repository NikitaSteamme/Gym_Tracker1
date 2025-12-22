#!/usr/bin/env python3
"""
Улучшенный скрипт для исправления разорванных строк в логах упражнений
Алгоритм: проверяет каждую строку по критериям, если строка невалидна - объединяет с следующей
"""

import os
import glob
import re

class ImprovedLogFixer:
    def __init__(self, logs_dir="gym_logs", fixed_logs_dir="fixed_logs"):
        self.logs_dir = logs_dir
        self.fixed_logs_dir = fixed_logs_dir
        
        # Создаем папку для исправленных логов
        if not os.path.exists(self.fixed_logs_dir):
            os.makedirs(self.fixed_logs_dir)
    
    def get_log_files(self):
        """Получает список файлов логов"""
        pattern = os.path.join(self.logs_dir, "log_*.txt")
        log_files = glob.glob(pattern)
        return sorted(log_files)
    
    def get_timestamp_length(self, lines):
        """Определяет длину временной метки на основе первой корректной строки"""
        for line in lines:
            line = line.strip()
            if line and not line.startswith('===') and not line.startswith('Timestamp'):
                parts = line.split(',')
                if len(parts) >= 1 and parts[0].isdigit():
                    return len(parts[0])
        return 5  # Значение по умолчанию
    
    def is_valid_line(self, line, timestamp_length=None):
        """
        Проверяет, является ли строка корректной записью лога.
        Корректная строка должна содержать 3 части, разделенные запятыми:
        timestamp, acceleration, event
        """
        parts = line.strip().split(',')
        if len(parts) != 3:
            return False
        
        timestamp, acceleration, event = parts
        
        # Проверка timestamp (должен быть числом и иметь правильную длину)
        if not timestamp.isdigit():
            return False
        if timestamp_length and len(timestamp) != timestamp_length:
            return False
        
        # Проверка acceleration (должен быть числом с плавающей точкой)
        try:
            accel_value = float(acceleration)
            # Проверяем формат ускорения (обычно 3 знака после запятой)
            if '.' in acceleration:
                decimal_part = acceleration.split('.')[1]
                if len(decimal_part) != 3:
                    return False
        except ValueError:
            return False
        
        # Проверка event (должен быть одним из допустимых событий)
        valid_events = ['ACCEL', 'REP_START', 'DIRECTION_CHANGE', 'END']
        valid_events += [f'REP_COMPLETE_{i}' for i in range(1, 20)]
        
        if event not in valid_events:
            return False
        
        return True
    
    def fix_log_file(self, filepath):
        """Исправляет разорванные строки в логе"""
        print(f"Исправление файла: {os.path.basename(filepath)}")
        
        with open(filepath, 'r', encoding='utf-8') as f:
            lines = f.readlines()
        
        # Определяем длину timestamp
        timestamp_length = self.get_timestamp_length(lines)
        print(f"  Длина временной метки: {timestamp_length}")
        
        # Создаем исправленный файл
        fixed_lines = []
        
        # Сохраняем заголовок упражнения и CSV
        for line in lines:
            line = line.strip()
            if line.startswith('===') or line.startswith('Timestamp'):
                fixed_lines.append(line)
        
        # Восстанавливаем строки данных
        i = 0
        while i < len(lines):
            current_line = lines[i].strip()
            
            # Пропускаем заголовки и пустые строки
            if not current_line or current_line.startswith('===') or current_line.startswith('Timestamp'):
                i += 1
                continue
            
            # Если текущая строка валидна, сохраняем как есть
            if self.is_valid_line(current_line, timestamp_length):
                fixed_lines.append(current_line)
                i += 1
                continue
            
            # Если текущая строка невалидна, помечаем как дефектную
            # и проверяем следующую строку
            if i + 1 < len(lines):
                next_line = lines[i + 1].strip()
                
                # Пропускаем заголовки в следующей строке
                if next_line.startswith('===') or next_line.startswith('Timestamp'):
                    fixed_lines.append(current_line)
                    i += 1
                    continue
                
                # Если следующая строка тоже невалидна, объединяем их
                if not self.is_valid_line(next_line, timestamp_length):
                    # Убираем пробел между строками и объединяем
                    combined_line = current_line + next_line
                    
                    # Убираем все пробелы в объединенной строке
                    combined_line = combined_line.replace(' ', '')
                    
                    if self.is_valid_line(combined_line, timestamp_length):
                        fixed_lines.append(combined_line)
                        i += 2  # Пропускаем обе строки
                        print(f"  Исправлено: {current_line} + {next_line} -> {combined_line}")
                    else:
                        # Если объединенная строка все еще невалидна, 
                        # сохраняем оригинальные строки и выводим ошибку
                        print(f"  Ошибка: не удалось исправить строки {i+1}-{i+2}")
                        print(f"    Строка {i+1}: {current_line}")
                        print(f"    Строка {i+2}: {next_line}")
                        fixed_lines.append(current_line)
                        i += 1
                else:
                    # Если следующая строка валидна, сохраняем текущую как есть
                    fixed_lines.append(current_line)
                    i += 1
            else:
                # Если это последняя строка и она невалидна, сохраняем как есть
                fixed_lines.append(current_line)
                i += 1
        
        # Сохраняем исправленный файл
        fixed_filename = os.path.join(self.fixed_logs_dir, f"fixed_{os.path.basename(filepath)}")
        with open(fixed_filename, 'w', encoding='utf-8') as f:
            f.write('\n'.join(fixed_lines))
        
        print(f"  Исправленный файл сохранен: {fixed_filename}")
        return fixed_filename
    
    def fix_all_files(self):
        """Исправляет все файлы логов"""
        log_files = self.get_log_files()
        
        if not log_files:
            print(f"Файлы логов не найдены в папке {self.logs_dir}")
            return
        
        print(f"Найдено файлов логов: {len(log_files)}")
        
        for log_file in log_files:
            self.fix_log_file(log_file)
        
        print(f"Успешно исправлено файлов: {len(log_files)}")


def main():
    """Основная функция"""
    print("=== Improved Gym Tracker Log Fixer ===")
    print("Улучшенный скрипт для исправления разорванных строк в логах")
    print()
    
    fixer = ImprovedLogFixer()
    
    while True:
        print("Режимы работы:")
        print("1 - Исправить все файлы логов")
        print("2 - Выход")
        
        choice = input("\nВыберите режим (1-2): ").strip()
        
        if choice == '1':
            fixer.fix_all_files()
        elif choice == '2':
            print("Выход...")
            break
        else:
            print("Неверный выбор")


if __name__ == "__main__":
    main()