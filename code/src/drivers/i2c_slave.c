#include "i2c_slave.h"

#include <stdbool.h>
#include <stddef.h>

#include <avr/interrupt.h>
#include <avr/io.h>
#include <util/twi.h>

#include "task.h"

/* TWCR to go on: ACK the next byte, or NACK it */
#define TWCR_ACK  (_BV(TWINT) | _BV(TWEN) | _BV(TWIE) | _BV(TWEA))
#define TWCR_NACK (_BV(TWINT) | _BV(TWEN) | _BV(TWIE))

static i2cs_write_handler_t write_handler;
static i2cs_read_handler_t read_handler;

static uint8_t reg;
static bool have_reg;  /* the register byte of this write has arrived */
static uint8_t rx[I2CS_MAX_WRITE];
static uint8_t rx_len;

static const uint8_t *tx;
static uint8_t tx_len, tx_pos;

static volatile uint8_t errors;

static void end_of_write(BaseType_t *woken)
{
    if (have_reg && rx_len && write_handler)
        write_handler(reg, rx, rx_len, woken);
    have_reg = false;
    rx_len = 0;
}

static uint8_t next_tx(void)
{
    return tx && tx_pos < tx_len ? tx[tx_pos++] : 0xFF;
}

ISR(TWI_vect)
{
    BaseType_t woken = pdFALSE;
    uint8_t twcr = TWCR_ACK;

    switch (TW_STATUS) {
    case TW_SR_SLA_ACK:          /* own address + W */
        have_reg = false;
        rx_len = 0;
        break;
    case TW_SR_DATA_ACK:         /* byte received, ACK sent */
        if (!have_reg) {
            reg = TWDR;
            have_reg = true;
        } else if (rx_len < I2CS_MAX_WRITE) {
            rx[rx_len++] = TWDR;
        }
        if (rx_len == I2CS_MAX_WRITE)
            twcr = TWCR_NACK;    /* buffer full: refuse the next byte */
        break;
    case TW_SR_DATA_NACK:        /* byte past the buffer: dropped */
        errors++;
        break;
    case TW_SR_STOP:             /* STOP or repeated START */
        end_of_write(&woken);
        break;
    case TW_ST_SLA_ACK:          /* own address + R: reg was set by the write */
        end_of_write(&woken);    /* a write with data before a repeated START */
        tx = read_handler ? read_handler(reg, &tx_len) : NULL;
        tx_pos = 0;
        TWDR = next_tx();
        break;
    case TW_ST_DATA_ACK:         /* master wants more */
        TWDR = next_tx();
        break;
    case TW_ST_DATA_NACK:        /* master is done */
    case TW_ST_LAST_DATA:
        break;
    case TW_BUS_ERROR:
        errors++;
        twcr |= _BV(TWSTO);      /* release the lines, back to idle */
        break;
    default:
        break;
    }
    TWCR = twcr;

    if (woken)
        taskYIELD();  /* the AVR port has no portYIELD_FROM_ISR */
}

void i2cs_init(uint8_t addr, i2cs_write_handler_t on_write,
               i2cs_read_handler_t on_read)
{
    write_handler = on_write;
    read_handler = on_read;

    /* No internal pull-ups: the bus is pulled up to 3.3 V on the RPi side
     * of the level shifter. */
    DDRC &= ~(_BV(PC4) | _BV(PC5));
    PORTC &= ~(_BV(PC4) | _BV(PC5));

    TWAR = addr << 1;  /* no general call */
    TWCR = TWCR_ACK & ~_BV(TWINT);
}

uint8_t i2cs_errors(void)
{
    return errors;
}
