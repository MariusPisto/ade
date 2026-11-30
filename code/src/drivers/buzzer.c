#include "buzzer.h"

#include <avr/io.h>
#include <util/atomic.h>

#include "FreeRTOS.h"
#include "board.h"

/* Timer2 prescalers, CS22..20 = index + 1 */
static const uint16_t prescalers[] = { 1, 8, 32, 64, 128, 256, 1024 };

/* 1 ms tick: a beep length in ms is its length in ticks (pdMS_TO_TICKS would
 * pull 64-bit division into the build). */
_Static_assert(configTICK_RATE_HZ == 1000, "buzzer_beep assumes a 1 ms tick");

static volatile uint16_t beep_ticks;  /* ticks left before a beep stops, 0 = none */

/* Must run with interrupts off: the tick hook may stop a beep meanwhile. */
static void set_tone(uint16_t hz)
{
    if (hz == 0) {
        TCCR2A = 0;  /* OC2B disconnected: the pin follows PORTD, low */
        TCCR2B = 0;
        return;
    }

    /* CTC, TOP = OCR2A: OC2B toggles at each wrap, f = F_CPU / (2 N (OCR2A + 1)).
     * Smallest prescaler that fits OCR2A in 8 bits = best precision. */
    uint8_t cs = 0;
    uint32_t top;
    do {
        top = (F_CPU / prescalers[cs] + hz) / (2UL * hz);
    } while (top > 256 && ++cs < sizeof(prescalers) / sizeof(prescalers[0]));
    if (cs == sizeof(prescalers) / sizeof(prescalers[0])) {
        cs--;  /* under 31 Hz: lowest pitch */
        top = 256;
    }

    OCR2A = top ? top - 1 : 0;
    OCR2B = 0;
    TCNT2 = 0;  /* a new TOP under the count would skip a whole 8-bit lap */
    TCCR2A = _BV(COM2B0) | _BV(WGM21);
    TCCR2B = cs + 1;
}

void buzzer_init(void)
{
    BUZZER_PORT &= ~_BV(BUZZER_BIT);
    BUZZER_DDR |= _BV(BUZZER_BIT);
    buzzer_off();
}

void buzzer_tone(uint16_t hz)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        beep_ticks = 0;
        set_tone(hz);
    }
}

void buzzer_beep(uint16_t hz, uint16_t ms)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        beep_ticks = ms ? ms : 1;
        set_tone(hz);
    }
}

void buzzer_off(void)
{
    buzzer_tone(0);
}

void buzzer_tick_from_isr(void)
{
    if (beep_ticks && --beep_ticks == 0)
        set_tone(0);
}
