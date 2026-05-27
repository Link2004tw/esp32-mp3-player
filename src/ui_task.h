#pragma once

#include "shared.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

void uiTaskStart(QueueHandle_t audioCmdQueue, QueueHandle_t endQueue, QueueHandle_t wifiSignalQueue);
