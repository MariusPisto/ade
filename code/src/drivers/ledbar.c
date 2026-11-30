#include "ledbar.h"

#include <stdbool.h>

#include <util/delay.h>

#include "FreeRTOS.h"
#include "board.h"
#include "task.h"

/*
 * MY9221: a 16-bit command, then 12 channels of 16 bits, MSB first, one bit
 * per clock edge (rising and falling). The 10 LEDs are the first channels
 * sent, as in Seeed's Grove_LED_Bar library. Latch: clock still and data low
 * for 220 us, then 4 pulses on data.
 */
#define CMD_8BIT_GRAY 0x0000
#define CHANNELS      12
#define LATCH_US      240  /* datasheet minimum 220 */

static inline void data_set(bool on)
{
    if (on)
        LEDBAR_PORT |= _BV(LEDBAR_DATA_BIT);
    else
        LEDBAR_PORT &= ~_BV(LEDBAR_DATA_BIT);
}

static void send16(uint16_t v)
{
    for (uint8_t i = 0; i < 16; i++) {
        data_set(v & 0x8000);
        LEDBAR_PIN = _BV(LEDBAR_CLK_BIT);  /* toggle: each edge clocks a bit */
        v <<= 1;
    }
}

static void latch(void)
{
    data_set(0);
    _delay_us(LATCH_US);
    for (uint8_t i = 0; i < 4; i++) {
        data_set(1);
        _delay_us(1);
        data_set(0);
        _delay_us(1);
    }
}

void ledbar_init(void)
{
    LEDBAR_PORT &= ~(_BV(LEDBAR_DATA_BIT) | _BV(LEDBAR_CLK_BIT));
    LEDBAR_DDR |= _BV(LEDBAR_DATA_BIT) | _BV(LEDBAR_CLK_BIT);
    ledbar_fill(0, 0);
}

void ledbar_set(const uint8_t levels[LEDBAR_COUNT])
{
    /* A preemption mid-frame with data low could pass for a latch start:
     * no task switch until the frame is latched. */
    vTaskSuspendAll();
    send16(CMD_8BIT_GRAY);
    for (uint8_t i = 0; i < CHANNELS; i++)
        send16(i < LEDBAR_COUNT ? levels[i] : 0);
    latch();
    xTaskResumeAll();
}

void ledbar_fill(uint8_t count, uint8_t brightness)
{
    uint8_t levels[LEDBAR_COUNT];

    for (uint8_t i = 0; i < LEDBAR_COUNT; i++)
        levels[i] = i < count ? brightness : 0;
    ledbar_set(levels);
}
