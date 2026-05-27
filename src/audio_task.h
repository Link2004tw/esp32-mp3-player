#pragma once

#include "shared.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

void audioTaskStart(QueueHandle_t cmdQueue, QueueHandle_t endQueue);
bool audioPlayCurrent();
void audioGetMetadata(char* title, size_t titleLen, char* artist, size_t artistLen);
float audioGetProgress();
uint8_t audioGetVolume();
uint32_t audioGetTrackDuration();
uint32_t audioGetElapsed();
const char* audioGetCurrentFilename();
