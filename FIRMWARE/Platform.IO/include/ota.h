#ifndef OTA_H
#define OTA_H

void initOTA();
void handleOTA();
void otaEnableMode();
void otaDisableModeAndRestart();
bool otaIsUpdating();
bool otaIsModeActive();

#endif
