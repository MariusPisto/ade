#include <stdbool.h>
#include <string.h>

#include <avr/pgmspace.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "demo/demo.h"
#include "drivers/lcd.h"
#include "drivers/led_button.h"
#include "drivers/ledbar.h"
#include "drivers/soft_i2c.h"

/*
 * LED Bar (UART port, D0/D1) driven by the LED buttons: blue lights one more
 * LED, red one less, yellow steps the brightness (255, 64, 8). A button lights
 * while held. The LCD shows the level and brightness.
 */

#define DEMO_PRIORITY   (tskIDLE_PRIORITY + 1)
#define DEMO_STACK_SIZE (configMINIMAL_STACK_SIZE + 64)
#define EVENT_QUEUE_LEN 8

typedef struct {
    uint8_t id;
    bool pressed;
} button_event_t;

static StaticQueue_t event_queue_buf;
static uint8_t event_queue_storage[EVENT_QUEUE_LEN * sizeof(button_event_t)];
static QueueHandle_t event_queue;

static StaticTask_t demo_tcb;
static StackType_t demo_stack[DEMO_STACK_SIZE];

static const uint8_t brightness[] = { 255, 64, 8 };

static void on_button(led_button_id_t id, bool pressed, BaseType_t *woken)
{
    button_event_t ev = { .id = id, .pressed = pressed };
    xQueueSendFromISR(event_queue, &ev, woken);
}

static void show(uint8_t count, uint8_t bright)
{
    char line[LCD_COLS];

    memset(line, ' ', sizeof(line));
    memcpy_P(line, PSTR("Level"), 5);
    demo_put_u16(line + 9, count);
    memcpy_P(line + 9, PSTR("/10"), 3);
    lcd_set_cursor(0, 0);
    lcd_write(line, sizeof(line));

    memset(line, ' ', sizeof(line));
    memcpy_P(line, PSTR("Bright"), 6);
    demo_put_u16(line + 10, bright);
    lcd_set_cursor(0, 1);
    lcd_write(line, sizeof(line));
}

static void demo_task(void *arg)
{
    (void)arg;
    uint8_t count = LEDBAR_COUNT;
    uint8_t b = 0;
    button_event_t ev;

    si2c_init();
    lcd_init();
    ledbar_init();
    ledbar_fill(count, brightness[b]);
    show(count, brightness[b]);

    for (;;) {
        xQueueReceive(event_queue, &ev, portMAX_DELAY);
        led_button_set_led(ev.id, ev.pressed);
        if (!ev.pressed)
            continue;

        switch (ev.id) {
        case LED_BUTTON_BLUE:
            if (count < LEDBAR_COUNT)
                count++;
            break;
        case LED_BUTTON_RED:
            if (count > 0)
                count--;
            break;
        default:
            b = (b + 1) % sizeof(brightness);
            break;
        }
        ledbar_fill(count, brightness[b]);
        show(count, brightness[b]);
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
