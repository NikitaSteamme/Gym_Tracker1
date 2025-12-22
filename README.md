# Gym Tracker - M5Stack Fitness Application

A comprehensive fitness tracking application for M5Stack devices that tracks workouts, counts repetitions using IMU data, and provides Bluetooth file management capabilities.

## 📋 Features

### Core Functionality
- **Workout Management**: Load and execute predefined workout routines from JSON files
- **IMU Repetition Counting**: Automatic repetition detection using accelerometer data
- **Multiple Exercise Types**: Support for both IMU-based and cardio/timed exercises
- **Real-time Display**: Live workout statistics and progress tracking
- **Audio Feedback**: Sound notifications for repetitions, set completion, and state changes

### User Interface
- **Interactive Menu System**: Navigate through workouts and settings
- **Battery Status**: Real-time battery level monitoring with visual indicator
- **State-based Display**: Different screens for each application state
- **Double Buffering**: Reduced screen flickering for smoother UI

### Bluetooth Connectivity
- **BLE File Management**: Upload and manage workout files via Bluetooth
- **UART Service**: Serial communication for file transfers
- **Connection Management**: Robust BLE connection handling with status indicators

### Advanced Features
- **Pause Functionality**: Temporarily pause exercises with button A
- **Smart Axis Selection**: Automatic IMU axis selection based on exercise type
- **Configurable Parameters**: Customizable IMU thresholds and timing parameters
- **File Validation**: JSON schema validation for workout files

## 🏗️ Architecture

### File Structure
```
Gym_Tracker/
├── Gym_Tracker.ino      # Main application file
├── BLEFileManager.h/cpp # Bluetooth file management
├── DisplayManager.h/cpp # UI rendering and state management
├── SoundManager.h/cpp   # Audio feedback system
├── RepCounter.h/cpp     # IMU repetition counting algorithm
├── Workout.h/cpp        # Workout data structures and loading
├── Globals.h           # Global variables and state definitions
└── data/               # Workout configuration files
    ├── breast_biceps.json
    └── legs_shoulders.json
```

### Application States
The application uses a state machine with the following states:
- `STATE_MAIN_MENU`: Main selection screen
- `STATE_BLE_MANAGER`: Bluetooth file management
- `STATE_WORKOUT_SELECTED`: Workout preview screen
- `STATE_EXERCISE_READY`: Exercise preparation screen
- `STATE_EXERCISE_ACTIVE`: Active exercise execution
- `STATE_EXERCISE_PAUSED`: Paused exercise state
- `STATE_REST`: Rest period between sets/exercises

## 🎮 Controls

### Button Mapping
- **Button A (Short press)**: 
  - Main Menu: Select item/Start BLE manager
  - BLE Manager: Toggle Bluetooth
  - Exercise Ready: Start exercise
  - Exercise Active: Pause exercise
  - Exercise Paused: Resume exercise

- **Button B**: 
  - Main Menu: Navigate menu items
  - BLE Manager: Return to main menu
  - Exercise Ready: Cancel workout
  - Exercise Paused (Long press 2s): Exit to main menu

## 📊 Workout File Format

Workout files are JSON formatted and stored in the `data/` directory. Example structure:

```json
{
  "title": "Legs & Shoulders",
  "restBetweenExercisesSec": 60,
  "exercises": [
    {
      "name": "Squats",
      "type": "imu",
      "sets": 3,
      "reps": "12",
      "restBetweenRepsSec": 2,
      "restAfterSetSec": 60,
      "inactivityTimeoutMs": 30000,
      "imuParams": {
        "devHigh": 1.5,
        "devLow": -1.5,
        "minRepMs": 800,
        "maxRepMs": 3000,
        "refractoryMs": 500
      }
    },
    {
      "name": "Running",
      "type": "cardio",
      "sets": 2,
      "durationSec": 300,
      "restAfterSetSec": 120
    }
  ]
}
```

### IMU Parameters Explanation
- `devHigh`: Upper threshold for repetition detection
- `devLow`: Lower threshold for repetition detection  
- `minRepMs`: Minimum repetition duration (milliseconds)
- `maxRepMs`: Maximum repetition duration (milliseconds)
- `refractoryMs`: Cooldown period between repetitions

## 🔧 Installation & Setup

### Prerequisites
- M5Stack Core2 device
- Arduino IDE with ESP32 support
- M5Unified library
- ArduinoJson library
- BLE library for ESP32

### Upload Process
1. **Code Upload**: Compile and upload the main sketch
2. **Data Upload**: Use "ESP32 Sketch Data Upload" tool to upload JSON files to SPIFFS
3. **Calibration**: Adjust IMU parameters in JSON files for optimal repetition detection

### BLE File Management
1. Enable BLE Manager from main menu
2. Connect using a BLE terminal app (e.g., nRF Connect)
3. Send workout files via UART service
4. Files are automatically validated and stored in SPIFFS

## 🎯 Usage

### Starting a Workout
1. Power on the M5Stack device
2. Select a workout from the main menu
3. Review exercise details on the preview screen
4. Press Button A to start each exercise
5. Follow audio and visual cues for repetitions and rest periods

### Pause Functionality
- During any exercise, press Button A to pause
- Screen displays current progress and pause instructions
- Press Button A again to resume
- Hold Button B for 2 seconds to exit to main menu

### Repetition Counting
- The IMU automatically detects movements based on configured thresholds
- Different axes are selected based on exercise type:
  - Vertical movements (squats, presses): Z-axis
  - Horizontal movements (raises): Y-axis
  - Default: Z-axis

## 🔄 State Transitions

```
MAIN_MENU → BLE_MANAGER (Button A on BLE option)
MAIN_MENU → WORKOUT_SELECTED (Button A on workout)
WORKOUT_SELECTED → EXERCISE_READY (Button A)
EXERCISE_READY → EXERCISE_ACTIVE (Button A)
EXERCISE_ACTIVE → EXERCISE_PAUSED (Button A)
EXERCISE_PAUSED → EXERCISE_ACTIVE (Button A)
EXERCISE_PAUSED → MAIN_MENU (Button B long press)
EXERCISE_ACTIVE → REST (set completion)
REST → EXERCISE_READY (rest period complete)
```

## 🎵 Sound Feedback

- **Rep Complete**: Short beep (1000Hz, 200ms)
- **Set Complete**: Double beep (1000Hz, 200ms × 2)
- **Rest End**: Triple beep pattern
- **Pause**: Double low beep (800Hz, 300ms × 2)
- **Resume**: Rising tone (1200Hz → 1400Hz)
- **Menu Exit**: Descending tone (600Hz → 400Hz)

## 🐛 Troubleshooting

### Common Issues
1. **File Not Found**: Ensure data files are uploaded to SPIFFS
2. **IMU Not Detecting**: Adjust thresholds in JSON configuration
3. **BLE Connection Issues**: Restart BLE service from manager
4. **Screen Flickering**: Double buffering is automatically applied

### Debugging
- Serial monitor output at 115200 baud
- Accelerometer data debugging available in exercise active state
- BLE service debugging through serial output

## 📈 Performance Optimization

- Memory management optimized for ESP32 constraints
- SPIFFS file operations with proper error handling
- BLE data transfer with corruption detection
- IMU data processing with low-pass filtering

## 🔮 Future Enhancements

- Cloud synchronization of workout data
- Personal records and history tracking
- Custom workout creation interface
- Social features and sharing
- Advanced analytics and progress reports

## 📄 License

This project is open source and available under the MIT License.

## 🤝 Contributing

Contributions are welcome! Please feel free to submit pull requests or open issues for bugs and feature requests.

---

**Note**: This application is designed for fitness enthusiasts and requires proper exercise form for accurate repetition counting. Always consult with a fitness professional before starting new workout routines.