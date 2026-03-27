#ifndef BLEFILEMANAGER_H
#define BLEFILEMANAGER_H

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>

extern bool isBleActive;
extern BLEServer *pServer;
extern BLEService *pService;
extern BLECharacteristic *pCharacteristic;
extern BLECharacteristic *pTxCharacteristic;

void setupBle();
void handleUartCommand();
void toggleBle();
void updateWorkoutList();
void sendBleEvent(const char* json);

#endif