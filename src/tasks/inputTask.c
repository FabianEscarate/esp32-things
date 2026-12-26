#include <stdio.h>
#include <inputTask.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <string.h>

static const char *TAG = "taskOne";

void inputTask(void *pvParameters)
{
  ESP_LOGI(TAG, "start task");
  QueueHandle_t queue = (QueueHandle_t)pvParameters;

  char message[30];

  while (1)
  {
    if (fgets(message, sizeof(message), stdin) != NULL)
    {
      message[strcspn(message, "\r\n")] = '\0';
      if (message[0] == '\0')
        continue;
      if (xQueueSend(queue, &message, pdMS_TO_TICKS(500)) == pdPASS)
      {
        printf("message sended \n");
      }
    }
  }
}