#include <stdbool.h>
#include <string.h>

#include <avr/pgmspace.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "demo/demo.h"
#include "drivers/i2c_slave.h"
#include "drivers/lcd.h"
#include "drivers/led_button.h"
#include "drivers/soft_i2c.h"

/*
 * I2C slave at 0x42 (A4/A5, level shifter to the RPi). Register 0x00 reads 4
 * bytes: uptime in seconds (uint16, little endian), the LED buttons held
 * (bit 0 blue, 1 yellow, 2 red), writes received. Any write is shown on line
 * 1 (register, then up to 4 data bytes in hex); line 2 counts reads, writes
 * and bus errors. From the RPi:
 *   i2ctransfer -y 1 w1@0x42 0x00 r4
 *   i2ctransfer -y 1 w3@0x42 0x20 0x01 0x02
 */

#define DEMO_PRIORITY   (tskIDLE_PRIORITY + 1)
#define DEMO_STACK_SIZE (configMINIMAL_STACK_SIZE + 64)
#define WRITE_QUEUE_LEN 4
#define WRITE_KEEP      4    /* data bytes kept for the LCD */
#define REFRESH_MS      100
#define REG_STATUS      0x00
#define STATUS_LEN      4

typedef struct {
    uint8_t reg;
    uint8_t len;
    uint8_t data[WRITE_KEEP];
} write_t;

static StaticQueue_t write_queue_buf;
static uint8_t write_queue_storage[WRITE_QUEUE_LEN * sizeof(write_t)];
static QueueHandle_t write_queue;

static StaticTask_t demo_tcb;
static StackType_t demo_stack[DEMO_STACK_SIZE];

/* Double buffer: the task fills the idle one, then flips `front` (one byte,
 * atomic). The ISR always sends a whole, coherent snapshot. */
static uint8_t status[2][STATUS_LEN];
static volatile uint8_t front;
static volatile uint8_t reads;

static void on_write(uint8_t reg, const uint8_t *data, uint8_t len,
                     BaseType_t *woken)
{
    write_t w = { .reg = reg, .len = len };
    memcpy(w.data, data, len < WRITE_KEEP ? len : WRITE_KEEP);
    xQueueSendFromISR(write_queue, &w, woken);
}

static const uint8_t *on_read(uint8_t reg, uint8_t *len)
{
    reads++;
    if (reg != REG_STATUS)
        return NULL;
    *len = STATUS_LEN;
    return status[front];
}

static char hex(uint8_t nibble)
{
    return nibble < 10 ? '0' + nibble : 'A' + nibble - 10;
}

static void show_write(const write_t *w)
{
    char line[LCD_COLS];
    uint8_t n = 0;

    memset(line, ' ', sizeof(line));
    line[n++] = 'W';
    line[n++] = hex(w->reg >> 4);
    line[n++] = hex(w->reg & 0x0F);
    for (uint8_t i = 0; i < w->len && i < WRITE_KEEP; i++) {
        n++;
        line[n++] = hex(w->data[i] >> 4);
        line[n++] = hex(w->data[i] & 0x0F);
    }
    if (w->len > WRITE_KEEP)
        line[LCD_COLS - 1] = '+';
    lcd_set_cursor(0, 0);
    lcd_write(line, sizeof(line));
}

static void show_counts(uint8_t writes)
{
    char line[LCD_COLS];

    memset(line, ' ', sizeof(line));
    line[0] = 'R';
    demo_put_u16(line + 4, reads);
    line[5] = 'W';
    demo_put_u16(line + 9, writes);
    line[10] = 'E';
    demo_put_u16(line + 14, i2cs_errors());
    lcd_set_cursor(0, 1);
    lcd_write(line, sizeof(line));
}

static void demo_task(void *arg)
{
    (void)arg;
    uint8_t writes = 0;
    uint32_t uptime_ms = 0;
    TickType_t last = xTaskGetTickCount();
    write_t w;

    si2c_init();
    lcd_init();
    lcd_print_P(PSTR("Slave 0x42"));

    for (;;) {
        if (xQueueReceive(write_queue, &w, pdMS_TO_TICKS(REFRESH_MS))) {
            writes++;
            show_write(&w);
        }

        TickType_t now = xTaskGetTickCount();
        uptime_ms += (TickType_t)(now - last);  /* the 16-bit tick wraps at 65 s */
        last = now;
        uint16_t uptime = uptime_ms / 1000;

        uint8_t *back = status[!front];
        back[0] = uptime;
        back[1] = uptime >> 8;
        back[2] = 0;
        for (uint8_t i = 0; i < LED_BUTTON_COUNT; i++)
            if (led_button_is_pressed(i))
                back[2] |= _BV(i);
        back[3] = writes;
        front = !front;

        show_counts(writes);
    }
}

void demo_init(void)
{
    write_queue = xQueueCreateStatic(WRITE_QUEUE_LEN, sizeof(write_t),
                                     write_queue_storage, &write_queue_buf);
    led_button_init(NULL);
    i2cs_init(I2CS_DEFAULT_ADDR, on_write, on_read);
    xTaskCreateStatic(demo_task, "demo", DEMO_STACK_SIZE, NULL, DEMO_PRIORITY,
                      demo_stack, &demo_tcb);
}

void demo_tick_from_isr(void)
{
    led_button_tick_from_isr();
}
