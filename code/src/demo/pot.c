#include <stdbool.h>
#include <string.h>

#include <avr/pgmspace.h>

#include "FreeRTOS.h"
#include "task.h"

#include "demo/demo.h"
#include "drivers/lcd.h"
#include "drivers/pot.h"
#include "drivers/soft_i2c.h"

/*
 * Potentiometer (A0): raw and smoothed values on line 1. Line 2 shows the
 * dial as in the Frequency module, 3.00 to 4.00 MHz in 0.10 steps, and
 * "READY" once it has not moved for 1 s.
 */

#define DEMO_PRIORITY    (tskIDLE_PRIORITY + 1)
#define DEMO_STACK_SIZE  (configMINIMAL_STACK_SIZE + 64)
#define SAMPLE_MS        20
#define SAMPLES_PER_SHOW 10
#define NOTCHES          11  /* 3.00 .. 4.00 by 0.10 */
#define STILL_MS         1000

static StaticTask_t demo_tcb;
static StackType_t demo_stack[DEMO_STACK_SIZE];

static void show(uint16_t raw, uint16_t level, uint8_t notch, bool ready)
{
    char line[LCD_COLS];
    uint16_t centi_mhz = 300 + notch * 10;

    memset(line, ' ', sizeof(line));
    memcpy_P(line, PSTR("Raw"), 3);
    demo_put_u16(line + 8, raw);
    memcpy_P(line + 9, PSTR("Avg"), 3);
    demo_put_u16(line + 16, level);
    lcd_set_cursor(0, 0);
    lcd_write(line, sizeof(line));

    memset(line, ' ', sizeof(line));
    line[0] = '0' + centi_mhz / 100;
    line[1] = '.';
    line[2] = '0' + centi_mhz / 10 % 10;
    line[3] = '0' + centi_mhz % 10;
    memcpy_P(line + 5, PSTR("MHz"), 3);
    if (ready)
        memcpy_P(line + 11, PSTR("READY"), 5);
    lcd_set_cursor(0, 1);
    lcd_write(line, sizeof(line));
}

static void demo_task(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    TickType_t moved = wake;
    uint8_t samples = 0;
    uint8_t notch;

    si2c_init();
    lcd_init();
    pot_init();
    notch = pot_position(NOTCHES);

    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(SAMPLE_MS));
        uint16_t raw = pot_sample();
        uint8_t now = pot_position(NOTCHES);

        if (now != notch) {
            notch = now;
            moved = wake;
        }
        if (++samples == SAMPLES_PER_SHOW) {
            samples = 0;
            show(raw, pot_level(), notch,
                 (TickType_t)(wake - moved) >= pdMS_TO_TICKS(STILL_MS));
        }
    }
}

void demo_init(void)
{
    xTaskCreateStatic(demo_task, "demo", DEMO_STACK_SIZE, NULL, DEMO_PRIORITY,
                      demo_stack, &demo_tcb);
}

void demo_tick_from_isr(void)
{
}
