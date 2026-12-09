#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// Pad numbers (int, 0 = lowest) of every new touch go into this queue
extern QueueHandle_t strum_queue;

void strumplate_init(void);
void strumplate_task(void *arg);
