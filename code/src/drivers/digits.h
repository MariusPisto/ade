#ifndef DIGITS_H
#define DIGITS_H

#include <stdbool.h>
#include <stdint.h>

/* Grove 4-digit display (TM1637) on D12/D13. Not thread-safe: a single task
 * owns it. Calls return false when the display does not acknowledge. */

#define DIGITS_COUNT 4
#define DIGITS_COLON 0x80  /* OR into the segments to light the colon */

/* Segments of 0..9: bit 0 = a (top) .. bit 6 = g (middle) */
extern const uint8_t digits_font[10];

bool digits_init(void);  /* blank, brightness 4 */

/* Raw segments, left to right. The colon is lit if any byte has DIGITS_COLON. */
bool digits_show(const uint8_t seg[DIGITS_COUNT]);

/* Two 2-digit numbers (0..99, leading zero) around the colon:
 * MM:SS or SS:cc for the timer. */
bool digits_show_pair(uint8_t left, uint8_t right, bool colon);

bool digits_brightness(uint8_t level);  /* 0 = off, 1 (dim) .. 8 (full) */

#endif
