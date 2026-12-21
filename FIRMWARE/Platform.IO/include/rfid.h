#ifndef RFID_H
#define RFID_H

#include <stddef.h>

void initRFID();
int  readRFID(char* outCardInfo = nullptr, size_t outCardInfoSize = 0);

#endif
