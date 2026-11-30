#include <stdbool.h>
#include <string.h>

#include <avr/pgmspace.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "demo/demo.h"
#include "drivers/digits.h"
#include "drivers/lcd.h"
#include "drivers/led_button.h"
#include "drivers/soft_i2c.h"

/*
 * 4-digit display (D12/D13) as the bomb timer: a 1:30 countdown, MM:SS then
 * SS:cc under a minute; at zero 8888 blinks. Blue starts / pauses, red
 * resets, yellow steps the brightness (8, 4, 1). A button lights while held.
 * The LCD shows the state and brightness.
 */

#define DEMO_PRIORITY   (tskIDLE_PRIORITY + 1)
#define DEMO_STACK_SIZE (configMINIMAL_STACK_SIZE + 96)
#define EVENT_QUEUE_LEN 8
#define FRAME_MS        10
#define COUNTDOWN_MS    90000UL
#define BLINK_MS        250

typedef struct {
    uint8_t id;
    bool pressed;
} button_event_t;

typedef enum { PAUSED, RUNNING, BOOM } state_t;

static StaticQueue_t event_queue_buf;
static uint8_t event_queue_storage[EVENT_QUEUE_LEN * sizeof(button_event_t)];
static QueueHandle_t event_queue;

static StaticTask_t demo_tcb;
static StackType_t demo_stack[DEMO_STACK_SIZE];

static const uint8_t levels[] = { 8, 4, 1 };

static void on_button(led_button_id_t id, bool pressed, BaseType_t *woken)
{
    button_event_t ev = { .id = id, .pressed = pressed };
    xQueueSendFromISR(event_queue, &ev, woken);
}

static void show_lcd(state_t state, uint8_t level)
{
    static const char names[][8] PROGMEM = { "Paused ", "Running", "BOOM   " };
    char line[LCD_COLS];

    memset(line, ' ', sizeof(line));
    memcpy_P(line, names[state], 7);
    lcd_set_cursor(0, 0);
    lcd_write(line, sizeof(line));

    memset(line, ' ', sizeof(line));
    memcpy_P(line, PSTR("Bright"), 6);
    demo_put_u16(line + 9, level);
    memcpy_P(line + 9, PSTR("/8"), 2);
    lcd_set_cursor(0, 1);
    lcd_write(line, sizeof(line));
}

static void show_time(uint32_t ms)
{
    if (ms >= 60000)
        digits_show_pair(ms / 60000, ms / 1000 % 60, true);   /* MM:SS */
    else
        digits_show_pair(ms / 1000, ms / 10 % 100, true);     /* SS:cc */
}

static void demo_task(void *arg)
{
    (void)arg;
    static const uint8_t eights[DIGITS_COUNT] = { 0x7F | DIGITS_COLON, 0x7F, 0x7F, 0x7F };
    static const uint8_t blank[DIGITS_COUNT];
    state_t state = PAUSED;
    uint32_t left = COUNTDOWN_MS;
    uint8_t l = 0;
    button_event_t ev;
    TickType_t wake;

    si2c_init();
    lcd_init();
    while (!digits_init()) {
        lcd_set_cursor(0, 0);
        lcd_print_P(PSTR("Display missing"));
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    digits_brightness(levels[l]);
    show_time(left);
    show_lcd(state, levels[l]);

    wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(FRAME_MS));

        while (xQueueReceive(event_queue, &ev, 0)) {
            led_button_set_led(ev.id, ev.pressed);
            if (!ev.pressed)
                continue;
            if (ev.id == LED_BUTTON_BLUE && state != BOOM) {
                state = state == RUNNING ? PAUSED : RUNNING;
            } else if (ev.id == LED_BUTTON_RED) {
                state = PAUSED;
                left = COUNTDOWN_MS;
            } else if (ev.id == LED_BUTTON_YELLOW) {
                l = (l + 1) % sizeof(levels);
                digits_brightness(levels[l]);
            }
            show_lcd(state, levels[l]);
        }

        if (state == RUNNING) {
            left = left > FRAME_MS ? left - FRAME_MS : 0;
            if (left == 0) {
                state = BOOM;
                show_lcd(state, levels[l]);
            }
        }

        if (state == BOOM)
            digits_show(wake / pdMS_TO_TICKS(BLINK_MS) % 2 ? blank : eights);
        else
            show_time(left);
    }
}

void demo_init(void)
{
    event_queue = xQueueCreateStatic(EVENT_QUEUE_LEN, sizeof(button_event_t),
                                     event_queue_storage, &event_queue_buf);
    led_button_init(on_button);
    xTaskCreateStatic(demo_task, "demo", DEMO_STACK_SIZE, NULL, DEMO_PRIORITY,
                      demo_stack, &demo_tcb);
}

void demo_tick_from_isr(void)
{
    led_button_tick_from_isr();
}
