#pragma once

// Starts the runtime FreeRTOS tasks after hardware and queues are initialized.
// Restarts the ESP32 in the safe locked state if any task cannot be created.
void startRuntimeTasks();

// Wakes taskCloud immediately when lock/alarm/learn state changes.
void notifyCloudUrgent();
