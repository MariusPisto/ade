#ifndef POT_H
#define POT_H

#include <stdint.h>

/* Grove rotary angle sensor (potentiometer, the "dial"): 0 .. 1023 over the
 * 300 degree turn. Same owner as the ADC; call pot_sample() periodically. */

void pot_init(void);
uint16_t pot_sample(void);  /* one conversion, updates the level; returns the raw value */
uint16_t pot_level(void);   /* smoothed (moving average, ~4 samples) */

/* Dial cut into `steps` equal notches (1..255): 0 .. steps-1. Hysteresis at
 * each border, so the result does not flicker between two notches.
 * Uses the level of the last pot_sample(). */
uint8_t pot_position(uint8_t steps);

#endif
