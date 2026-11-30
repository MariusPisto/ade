#include <string.h>

#include <avr/pgmspace.h>

#include "FreeRTOS.h"
#include "task.h"

#include "demo/demo.h"
#include "drivers/buzzer.h"
#include "drivers/dip.h"
#include "drivers/lcd.h"
#include "drivers/soft_i2c.h"

/*
 * DIP switch (I2C hub, next to the LCD), read every 50 ms as in the
 * Detonator module. Line 1 numbers the switches, line 2 shows the code in
 * decimal and each switch's bit under its number (1 = ON). The buzzer on D3
 * clicks on every flip.
 */

#define DEMO_PRIORITY   (tskIDLE_PRIORITY + 1)
#define DEMO_STACK_SIZE (configMINIMAL_STACK_SIZE + 64)
#define READ_MS         50
#define RETRY_MS        1000
#define CLICK_HZ        2000
#define CLICK_MS        15

static StaticTask_t demo_tcb;
static StackType_t demo_stack[DEMO_STACK_SIZE];

static void show(uint8_t bits)
{
    char line[LCD_COLS];

    memset(line, ' ', sizeof(line));
    memcpy_P(line, PSTR("Code"), 4);
    demo_put_u16(line + 7, bits);
    for (uint8_t i = 0; i < DIP_COUNT; i++)
        line[10 + i] = (bits & (1 << (DIP_COUNT - 1 - i))) ? '1' : '0';
    lcd_set_cursor(0, 1);
    lcd_write(line, sizeof(line));
}

static void demo_task(void *arg)
{
    (void)arg;
    TickType_t wake;
    uint8_t bits, last = 0xFF;  /* no valid reading yet */

    si2c_init();
    lcd_init();
    buzzer_init();

    while (!dip_init()) {
        lcd_set_cursor(0, 0);
        lcd_print_P(PSTR("DIP not found"));
        vTaskDelay(pdMS_TO_TICKS(RETRY_MS));
    }
    lcd_set_cursor(0, 0);
    lcd_print_P(PSTR("Switch    123456"));

    wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(READ_MS));
        if (!dip_read(&bits)) {
            lcd_set_cursor(0, 1);
            lcd_print_P(PSTR("Bus error       "));
            last = 0xFF;
            continue;
        }
        if (bits == last)
            continue;
        if (last != 0xFF)
            buzzer_beep(CLICK_HZ, CLICK_MS);
        last = bits;
        show(bits);
    }
}

void demo_init(void)
{
    xTaskCreateStatic(demo_task, "demo", DEMO_STACK_SIZE, NULL, DEMO_PRIORITY,
                      demo_stack, &demo_tcb);
}

void demo_tick_from_isr(void)
{
    buzzer_tick_from_isr();
}
