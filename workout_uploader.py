#!/usr/bin/env python3
"""
Workout Uploader for Gym Tracker Device
Uploads workout files from local data folder to device via UART
"""

import serial
import serial.tools.list_ports
import os
import json
import time
import sys
import threading
from tqdm import tqdm

class WorkoutUploader:
    def __init__(self):
        self.serial_port = None
        self.baud_rate = 115200
        self.data_folder = "data"
        
    def list_available_ports(self):
        """List available COM ports"""
        ports = serial.tools.list_ports.comports()
        if not ports:
            print("No COM ports found!")
            return []
        
        print("Available COM ports:")
        for i, port in enumerate(ports):
            print(f"  {i+1}. {port.device} - {port.description}")
        return ports
    
    def connect_to_port(self, port_name):
        """Connect to specified COM port"""
        try:
            self.serial_port = serial.Serial(
                port=port_name,
                baudrate=self.baud_rate,
                timeout=2,
                write_timeout=2
            )
            print(f"Connected to {port_name}")
            return True
        except Exception as e:
            print(f"Error connecting to {port_name}: {e}")
            return False
    
    def send_command(self, command, wait_for_response=True):
        """Send command to device and wait for response"""
        if not self.serial_port:
            print("Not connected to any port!")
            return None
        
        try:
            # Clear input buffer
            self.serial_port.reset_input_buffer()
            
            # Send command
            full_command = command + '\n'
            self.serial_port.write(full_command.encode('utf-8'))
            print(f"Sent: {command}")
            
            if not wait_for_response:
                return "SENT"
            
            # Wait for response
            time.sleep(0.5)
            response = ""
            start_time = time.time()
            
            while time.time() - start_time < 10:  # 10 second timeout for upload
                if self.serial_port.in_waiting > 0:
                    line = self.serial_port.readline().decode('utf-8', errors='ignore').strip()
                    if line:
                        print(f"Received: {line}")
                        response += line + "\n"
                        # Check for completion indicators
                        if "OK" in line or "ERROR" in line or "READY" in line or "FAIL" in line:
                            break
                time.sleep(0.1)
            
            return response
            
        except Exception as e:
            print(f"Error sending command: {e}")
            return None
    
    def list_local_workouts(self):
        """List available workout files in data folder"""
        if not os.path.exists(self.data_folder):
            print(f"Data folder '{self.data_folder}' not found!")
            return []
        
        workout_files = []
        for file in os.listdir(self.data_folder):
            if file.endswith('.json'):
                workout_files.append(file)
        
        if not workout_files:
            print(f"No workout files found in '{self.data_folder}'")
            return []
        
        print("Available workout files:")
        for i, file in enumerate(workout_files):
            # Try to read title from JSON
            try:
                with open(os.path.join(self.data_folder, file), 'r', encoding='utf-8') as f:
                    workout_data = json.load(f)
                    title = workout_data.get('title', 'Unknown')
                    print(f"  {i+1}. {file} - {title}")
            except:
                print(f"  {i+1}. {file}")
        
        return workout_files
    
    def upload_workout_file(self, filename):
        """Upload workout file to device"""
        filepath = os.path.join(self.data_folder, filename)
        
        if not os.path.exists(filepath):
            print(f"File {filepath} not found!")
            return False
        
        try:
            # Read workout file
            with open(filepath, 'r', encoding='utf-8') as f:
                workout_content = f.read().strip()
            
            # Validate JSON
            json.loads(workout_content)
            
            print(f"Uploading workout: {filename}")
            print(f"File size: {len(workout_content)} bytes")
            
            # Start upload
            response = self.send_command(f"UPLOAD_START {filename}")
            if not response or "READY" not in response:
                print("Device not ready for upload")
                return False
            
            # Send the entire file content at once for reliability
            print("Uploading file content...")
            
            # Send file content line by line with proper delays
            lines = workout_content.split('\n')
            total_lines = len(lines)
            
            # Use tqdm for progress bar
            from tqdm import tqdm
            progress_bar = tqdm(total=total_lines, desc="Lines", unit="line")
            
            for line_num, line in enumerate(lines, 1):
                line = line.strip()
                if line:  # Skip empty lines
                    # Send line with proper encoding
                    full_command = line + '\n'
                    self.serial_port.write(full_command.encode('utf-8'))
                    
                    # Wait for device to process the line
                    # Read any ACK messages from device
                    time.sleep(0.05)  # 50ms delay per line for reliability
                    
                    # Check for ACK messages
                    start_time = time.time()
                    while time.time() - start_time < 0.1:  # 100ms timeout for ACK
                        if self.serial_port.in_waiting > 0:
                            ack_line = self.serial_port.readline().decode('utf-8', errors='ignore').strip()
                            if ack_line and "ACK:" in ack_line:
                                print(f"  Received: {ack_line}")
                
                # Update progress
                progress_bar.update(1)
            
            # Close progress bar
            progress_bar.close()
            
            # End upload and wait for confirmation
            print("Finalizing upload...")
            response = self.send_command("UPLOAD_END")
            if response and "OK" in response:
                print(f"✅ Successfully uploaded {filename}")
                return True
            else:
                print(f"❌ Upload failed for {filename}")
                print(f"Device response: {response}")
                return False
                
        except json.JSONDecodeError:
            print(f"❌ Invalid JSON in file {filename}")
            return False
        except Exception as e:
            print(f"❌ Error uploading file: {e}")
            return False
    
    def list_device_files(self):
        """List files on device (if supported)"""
        print("Listing files on device...")
        # Note: This depends on device implementation
        # You might need to implement specific commands for file listing
        pass
    
    def delete_workout_file(self, filename):
        """Delete workout file from device"""
        response = self.send_command(f"DELETE {filename}")
        if response and "OK" in response:
            print(f"Successfully deleted {filename}")
            return True
        else:
            print(f"Failed to delete {filename}")
            return False
    
    def download_workout_file(self, filename):
        """Download workout file from device"""
        print(f"Downloading {filename} from device...")
        response = self.send_command(f"DOWNLOAD {filename}")
        if response:
            # Save downloaded content
            download_folder = "downloaded_workouts"
            os.makedirs(download_folder, exist_ok=True)
            
            filepath = os.path.join(download_folder, filename)
            with open(filepath, 'w', encoding='utf-8') as f:
                f.write(response)
            
            print(f"Downloaded to {filepath}")
            return True
        else:
            print(f"Failed to download {filename}")
            return False
    
    def interactive_mode(self):
        """Interactive mode for workout uploader"""
        print("=== Gym Tracker Workout Uploader ===")
        
        # List available ports
        ports = self.list_available_ports()
        if not ports:
            return
        
        # Select port
        try:
            port_choice = int(input("Select COM port (number): ")) - 1
            if port_choice < 0 or port_choice >= len(ports):
                print("Invalid port selection!")
                return
            port_name = ports[port_choice].device
        except (ValueError, IndexError):
            print("Invalid input!")
            return
        
        # Connect to port
        if not self.connect_to_port(port_name):
            return
        
        try:
            while True:
                print("\n=== Main Menu ===")
                print("1. List local workouts")
                print("2. Upload workout")
                print("3. Download workout from device")
                print("4. Delete workout from device")
                print("5. Exit")
                
                choice = input("Select option: ").strip()
                
                if choice == "1":
                    self.list_local_workouts()
                
                elif choice == "2":
                    workouts = self.list_local_workouts()
                    if workouts:
                        try:
                            workout_choice = int(input("Select workout to upload (number): ")) - 1
                            if 0 <= workout_choice < len(workouts):
                                self.upload_workout_file(workouts[workout_choice])
                            else:
                                print("Invalid selection!")
                        except ValueError:
                            print("Invalid input!")
                
                elif choice == "3":
                    filename = input("Enter filename to download: ").strip()
                    if filename:
                        self.download_workout_file(filename)
                
                elif choice == "4":
                    filename = input("Enter filename to delete: ").strip()
                    if filename:
                        self.delete_workout_file(filename)
                
                elif choice == "5":
                    print("Exiting...")
                    break
                
                else:
                    print("Invalid option!")
        
        finally:
            if self.serial_port:
                self.serial_port.close()
                print("Serial port closed")

def main():
    uploader = WorkoutUploader()
    
    # Check for command line arguments
    if len(sys.argv) > 1:
        if sys.argv[1] == "list":
            uploader.list_local_workouts()
        elif sys.argv[1] == "ports":
            uploader.list_available_ports()
        else:
            print("Usage:")
            print("  python workout_uploader.py           - Interactive mode")
            print("  python workout_uploader.py list      - List local workouts")
            print("  python workout_uploader.py ports     - List available COM ports")
    else:
        uploader.interactive_mode()

if __name__ == "__main__":
    main()