#ifndef LEDBAR_H
#define LEDBAR_H

#include <stdint.h>

/* Grove LED Bar v2.0: 10 LEDs (MY9221, 8-bit brightness each) on D0/D1.
 * Call from a task: a frame holds off task switches for ~0.4 ms (ISRs run). */

#define LEDBAR_COUNT 10

void ledbar_init(void);  /* all off */

/* Brightness of each LED, 0 (off) .. 255; index 0 = red end. */
void ledbar_set(const uint8_t levels[LEDBAR_COUNT]);

/* The first `count` LEDs from the red end at `brightness`, the rest off. */
void ledbar_fill(uint8_t count, uint8_t brightness);

#endif
