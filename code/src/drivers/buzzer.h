#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>

/* Grove buzzer on D3. Square wave made by Timer2 in hardware (OC2B toggle):
 * no interrupt per half-period, so no jitter on the other tasks.
 * Pitch from 31 Hz up; error under 1 % up to 4 kHz. */

void buzzer_init(void);
void buzzer_tone(uint16_t hz);               /* plays until changed; 0 = silence */
void buzzer_beep(uint16_t hz, uint16_t ms);  /* plays, then stops by itself */
void buzzer_off(void);
void buzzer_tick_from_isr(void);             /* call from vApplicationTickHook */

#endif
