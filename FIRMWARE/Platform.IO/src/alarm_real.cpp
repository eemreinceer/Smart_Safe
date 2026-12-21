#include "config.h"

#if !SIMULATION_MODE

#include <Arduino.h>
#include "alarm.h"
#include <DFRobotDFPlayerMini.h>
#include <HardwareSerial.h>

// RX=-1 → bağlı değil, sadece TX kullanılıyor
HardwareSerial dfSerial(1);
DFRobotDFPlayerMini dfplayer;
static SemaphoreHandle_t alarmMutex = NULL;

void initAlarm()
{
    alarmMutex = xSemaphoreCreateMutex();
    if (alarmMutex == NULL)
    {
        Serial.println("[ALARM] Mutex olusturulamadi; ses devre disi");
        return;
    }
    // RX pini -1 → bağlı değil
    dfSerial.begin(9600, SERIAL_8N1, -1, DF_TX);

    // ACK=false → DFPlayer'dan yanıt bekleme (RX hattı olmadığı için)
    if (!dfplayer.begin(dfSerial, false))
        Serial.println("[ALARM] ❌ DFPlayer başlatılamadı");
    else
    {
        dfplayer.volume(DF_ALARM_VOLUME);
        Serial.println("[ALARM] TX hazir; tek yonlu UART ile modul/SD dogrulanamaz");
    }
}

void triggerAlarm()
{
    Serial.println("[ALARM] 🚨 Alarm tetiklendi!");
    if (alarmMutex && xSemaphoreTake(alarmMutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
        dfplayer.playMp3Folder(DF_ALARM_TRACK); // /mp3/0001.mp3
        xSemaphoreGive(alarmMutex);
    }
}

void stopAlarm()
{
    if (alarmMutex && xSemaphoreTake(alarmMutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
        dfplayer.stop();
        xSemaphoreGive(alarmMutex);
    }
    Serial.println("[ALARM] Alarm durduruldu");
}

#endif
