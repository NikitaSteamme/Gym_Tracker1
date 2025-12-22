# Troubleshooting Guide

## 🚨 Common Issues and Solutions

### 1. File Upload Problems

#### "Failed to open file for reading"
- **Cause**: File doesn't exist or SPIFFS corruption
- **Solution**: 
  - Check if file exists in `/data/` directory
  - Reformat SPIFFS if persistent: `SPIFFS.format()`
  - Ensure proper file validation during upload

#### BLE Upload Corruption
- **Cause**: Data packet loss or timing issues
- **Solution**:
  - Use smaller packet sizes (512 bytes max)
  - Add retry mechanism for failed uploads
  - Enable debug logging to monitor transfer

### 2. IMU Repetition Counting Issues

#### No Repetitions Detected
- **Check**: 
  - IMU calibration status
  - Exercise orientation (device placement)
  - Acceleration thresholds in workout file
- **Debug**: 
  - Enable serial output for IMU data
  - Monitor raw acceleration values
  - Adjust `devHigh`/`devLow` parameters

#### False Positives
- **Adjust**:
  - Increase `minRepMs` to filter quick movements
  - Lower sensitivity by adjusting thresholds
  - Increase `refractoryMs` to prevent double-counting

### 3. Device Rebooting

#### Random Reboots
- **Common Causes**:
  - Memory fragmentation
  - Stack overflow
  - Watchdog timer timeout
- **Prevention**:
  - Use `ESP.restart()` for controlled reboots
  - Monitor free heap memory
  - Avoid large stack allocations

### 4. Display Issues

#### Screen Flickering
- **Solution**: 
  - Ensure proper double buffering
  - Use `M5.Display.waitDisplay()` when needed
  - Limit screen update frequency

#### Text Not Displaying
- **Check**:
  - Font loading errors
  - Color contrast issues
  - Display buffer corruption

### 5. Sound Problems

#### No Audio Output
- **Check**:
  - Speaker connection
  - Volume settings
  - Audio file format compatibility

#### Distorted Audio
- **Solution**:
  - Check sample rate compatibility
  - Reduce audio file size
  - Use appropriate compression

## 🔧 Debugging Techniques

### Serial Monitoring
Enable detailed debug output by uncommenting in `Gym_Tracker.ino`:
```cpp
#define DEBUG_SERIAL 1
```

### Memory Monitoring
Add memory checks to critical sections:
```cpp
Serial.printf("Free heap: %d\n", ESP.getFreeHeap());
```

### IMU Data Logging
Temporarily enable to debug repetition counting:
```cpp
// In RepCounter.cpp update() method
Serial.printf("Accel: %.2f, State: %d, Count: %d\n", 
              currentAccel, state, repCount);
```

## 📊 Performance Optimization

### Memory Management
- **Heap Fragmentation**: Use `ESP.getFreeHeap()` monitoring
- **Stack Size**: Avoid large local variables
- **SPIFFS**: Regularly check filesystem health

### Power Management
- **Battery Life**: 
  - Reduce screen brightness
  - Implement sleep modes
  - Optimize update intervals

## 🛠️ Hardware Issues

### M5Stack Specific
- **Button Responsiveness**: Check button debouncing
- **IMU Calibration**: Perform device calibration on flat surface
- **Battery**: Monitor battery level and charging status

### Connectivity
- **BLE Range**: Typically 10-30 meters line-of-sight
- **Interference**: Avoid crowded 2.4GHz environments

## 🎯 Calibration Procedures

### IMU Calibration
1. Place device on flat, stable surface
2. Run calibration routine (if available)
3. Verify acceleration readings:
   - Z-axis: ~1.0g (gravity)
   - X/Y axes: ~0.0g

### Exercise-Specific Calibration
1. Perform the exercise normally
2. Monitor serial output for acceleration peaks
3. Adjust `devHigh` and `devLow` accordingly
4. Test repetition counting accuracy

## 🔄 Recovery Procedures

### Factory Reset
To completely reset the device:
1. Format SPIFFS: `SPIFFS.format()`
2. Clear all workout files
3. Restart device

### Firmware Recovery
If device becomes unresponsive:
1. Enter bootloader mode (hold power + reset)
2. Reflash firmware via USB
3. Restore configuration files

## 📝 Log Analysis

### Common Error Patterns
- **CRC Errors**: Data corruption during transfer
- **Out of Memory**: Need to optimize memory usage
- **Watchdog Timeouts**: Code taking too long in loops

### Performance Metrics to Monitor
- Free heap memory
- Loop execution time
- IMU sampling rate
- Screen refresh rate

## 🆘 Emergency Procedures

### Device Not Responding
1. **Soft Reset**: Press reset button
2. **Hard Reset**: Hold power button 10 seconds
3. **Recovery Mode**: USB reflash if needed

### Data Loss Prevention
- Regular backups of workout files
- Export configurations via BLE
- Maintain multiple workout versions

## 🔍 Advanced Debugging

### Heap Analysis
Use ESP32-specific tools:
```cpp
#include <esp_heap_trace.h>
// Enable heap tracing for memory leak detection
```

### Task Monitoring
Monitor FreeRTOS tasks:
```cpp
// Get task information
vTaskList(taskList);
```

### Interrupt Debugging
Check for interrupt conflicts and priorities.

---

**Note**: Always keep serial monitoring active during development to catch issues early. Regular testing with different workout scenarios helps identify edge cases.