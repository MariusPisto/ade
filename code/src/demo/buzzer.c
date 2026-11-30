#include <stdbool.h>
#include <string.h>

#include <avr/pgmspace.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "demo/demo.h"
#include "drivers/buzzer.h"
#include "drivers/lcd.h"
#include "drivers/led_button.h"
#include "drivers/soft_i2c.h"

/*
 * Buzzer (D3) played by two LED buttons. Blue and red glow faintly at rest;
 * holding one lights it fully and buzzes at its own pitch. Yellow stays off
 * and silent. The LCD shows the pitch playing.
 */

#define DEMO_PRIORITY   (tskIDLE_PRIORITY + 1)
#define DEMO_STACK_SIZE (configMINIMAL_STACK_SIZE + 64)
#define EVENT_QUEUE_LEN 8

#define BLUE_HZ         1000
#define RED_HZ          2000
#define RED_GLOW_LEVEL  32  /* /256, Timer0 PWM */
#define BLUE_GLOW_MASK  7   /* on 1 tick out of 8: same 1/8 duty, 125 Hz */

typedef struct {
    uint8_t id;
    bool pressed;
} button_event_t;

static StaticQueue_t event_queue_buf;
static uint8_t event_queue_storage[EVENT_QUEUE_LEN * sizeof(button_event_t)];
static QueueHandle_t event_queue;

static StaticTask_t demo_tcb;
static StackType_t demo_stack[DEMO_STACK_SIZE];

/* D4 has no hardware PWM: the tick hook dims blue while this is set. */
static volatile bool blue_glow;

static void on_button(led_button_id_t id, bool pressed, BaseType_t *woken)
{
    button_event_t ev = { .id = id, .pressed = pressed };
    xQueueSendFromISR(event_queue, &ev, woken);
}

/* A held button is fully lit, a free one glows faintly. */
static void show_leds(bool blue, bool red)
{
    blue_glow = false;
    led_button_set_led(LED_BUTTON_BLUE, blue);
    blue_glow = !blue;

    if (red)
        led_button_set_led(LED_BUTTON_RED, true);
    else
        led_button_dim_red(RED_GLOW_LEVEL);
}

static void show(uint16_t hz)
{
    char line[LCD_COLS];

    memset(line, ' ', sizeof(line));
    if (hz) {
        memcpy_P(line, PSTR("Buzz"), 4);
        demo_put_u16(line + 10, hz);
        memcpy_P(line + 11, PSTR("Hz"), 2);
    } else {
        memcpy_P(line, PSTR("Silence"), 7);
    }
    lcd_set_cursor(0, 1);
    lcd_write(line, sizeof(line));
}

static void demo_task(void *arg)
{
    (void)arg;
    button_event_t ev;

    si2c_init();
    lcd_init();
    buzzer_init();
    lcd_print_P(PSTR("Hold blue or red"));
    show_leds(false, false);
    show(0);

    for (;;) {
        xQueueReceive(event_queue, &ev, portMAX_DELAY);
        if (ev.id == LED_BUTTON_YELLOW)
            continue;

        /* Red wins when both are held; releasing one falls back to the other. */
        bool blue = led_button_is_pressed(LED_BUTTON_BLUE);
        bool red = led_button_is_pressed(LED_BUTTON_RED);
        uint16_t hz = red ? RED_HZ : blue ? BLUE_HZ : 0;

        show_leds(blue, red);
        buzzer_tone(hz);
        show(hz);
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
    if (blue_glow)
        led_button_set_led(LED_BUTTON_BLUE,
                           (xTaskGetTickCountFromISR() & BLUE_GLOW_MASK) == 0);
}
