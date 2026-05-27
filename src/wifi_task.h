#pragma once

#include "shared.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

void wifiTaskStart(QueueHandle_t signalQueue, QueueHandle_t audioCmdQueue);
bool wifiIsActive();
