#!/usr/bin/env python3
"""
Скрипт для извлечения логов упражнений с устройства Gym Tracker через серийный порт
"""

import serial
import time
import os
import sys
from datetime import datetime
import glob


class LogExtractor:
    def __init__(self, port=None, baudrate=115200, timeout=2):
        self.port = port
        self.baudrate = baudrate
        self.timeout = timeout
        self.ser = None
        self.output_dir = "gym_logs"
        
        # Создаем папку для логов
        if not os.path.exists(self.output_dir):
            os.makedirs(self.output_dir)
    
    def find_serial_port(self):
        """Автоматически находит доступный COM порт"""
        if sys.platform.startswith('win'):
            ports = ['COM%s' % (i + 1) for i in range(256)]
        elif sys.platform.startswith('linux') or sys.platform.startswith('cygwin'):
            ports = glob.glob('/dev/tty[A-Za-z]*')
        elif sys.platform.startswith('darwin'):
            ports = glob.glob('/dev/tty.*')
        else:
            raise EnvironmentError('Неподдерживаемая платформа')
        
        for port in ports:
            try:
                s = serial.Serial(port)
                s.close()
                print(f"Найден порт: {port}")
                return port
            except (OSError, serial.SerialException):
                continue
        
        return None
    
    def connect(self):
        """Подключается к устройству"""
        if not self.port:
            self.port = self.find_serial_port()
            if not self.port:
                print("Не удалось найти доступный COM порт")
                return False
        
        try:
            self.ser = serial.Serial(
                port=self.port,
                baudrate=self.baudrate,
                timeout=self.timeout,
                parity=serial.PARITY_NONE,
                stopbits=serial.STOPBITS_ONE,
                bytesize=serial.EIGHTBITS
            )
            print(f"Успешно подключились к {self.port}")
            return True
        except serial.SerialException as e:
            print(f"Ошибка подключения к {self.port}: {e}")
            if "Access is denied" in str(e):
                print("Порт занят другой программой. Закройте Arduino IDE, монитор порта или другие программы, использующие этот порт.")
            return False
    
    def send_command(self, command, wait_time=1):
        """Отправляет команду устройству и возвращает ответ"""
        if not self.ser:
            print("Нет подключения к устройству")
            return None
        
        try:
            # Очищаем буфер
            self.ser.reset_input_buffer()
            
            # Отправляем команду
            full_command = command + '\n'
            self.ser.write(full_command.encode('utf-8'))
            
            # Ждем ответа
            time.sleep(wait_time)
            
            # Читаем ответ
            response = ""
            while self.ser.in_waiting > 0:
                line = self.ser.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    response += line + "\n"
            
            return response.strip()
        except Exception as e:
            print(f"Ошибка при отправке команды: {e}")
            return None
    
    def list_log_files(self):
        """Получает список файлов логов на устройстве"""
        print("Получение списка файлов логов...")
        
        # Отправляем команду LIST_LOGS
        response = self.send_command("LIST_LOGS", wait_time=2)
        
        if response and "FAIL" not in response:
            print("Файлы на устройстве:")
            print(response)
            return response
        else:
            print(f"Не удалось получить список файлов. Ответ: {response}")
            return None
    
    def download_log_file(self, filename):
        """Скачивает конкретный файл лога"""
        print(f"Скачивание файла: {filename}")
        
        # Отправляем команду DOWNLOAD
        response = self.send_command(f"DOWNLOAD {filename}", wait_time=3)
        
        if response and "FAIL" not in response:
            # Сохраняем файл локально
            local_filename = os.path.join(self.output_dir, filename)
            with open(local_filename, 'w', encoding='utf-8') as f:
                f.write(response)
            
            print(f"Файл сохранен: {local_filename}")
            return True
        else:
            print(f"Не удалось скачать файл: {filename}. Ответ: {response}")
            return False
    
    def download_all_logs(self):
        """Скачивает все файлы логов"""
        print("Начинаем скачивание всех логов...")
        
        # Получаем список файлов
        files_response = self.list_log_files()
        if not files_response:
            return False
        
        # Парсим список файлов (формат: "log_31281.txt (4733 bytes)")
        files = []
        for line in files_response.split('\n'):
            if line.strip() and not line.startswith('FAIL'):
                # Извлекаем имя файла до первого пробела
                filename = line.split(' ')[0].strip()
                if filename.endswith('.txt'):
                    files.append(filename)
        
        if not files:
            print("Файлы логов не найдены")
            return False
        
        print(f"Найдено файлов: {len(files)}")
        
        # Скачиваем каждый файл
        success_count = 0
        for filename in files:
            if self.download_log_file(filename):
                success_count += 1
        
        print(f"Успешно скачано файлов: {success_count}/{len(files)}")
        return success_count > 0
    
    def clear_logs_on_device(self):
        """Очищает логи на устройстве"""
        print("Очистка логов на устройстве...")
        
        response = self.send_command("CLEAR_LOGS", wait_time=2)
        
        if response:
            print("Логи очищены на устройстве")
            return True
        else:
            print("Не удалось очистить логи")
            return False
    
    def disconnect(self):
        """Закрывает соединение"""
        if self.ser:
            self.ser.close()
            print("Соединение закрыто")


def main():
    """Основная функция"""
    print("=== Gym Tracker Log Extractor ===")
    print("Скрипт для извлечения логов упражнений")
    print()
    
    # Создаем экстрактор для поиска портов
    extractor = LogExtractor()
    
    # Находим все доступные порты
    print("Поиск доступных COM портов...")
    available_ports = []
    if sys.platform.startswith('win'):
        ports = ['COM%s' % (i + 1) for i in range(256)]
    else:
        ports = glob.glob('/dev/tty[A-Za-z]*')
    
    for port in ports:
        try:
            s = serial.Serial(port)
            s.close()
            available_ports.append(port)
        except (OSError, serial.SerialException):
            continue
    
    print("Доступные порты:")
    for i, port in enumerate(available_ports, 1):
        print(f"{i} - {port}")
    
    # Спрашиваем выбор порта
    while True:
        try:
            if available_ports:
                choice = input(f"\nВыберите порт (1-{len(available_ports)}) или введите порт вручную (например COM7): ").strip()
            else:
                choice = input("\nВведите COM порт (например COM7): ").strip()
            
            if not choice:
                continue
            
            # Если введено число и есть доступные порты - выбираем из списка
            if choice.isdigit() and available_ports:
                port_index = int(choice) - 1
                if 0 <= port_index < len(available_ports):
                    selected_port = available_ports[port_index]
                    break
                else:
                    print(f"Неверный выбор. Введите число от 1 до {len(available_ports)}")
            else:
                # Если введен текст - используем как порт
                selected_port = choice.upper()
                # Позволяем использовать любой порт, даже если он не найден автоматически
                break
        except ValueError:
            print("Введите число или название порта")
    
    # Создаем экстрактор с выбранным портом
    extractor = LogExtractor(port=selected_port)
    
    # Подключаемся к устройству
    if not extractor.connect():
        print("Не удалось подключиться к устройству")
        return
    
    try:
        while True:
            print("\nДоступные команды:")
            print("1 - Список файлов логов")
            print("2 - Скачать все логи")
            print("3 - Очистить логи на устройстве")
            print("4 - Выход")
            
            choice = input("\nВыберите команду (1-4): ").strip()
            
            if choice == '1':
                extractor.list_log_files()
            elif choice == '2':
                extractor.download_all_logs()
            elif choice == '3':
                confirm = input("Вы уверены, что хотите очистить логи на устройстве? (y/n): ")
                if confirm.lower() == 'y':
                    extractor.clear_logs_on_device()
            elif choice == '4':
                print("Выход...")
                break
            else:
                print("Неверная команда")
    
    except KeyboardInterrupt:
        print("\nПрервано пользователем")
    finally:
        extractor.disconnect()


if __name__ == "__main__":
    main()