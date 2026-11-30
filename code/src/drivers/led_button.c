#include "led_button.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <util/atomic.h>

#include "board.h"
#include "task.h"

#define DEBOUNCE_MS    30
#define DEBOUNCE_TICKS (pdMS_TO_TICKS(DEBOUNCE_MS) + 1)

static led_button_handler_t handler;
static volatile uint8_t stable;  /* bit i = button i pressed */
static TickType_t last_change[LED_BUTTON_COUNT];

/* ---- Buttons ---- */

/* Bit i set = button i pressed. The buttons pull their line low. */
static inline uint8_t read_raw(void)
{
    uint8_t raw = 0;

    if (!(BUTTON_BLUE_PIN & _BV(BUTTON_BLUE_BIT)))
        raw |= _BV(LED_BUTTON_BLUE);
    if (!(BUTTON_YELLOW_PIN & _BV(BUTTON_YELLOW_BIT)))
        raw |= _BV(LED_BUTTON_YELLOW);
    if (!(BUTTON_RED_PIN & _BV(BUTTON_RED_BIT)))
        raw |= _BV(LED_BUTTON_RED);
    return raw;
}

/*
 * An edge is reported at once, then the button ignores bounces for
 * DEBOUNCE_TICKS. A change hidden by that window (very short tap) is
 * caught by the next scan from the tick hook.
 */
static void scan(BaseType_t *woken)
{
    TickType_t now = xTaskGetTickCountFromISR();
    uint8_t changed = read_raw() ^ stable;

    for (uint8_t i = 0; i < LED_BUTTON_COUNT; i++) {
        uint8_t bit = _BV(i);
        if (!(changed & bit) || (TickType_t)(now - last_change[i]) < DEBOUNCE_TICKS)
            continue;
        stable ^= bit;
        last_change[i] = now;
        if (handler)
            handler((led_button_id_t)i, stable & bit, woken);
    }
}

static void scan_from_pcint(void)
{
    BaseType_t woken = pdFALSE;
    scan(&woken);
    if (woken)
        taskYIELD();  /* the AVR port has no portYIELD_FROM_ISR */
}

ISR(PCINT2_vect)  /* blue (D5), red (D7) */
{
    scan_from_pcint();
}

ISR(PCINT0_vect)  /* yellow (D9) */
{
    scan_from_pcint();
}

void led_button_tick_from_isr(void)
{
    BaseType_t woken = pdFALSE;  /* the tick ISR switches context itself */
    scan(&woken);
}

bool led_button_is_pressed(led_button_id_t id)
{
    return stable & _BV(id);
}

/* ---- LEDs ---- */

/* TCCR0A is outside the sbi/cbi range: guard its read-modify-write,
 * the safety task may preempt the HMI task here. */
static void red_pwm_off(void)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TCCR0A &= ~_BV(COM0A1);
    }
}

void led_button_set_led(led_button_id_t id, bool on)
{
    switch (id) {
    case LED_BUTTON_BLUE:
        if (on)
            LED_BLUE_PORT |= _BV(LED_BLUE_BIT);
        else
            LED_BLUE_PORT &= ~_BV(LED_BLUE_BIT);
        break;
    case LED_BUTTON_YELLOW:
        if (on)
            LED_YELLOW_PORT |= _BV(LED_YELLOW_BIT);
        else
            LED_YELLOW_PORT &= ~_BV(LED_YELLOW_BIT);
        break;
    case LED_BUTTON_RED:
        red_pwm_off();
        if (on)
            LED_RED_PORT |= _BV(LED_RED_BIT);
        else
            LED_RED_PORT &= ~_BV(LED_RED_BIT);
        break;
    default:
        break;
    }
}

void led_button_dim_red(uint8_t level)
{
    if (level == 0) {
        led_button_set_led(LED_BUTTON_RED, false);
        return;
    }
    OCR0A = level;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TCCR0A |= _BV(COM0A1);  /* non-inverting: high for level/256 */
    }
}

/* ---- Init ---- */

void led_button_init(led_button_handler_t h)
{
    handler = h;

    /* LEDs: outputs, off */
    LED_BLUE_PORT &= ~_BV(LED_BLUE_BIT);
    LED_BLUE_DDR |= _BV(LED_BLUE_BIT);
    LED_YELLOW_PORT &= ~_BV(LED_YELLOW_BIT);
    LED_YELLOW_DDR |= _BV(LED_YELLOW_BIT);
    LED_RED_PORT &= ~_BV(LED_RED_BIT);
    LED_RED_DDR |= _BV(LED_RED_BIT);

    /* Timer0: fast PWM, clk/64 -> 976 Hz. OC0A stays disconnected (the pin
     * follows PORTD) until led_button_dim_red() asks for a level. */
    TCCR0A = _BV(WGM01) | _BV(WGM00);
    TCCR0B = _BV(CS01) | _BV(CS00);

    /* Buttons: inputs. The modules have their own pull-up; the internal one
     * is a spare in case a cable comes loose (an open line reads "released"). */
    DDRD &= ~BUTTON_PORTD_MASK;
    PORTD |= BUTTON_PORTD_MASK;
    DDRB &= ~BUTTON_PORTB_MASK;
    PORTB |= BUTTON_PORTB_MASK;
    stable = read_raw();

    /* PCINT16..23 are PD0..7 and PCINT0..7 are PB0..7: the port masks
     * are also the pin change masks. */
    PCMSK2 |= BUTTON_PORTD_MASK;
    PCMSK0 |= BUTTON_PORTB_MASK;
    PCIFR = _BV(PCIF2) | _BV(PCIF0);
    PCICR |= _BV(PCIE2) | _BV(PCIE0);
}
