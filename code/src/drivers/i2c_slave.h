#ifndef I2C_SLAVE_H
#define I2C_SLAVE_H

#include <stdint.h>

#include "FreeRTOS.h"

/*
 * Hardware TWI as an I2C slave of the Raspberry Pi (A4 = SDA, A5 = SCL,
 * through the level shifter; internal pull-ups stay off). Register model:
 * the master writes a register number, then either data bytes (a write) or
 * a repeated START and reads (a read of that register).
 */

#define I2CS_DEFAULT_ADDR 0x42
#define I2CS_MAX_WRITE    32  /* data bytes after the register number */

/* Both handlers run in the TWI interrupt: keep them short, FromISR APIs only. */

/* A write ended (STOP or repeated START) with at least one data byte. `data`
 * is reused by the next transfer: copy it. Forward `woken` to FromISR calls. */
typedef void (*i2cs_write_handler_t)(uint8_t reg, const uint8_t *data,
                                     uint8_t len, BaseType_t *woken);

/* The master starts reading `reg`: return bytes ready to send (they must stay
 * valid and unchanged until the next call) and their count in *len. Bytes
 * past *len, or a NULL return, read as 0xFF. */
typedef const uint8_t *(*i2cs_read_handler_t)(uint8_t reg, uint8_t *len);

void i2cs_init(uint8_t addr, i2cs_write_handler_t on_write,
               i2cs_read_handler_t on_read);

/* Bus errors and writes cut at I2CS_MAX_WRITE, since init (wraps at 255). */
uint8_t i2cs_errors(void);

#endif
