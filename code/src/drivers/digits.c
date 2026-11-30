#include "digits.h"

#include <util/delay.h>

#include "board.h"

/*
 * TM1637: I2C-like framing without an address, bytes LSB first, an ACK bit
 * after each byte. CLK is always driven; DIO is driven too, and released only
 * to read the ACK (D13 also drives the on-board LED buffer). Interrupts stay
 * on: a preemption only stretches the clock.
 */
#define HALF_PERIOD_US    10
#define CMD_DATA_AUTO_INC 0x40
#define CMD_ADDRESS_0     0xC0
#define CMD_DISPLAY_OFF   0x80
#define CMD_DISPLAY_ON    0x88  /* | pulse width 0..7 */

const uint8_t digits_font[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

static inline void clk(bool high)
{
    if (high)
        DIGITS_PORT |= _BV(DIGITS_CLK_BIT);
    else
        DIGITS_PORT &= ~_BV(DIGITS_CLK_BIT);
}

static inline void dio(bool high)
{
    if (high)
        DIGITS_PORT |= _BV(DIGITS_DIO_BIT);
    else
        DIGITS_PORT &= ~_BV(DIGITS_DIO_BIT);
}

static void start(void)
{
    clk(true);
    dio(true);
    _delay_us(HALF_PERIOD_US);
    dio(false);
    _delay_us(HALF_PERIOD_US);
}

static void stop(void)
{
    clk(false);
    dio(false);
    _delay_us(HALF_PERIOD_US);
    clk(true);
    _delay_us(HALF_PERIOD_US);
    dio(true);
    _delay_us(HALF_PERIOD_US);
}

static bool write_byte(uint8_t b)
{
    for (uint8_t i = 0; i < 8; i++) {
        clk(false);
        dio(b & 0x01);
        _delay_us(HALF_PERIOD_US);
        clk(true);
        _delay_us(HALF_PERIOD_US);
        b >>= 1;
    }

    /* ACK: the TM1637 pulls DIO low during the 9th clock */
    clk(false);
    DIGITS_DDR &= ~_BV(DIGITS_DIO_BIT);  /* input, pull-up (PORT bit is 1) */
    dio(true);
    _delay_us(HALF_PERIOD_US);
    clk(true);
    _delay_us(HALF_PERIOD_US);
    bool ack = !(DIGITS_PIN & _BV(DIGITS_DIO_BIT));
    clk(false);
    dio(false);
    DIGITS_DDR |= _BV(DIGITS_DIO_BIT);
    return ack;
}

static bool command(uint8_t cmd)
{
    start();
    bool ok = write_byte(cmd);
    stop();
    return ok;
}

bool digits_show(const uint8_t seg[DIGITS_COUNT])
{
    uint8_t colon = 0;

    for (uint8_t i = 0; i < DIGITS_COUNT; i++)
        colon |= seg[i] & DIGITS_COLON;

    if (!command(CMD_DATA_AUTO_INC))
        return false;
    start();
    bool ok = write_byte(CMD_ADDRESS_0);
    /* The colon is wired to one digit's dot; set it on all, the others are
     * not connected (as Seeed's library does). */
    for (uint8_t i = 0; i < DIGITS_COUNT; i++)
        ok &= write_byte((seg[i] & ~DIGITS_COLON) | colon);
    stop();
    return ok;
}

bool digits_show_pair(uint8_t left, uint8_t right, bool colon)
{
    uint8_t c = colon ? DIGITS_COLON : 0;
    uint8_t seg[DIGITS_COUNT] = {
        digits_font[left / 10 % 10], digits_font[left % 10] | c,
        digits_font[right / 10 % 10], digits_font[right % 10],
    };
    return digits_show(seg);
}

bool digits_brightness(uint8_t level)
{
    if (level == 0)
        return command(CMD_DISPLAY_OFF);
    return command(CMD_DISPLAY_ON | ((level > 8 ? 8 : level) - 1));
}

bool digits_init(void)
{
    static const uint8_t blank[DIGITS_COUNT];

    DIGITS_PORT |= _BV(DIGITS_CLK_BIT) | _BV(DIGITS_DIO_BIT);  /* idle high */
    DIGITS_DDR |= _BV(DIGITS_CLK_BIT) | _BV(DIGITS_DIO_BIT);
    return digits_show(blank) && digits_brightness(4);
}
