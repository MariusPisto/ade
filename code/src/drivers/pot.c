#include "pot.h"

#include <avr/io.h>

#include "adc.h"
#include "board.h"

#define SMOOTH_SHIFT 2  /* exponential moving average, weight 1/4 */
#define HYSTERESIS   8  /* ADC counts past a border before the notch changes */

static uint16_t acc;      /* level << SMOOTH_SHIFT */
static uint8_t position;
static uint8_t position_steps;  /* steps `position` was computed for, 0 = none */

void pot_init(void)
{
    adc_init();
    DIDR0 |= _BV(POT_ADC_CHANNEL);  /* analog only: no digital input buffer */
    acc = adc_read(POT_ADC_CHANNEL) << SMOOTH_SHIFT;
    position_steps = 0;
}

uint16_t pot_sample(void)
{
    uint16_t raw = adc_read(POT_ADC_CHANNEL);
    acc = acc - (acc >> SMOOTH_SHIFT) + raw;
    return raw;
}

uint16_t pot_level(void)
{
    return acc >> SMOOTH_SHIFT;
}

uint8_t pot_position(uint8_t steps)
{
    if (steps == 0)
        return 0;

    uint16_t level = pot_level();
    uint8_t target = ((uint32_t)level * steps) >> 10;  /* level < 1024 */

    if (steps != position_steps) {
        position_steps = steps;
        position = target;
    } else if (target != position) {
        /* Borders of the current notch, in ADC counts */
        uint16_t lower = ((uint32_t)position << 10) / steps;
        uint16_t upper = ((uint32_t)(position + 1) << 10) / steps;
        if (level >= upper + HYSTERESIS || level + HYSTERESIS < lower)
            position = target;
    }
    return position;
}
