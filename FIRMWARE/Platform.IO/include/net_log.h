#pragma once

#include <stddef.h>

void initNetLog();
void handleNetLog();
void pauseNetLog(bool paused);
size_t netLogCopyRecent(char* outBuf, size_t maxLen);
