# Workout File Format Specification

## 📋 Overview

Workout files are JSON configuration files that define exercise routines for the Gym Tracker application. These files are stored in the `data/` directory and loaded by the application at runtime.

## 🏗️ Basic Structure

```json
{
  "title": "Workout Name",
  "restBetweenExercisesSec": 60,
  "exercises": [
    {
      // Exercise 1 definition
    },
    {
      // Exercise 2 definition
    }
  ]
}
```

## 📊 Field Definitions

### Root Level Fields
| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `title` | String | Yes | Display name of the workout |
| `restBetweenExercisesSec` | Integer | Yes | Rest time between exercises (seconds) |
| `exercises` | Array | Yes | List of exercise objects |

### Exercise Object Fields
| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `name` | String | Yes | Exercise display name |
| `type` | String | Yes | `"imu"`, `"cardio"`, or `"timed"` |
| `sets` | Integer | Yes | Number of sets |
| `reps` | String | Conditional* | Repetitions per set or "MAX" |
| `restBetweenRepsSec` | Integer | IMU only | Rest between repetitions |
| `restAfterSetSec` | Integer | Yes | Rest after completing a set |
| `inactivityTimeoutMs` | Integer | IMU only | Timeout for MAX reps mode |
| `durationSec` | Integer | Cardio only | Duration for cardio exercises |
| `repDurationSec` | Integer | Timed only | Duration of each repetition hold (seconds) |
| `imuParams` | Object | IMU only | IMU configuration parameters |

*`reps` is required for IMU exercises, optional for cardio

## 🎯 IMU Exercise Example

```json
{
  "name": "Barbell Squats",
  "type": "imu",
  "sets": 4,
  "reps": "10",
  "restBetweenRepsSec": 3,
  "restAfterSetSec": 90,
  "inactivityTimeoutMs": 45000,
  "imuParams": {
    "devHigh": 1.8,
    "devLow": -1.2,
    "minRepMs": 1000,
    "maxRepMs": 3500,
    "refractoryMs": 600
  }
}
```

## 🏃 Cardio Exercise Example

```json
{
  "name": "Running",
  "type": "cardio",
  "sets": 2,
  "durationSec": 300,
  "restAfterSetSec": 120
}
```

## ⏱️ Timed Exercise Example

```json
{
  "name": "Kegels",
  "type": "timed",
  "sets": 3,
  "reps": "10",
  "restAfterSetSec": 60,
  "repDurationSec": 5,
  "restAfterRepSec": 3
}
```

## ⚙️ IMU Parameters Explained

### `devHigh` and `devLow`
- **Purpose**: Acceleration thresholds for repetition detection
- **Values**: Typically between -3.0 and 3.0 (gravity units)
- **Adjustment**: 
  - Increase `devHigh` to make detection less sensitive
  - Decrease `devLow` to detect deeper movements
  - Example: Squats might use `devHigh: 1.5, devLow: -1.5`

### `minRepMs` and `maxRepMs`
- **Purpose**: Valid repetition duration range
- **Values**: Milliseconds (500-5000 typical)
- **Adjustment**:
  - `minRepMs`: Prevent false positives from quick shakes
  - `maxRepMs`: Prevent slow movements from being counted
  - Example: `minRepMs: 800, maxRepMs: 3000`

### `refractoryMs`
- **Purpose**: Cooldown period between repetitions
- **Values**: Milliseconds (200-1000 typical)
- **Adjustment**: Prevents double-counting of single repetitions

## 🎮 Exercise Type Detection

The application automatically selects the best IMU axis based on exercise name patterns:

- **Vertical movements** (Squat, Press): Uses Z-axis (gravity reference)
- **Horizontal movements** (Raise, Fly): Uses Y-axis (side-to-side)
- **Default**: Z-axis

## 🔧 Calibration Guide

### Finding Optimal Parameters
1. **Start with defaults**: `devHigh: 1.5, devLow: -1.5`
2. **Perform the exercise** while monitoring serial output
3. **Adjust thresholds** based on observed acceleration values
4. **Test repetition counting** accuracy
5. **Fine-tune timing** parameters

### Common Exercise Settings

| Exercise | devHigh | devLow | minRepMs | maxRepMs |
|----------|---------|--------|----------|----------|
| Squats | 1.5-2.0 | -1.5 to -2.0 | 1000 | 3000 |
| Bench Press | 1.2-1.8 | -1.0 to -1.5 | 800 | 2500 |
| Shoulder Press | 1.5-2.0 | -1.2 to -1.8 | 800 | 2800 |
| Bicep Curls | 1.0-1.5 | -0.8 to -1.2 | 600 | 2000 |
| Lateral Raises | 0.8-1.2 | -0.6 to -1.0 | 500 | 1800 |

## 🚫 Validation Rules

The application validates workout files with these rules:

1. **Required fields** must be present
2. **Exercise types** must be "imu", "cardio", or "timed"
3. **IMU exercises** must have `reps` field
4. **Cardio exercises** must have `durationSec` field
5. **Timed exercises** must have `repDurationSec` field
5. **IMU parameters** must be valid numbers
6. **Array sizes** must be reasonable (prevents memory issues)

## 💾 File Management

### Storage Location
- Files are stored in SPIFFS filesystem
- Path: `/data/filename.json`
- Maximum file size: ~1.5KB recommended

### BLE Upload
- Files can be uploaded via Bluetooth UART service
- Automatic validation during upload
- Invalid files are rejected with error messages

## 🎨 Naming Conventions

### Exercise Names
Use descriptive names that help with axis selection:
- `Barbell Squats` (Z-axis)
- `Dumbbell Lateral Raises` (Y-axis) 
- `Bench Press` (Z-axis)
- `Bicep Curls` (Z-axis)

### Workout Names
Keep workout titles concise but descriptive:
- `Full Body Workout`
- `Upper Body Strength`
- `Leg Day Routine`
- `Cardio Conditioning`

## 🔄 Version Compatibility

This format is compatible with Gym Tracker v1.0+. Future versions will maintain backward compatibility where possible.

---

**Note**: Always test new workout configurations thoroughly before relying on them for actual training sessions.