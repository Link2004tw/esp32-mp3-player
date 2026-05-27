#pragma once

#include <stdint.h>

bool loggerInit();
bool loggerAppend(const char* track, const char* artist, const char* playlist,
                  uint32_t duration_played, uint32_t track_duration, bool skipped);
const char* loggerPath();
