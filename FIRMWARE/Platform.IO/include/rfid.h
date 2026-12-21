#ifndef RFID_H
#define RFID_H

#include <stddef.h>
#include <stdint.h>

void initRFID();
// 1: UID, -1: olay yok, -2: okunamayan/geçersiz hedef.
int  readRFID(char* outCardInfo, size_t outCardInfoSize, uint32_t& fieldSession);

#endif
