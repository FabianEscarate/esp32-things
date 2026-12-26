#ifndef ledBoard_h
#define ledBoard_h
#include <stdint.h>

typedef struct
{
  uint8_t r;
  uint8_t g;
  uint8_t b;
} LedBoard;

LedBoard new_ledBoard(void);

void set_color_led(LedBoard *led, uint8_t r, uint8_t g, uint8_t b);

void color_off();

#endif