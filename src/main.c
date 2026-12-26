
#include <stdio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <driver/uart.h>
#include <driver/uart_vfs.h>

#include <inputTask.h>
#include <testTwoTask.h>
#include <ledBoard.h>

#include <led_strip.h>

QueueHandle_t queue = NULL;
static led_strip_handle_t led;

char message[30];

void setup_uart(void)
{
  printf("Instalacion de drivers \n");
  ESP_ERROR_CHECK(
      uart_driver_install(
          UART_NUM_0,
          1024,
          0,
          0,
          NULL,
          0));

  uart_vfs_dev_use_driver(UART_NUM_0);
}

void setup_queue()
{
  queue = xQueueCreate(8, sizeof(message));
}

void app_main(void)
{

  setup_uart();
  setup_queue();

  led_strip_config_t strp_cfg = {
      .strip_gpio_num = 48,
      .max_leds = 1,
      // .led_model = LED_MODEL_WS2812,
      // .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
      // .flags = {
      //     .invert_out = false,
      // },
  };
  led_strip_rmt_config_t rmt_cfg = {
      // .clk_src = RMT_CLK_SRC_DEFAULT,
      .resolution_hz = 10 * 1000 * 1000,
      // .mem_block_symbols = 64,
      // .flags = {
      //     .with_dma = false,
      // },
  };

  led_strip_new_rmt_device(
      &strp_cfg, &rmt_cfg, &led);

  LedBoard color_led = new_ledBoard();

  pvParameterTaskTwo cfg = {
      .queue = (void *)queue,
      .color_led = &color_led,
  };

  xTaskCreate(inputTask, "inputTask", 3072, (void *)queue, 1, NULL);

  xTaskCreate(
      ledTask,
      "testTwoTask",
      3072,
      &cfg,
      1,
      NULL);

  while (1)
  {
    /* testing led rgb */
    printf("ledBoard color %d %d %d \n", color_led.r, color_led.g, color_led.b);
    led_strip_clear(led);
    led_strip_set_pixel(led, 0, color_led.r, color_led.g, color_led.b);
    led_strip_refresh(led);
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}