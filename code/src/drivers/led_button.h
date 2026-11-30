#ifndef LED_BUTTON_H
#define LED_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

#include "FreeRTOS.h"

/* The 3 Grove LED buttons, left to right on the bomb. Each one is a push
 * button with its own LED inside. */
typedef enum {
    LED_BUTTON_BLUE,
    LED_BUTTON_YELLOW,
    LED_BUTTON_RED,
    LED_BUTTON_COUNT
} led_button_id_t;

/* Runs in interrupt context: FromISR APIs only, forward `woken` to them. */
typedef void (*led_button_handler_t)(led_button_id_t id, bool pressed,
                                     BaseType_t *woken);

/* Buttons and LEDs (all off). */
void led_button_init(led_button_handler_t handler);
void led_button_tick_from_isr(void);  /* call from vApplicationTickHook */

/* Button */
bool led_button_is_pressed(led_button_id_t id);  /* debounced state */

/* LED */
void led_button_set_led(led_button_id_t id, bool on);

/* Red LED only, 0 (off) .. 255 (full): Timer0 PWM on OC0A, ~1 kHz.
 * led_button_set_led(LED_BUTTON_RED, ...) goes back to plain on/off. */
void led_button_dim_red(uint8_t level);

#endif
