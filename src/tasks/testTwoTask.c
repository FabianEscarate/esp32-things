#include <testTwoTask.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdint.h>
#include <strings.h>
#include <ledBoard.h>

static const char *TAG = "RecieveTask";

typedef struct pvParameterTaskTwo
{
  QueueHandle_t queue;
  LedBoard *color_led;
};

void ledTask(void *pvParameters)
{
  ESP_LOGI(TAG, "start task");
  QueueHandle_t queue = ((pvParameterTaskTwo *)pvParameters)->queue;
  LedBoard *color_led = ((pvParameterTaskTwo *)pvParameters)->color_led;
  char message[30];

  while (1)
  {
    if (xQueueReceive(queue, &message, portMAX_DELAY) == pdPASS)
    {
      ESP_LOGI(TAG, "message Recieve: %s", &message);
      uint8_t splited_index = 0;
      uint8_t rgb[3] = {0, 0, 0};
      char *splited = strtok(message, ",");
      while (splited != NULL)
      {
        rgb[splited_index] = (uint8_t)atoi(splited);
        splited_index++;
        splited = strtok(NULL, ",");
      }
      set_color_led(color_led, rgb[0], rgb[1], rgb[2]);
    }
  }
}