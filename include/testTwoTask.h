#ifndef testTwoTask_h
#define testTwoTask_h

#include <freertos/FreeRTOS.h>
#include <ledBoard.h>

typedef struct
{
  QueueHandle_t queue;
  LedBoard *color_led;
} pvParameterTaskTwo;


void ledTask(void *pvParameters);

#endif