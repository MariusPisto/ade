# ADE firmware (Arduino Uno + FreeRTOS)

Bare-metal C (no Arduino core) on top of FreeRTOS V11.1.0, as shipped in the
course resources (`resources_lab2_freeRTOS_2026`). The `GCC/ATMega328` port
ticks every 1 ms from Timer1 (compare match A).

## Setup

Toolchain: `avr-gcc` and `avrdude` from the Arduino IDE (found automatically
under `%LOCALAPPDATA%/Arduino15`), or from `PATH` on Linux/macOS. GNU `make`
must run from a POSIX shell (Git Bash on Windows).

## Build and flash

Each driver has a test program in `src/demo/`, picked with `DEMO`
(default `light`):

```sh
cd code
make DEMO=light                      # build/light/ade.hex + memory usage
make DEMO=light upload PORT=COM7     # /dev/ttyACM0 on Linux
make clean
```

| `DEMO` | Wiring (LCD always on the I2C hub, D10/D11) | LCD shows |
|---|---|---|
| `led_button` | LED buttons on ports D4 (blue), D6 (red), D8 (yellow) | last event on line 1, press count per button on line 2; a button lights while held, the red one glows faintly at rest |
| `ultrasonic` | ultrasonic ranger on D2 | distance on line 1; measurements per second (50 expected) and lost echoes on line 2 |
| `buzzer` | buzzer on D3, LED buttons on D4 (blue), D6 (red), D8 (yellow) | blue and red glow faintly; holding one lights it and buzzes (blue 1000 Hz, red 2000 Hz, red wins if both); yellow stays off. Pitch on line 2 |
| `digits` | 4-digit display on D12 (CLK, yellow) / D13 (DIO, white), LED buttons on D4, D6, D8 | 1:30 countdown, MM:SS then SS:cc under a minute, 8888 blinks at zero; blue starts / pauses, red resets, yellow steps the brightness. State and brightness on the LCD |
| `dip` | DIP switch on the I2C hub, buzzer on D3 | switch numbers on line 1; code in decimal and one bit under each switch (1 = ON, switch 1 = MSB) on line 2; click on each flip |
| `i2c_slave` | I2C 1 port (A4/A5) through the level shifter to the RPi, LED buttons on D4, D6, D8 | slave at 0x42: register 0x00 reads uptime, buttons held and write count; each write shown on line 1 (register + data in hex), read / write / error counts on line 2. Test from the RPi with `i2ctransfer -y 1 w1@0x42 0x00 r4` and `i2ctransfer -y 1 w3@0x42 0x20 0x01 0x02` |
| `ledbar` | LED Bar on the UART port (D0/D1), LED buttons on D4, D6, D8 | blue lights one more LED, red one less, yellow steps the brightness (255, 64, 8); level and brightness on the LCD |
| `pot` | potentiometer on A0 | raw and smoothed values on line 1; dial as a frequency (3.00 to 4.00 MHz by 0.10) on line 2, `READY` once still for 1 s |
| `light` | light sensor on A1 | raw and smoothed values on line 1, bar graph of the level on line 2 |

## Layout

| Path | Content |
|---|---|
| `src/main.c` | Entry point, FreeRTOS hooks, fatal error handler |
| `src/board.h` | Pin map |
| `src/FreeRTOSConfig.h` | Kernel configuration (static allocation only) |
| `src/demo/` | One driver test program per file |
| `src/drivers/soft_i2c.*` | Bit-banged I2C master on D10 (SCL) / D11 (SDA) |
| `src/drivers/lcd.*` | Grove 16x2 LCD (JHD1802, 0x3E) on the software I2C bus |
| `src/drivers/led_button.*` | The 3 Grove LED buttons (button + LED in one module). Buttons D5, D7, D9 (active low): PCINT2 + PCINT0 + debounce, events from ISR. LEDs D4, D6, D8; red dimmable by Timer0 PWM (OC0A) |
| `src/drivers/ultrasonic.*` | Grove ultrasonic ranger on D2: ping every 20 ms from the tick hook, echo timed by INT0 (4 µs) |
| `src/drivers/adc.*` | 10-bit ADC, AVCC reference, blocking read |
| `src/drivers/buzzer.*` | Grove buzzer on D3: Timer2 toggles OC2B in hardware (no ISR per half-period); beeps stop from the tick hook |
| `src/drivers/digits.*` | Grove 4-digit display (TM1637) on D12 (CLK) / D13 (DIO, shared with the on-board LED) |
| `src/drivers/dip.*` | Grove 6-position DIP switch (0x03) on the software I2C bus, protocol of Seeed's Grove_Multi_Switch library |
| `src/drivers/i2c_slave.*` | Hardware TWI as I2C slave of the RPi (0x42 by default): register write / read handlers called from the ISR, no internal pull-ups |
| `src/drivers/ledbar.*` | Grove LED Bar v2.0 (MY9221) on D0 (data) / D1 (clock), 8-bit brightness per LED |
| `src/drivers/pot.*` | Grove rotary angle sensor on A0: moving average, notches with hysteresis |
| `src/drivers/light.*` | Grove light sensor v1.2 on A1, smoothed by a moving average |
| `lib/FreeRTOS-Kernel` | FreeRTOS kernel and ATMega328 port from the course (only the files we build) |
