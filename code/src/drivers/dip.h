#ifndef DIP_H
#define DIP_H

#include <stdbool.h>
#include <stdint.h>

/* Grove 6-position DIP switch (I2C 0x03, has its own microcontroller) on the
 * software I2C bus. Same owner as the bus. */

#define DIP_COUNT 6

bool dip_init(void);  /* si2c_init() first; false if absent or not a 6-pos DIP */

/* Switches as a 6-bit number, switch 1 = most significant bit (bit 5), as in
 * the manual. A bit is 1 when its switch is ON. False on a bus error
 * (*bits untouched). */
bool dip_read(uint8_t *bits);

#endif
