#include <ledBoard.h>
#include <stdint.h>

typedef struct LedBoard
{
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

LedBoard new_ledBoard()
{
  LedBoard color = {
      .r = 0,
      .g = 0,
      .b = 0};

  return color;
}

void set_color_led(LedBoard *led, uint8_t r, uint8_t g, uint8_t b)
{
  led->r = r;
  led->g = g;
  led->b = b;
}

void color_off(LedBoard *led)
{
  led->r = 0;
  led->g = 0;
  led->b = 0;
}