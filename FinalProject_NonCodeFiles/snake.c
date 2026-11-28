/*
 * Snake "Game Boy" - ATmega328P
 *
 *   Display : Nokia 5110 (PCD8544), hardware SPI
 *   Score   : Digilent Pmod SSD two-digit seven-segment, GPIO on PORTD
 *   Input   : analog joystick (KY-023 style), SW button pauses
 *   Sound   : piezo buzzer on OC1A (Timer1 toggles the pin in hardware)
 *
 * Pin map (matches the schematic)
 *   PD0..PD6  -> Pmod SSD AA..AG (segments a..g)
 *   PD7       -> Pmod SSD C (digit select)
 *   PB0       -> Nokia D/C
 *   PB2       -> Nokia SCE
 *   PB3       -> Nokia DN (MOSI)
 *   PB5       -> Nokia SCLK
 *   PC3       -> Nokia RST
 *   PC0       -> joystick VRx (ADC0)
 *   PC1       -> joystick VRy (ADC1)
 *   PC2       -> joystick SW (internal pull-up, active low)
 *   PB1       -> buzzer lead 1 through ~1k (OC1A), lead 2 to GND
 *
 * Build (avr-gcc):
 *   avr-gcc -mmcu=atmega328p -Os -Wall -Wextra -o snake.elf snake.c
 *   avr-objcopy -O ihex -R .eeprom snake.elf snake.hex
 *   avrdude -c snap_isp -p m328p -U flash:w:snake.hex
 *
 * Clock: a new ATmega328P runs from the internal 8 MHz oscillator with the
 * CKDIV8 fuse set, i.e. 1 MHz. F_CPU below matches that. If you clear CKDIV8
 * (lfuse 0xE2) change F_CPU to 8000000UL. 1 MHz, 8 MHz and 16 MHz all work.
 */

#ifndef F_CPU
#define F_CPU 1000000UL
#endif

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Tunables                                                            */
/* ------------------------------------------------------------------ */

/* Grid: 14 x 8 cells of 6 px fills the 84 x 48 display exactly. */
#define COLS        14
#define ROWS        8
#define CELL        6
#define MAX_LEN     (COLS * ROWS)
#define START_LEN   3

#define LCD_W       84
#define LCD_H       48
#define LCD_VOP     0xB1        /* contrast: 0x80 | Vop. Try 0xB0..0xBF. */

#define JOY_THRESH  200         /* deflection (out of +-512) that counts */
/* If the stick moves the snake the wrong way, enable these: */
/* #define JOY_SWAP_XY   */
/* #define JOY_INVERT_X  */
/* #define JOY_INVERT_Y  */

/* If the score digits show swapped (ones on the left), enable this: */
/* #define SWAP_DIGITS   */

#define MUX_MS      2           /* each digit is lit for 2 ms (250 Hz) */

#define APPLE_BEEP_HZ   2000
#define APPLE_BEEP_MS   500
#define OVER_BEEP_HZ    400
#define OVER_BEEP_MS    800
#define WIN_BEEP_HZ     3000
#define WIN_BEEP_MS     1000

/* ------------------------------------------------------------------ */
/* Pin helpers                                                         */
/* ------------------------------------------------------------------ */

#define LCD_DC_HI()   (PORTB |=  (1 << PB0))
#define LCD_DC_LO()   (PORTB &= ~(1 << PB0))
#define LCD_SCE_HI()  (PORTB |=  (1 << PB2))
#define LCD_SCE_LO()  (PORTB &= ~(1 << PB2))
#define LCD_RST_HI()  (PORTC |=  (1 << PC3))
#define LCD_RST_LO()  (PORTC &= ~(1 << PC3))

#define SW_PRESSED()  ((PINC & (1 << PC2)) == 0)

/* ------------------------------------------------------------------ */
/* Timer0: 1 ms tick, score display multiplexing, buzzer timeout       */
/* ------------------------------------------------------------------ */

#if F_CPU == 1000000UL
  #define T0_CS   (1 << CS01)                    /* clk/8  */
  #define T0_DIV  8UL
#else
  #define T0_CS   ((1 << CS01) | (1 << CS00))    /* clk/64 */
  #define T0_DIV  64UL
#endif
#if (F_CPU / T0_DIV / 1000UL) > 256UL
  #error "Timer0 cannot make a 1 ms tick at this F_CPU"
#endif

#if F_CPU <= 1000000UL
  #define ADC_PS  ((1 << ADPS1) | (1 << ADPS0))                 /* /8   */
#elif F_CPU <= 8000000UL
  #define ADC_PS  ((1 << ADPS2) | (1 << ADPS1))                 /* /64  */
#else
  #define ADC_PS  ((1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0))  /* /128 */
#endif

static volatile uint32_t ms_ticks;
static volatile uint16_t beep_left;
static volatile uint8_t  pat_c_low;    /* segments shown while C = 0 */
static volatile uint8_t  pat_c_high;   /* segments shown while C = 1 */

ISR(TIMER0_COMPA_vect)
{
    static uint8_t div, which;

    ms_ticks++;

    if (beep_left && --beep_left == 0) {
        TCCR1A = 0;                    /* release OC1A; PB1 latch is 0 */
        TCCR1B = 0;
    }

    if (++div >= MUX_MS) {
        div = 0;
        which ^= 1;
        PORTD = 0;                     /* blank first to avoid ghosting */
        PORTD = which ? (uint8_t)(pat_c_high | 0x80) : pat_c_low;
    }
}

static uint32_t millis(void)
{
    uint8_t s = SREG;
    cli();
    uint32_t m = ms_ticks;
    SREG = s;
    return m;
}

/* ------------------------------------------------------------------ */
/* Seven-segment score                                                 */
/* ------------------------------------------------------------------ */

/* bit0 = a ... bit6 = g, common cathode: 1 = lit */
static const uint8_t SEG[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

static void score_display(uint16_t score)
{
    if (score > 99) score = 99;
    uint8_t tens = SEG[score / 10];
    uint8_t ones = SEG[score % 10];
#ifdef SWAP_DIGITS
    pat_c_low = ones;  pat_c_high = tens;
#else
    pat_c_low = tens;  pat_c_high = ones;
#endif
}

/* ------------------------------------------------------------------ */
/* Buzzer (Timer1 CTC, toggle OC1A on compare match)                   */
/* ------------------------------------------------------------------ */

static void beep(uint16_t freq_hz, uint16_t dur_ms)
{
    uint16_t top = (uint16_t)(F_CPU / (2UL * freq_hz)) - 1;
    uint8_t s = SREG;
    cli();
    TCCR1B = 0;
    TCNT1  = 0;
    OCR1A  = top;
    TCCR1A = (1 << COM1A0);
    TCCR1B = (1 << WGM12) | (1 << CS10);
    beep_left = dur_ms;
    SREG = s;
}

/* ------------------------------------------------------------------ */
/* ADC / joystick                                                      */
/* ------------------------------------------------------------------ */

static uint16_t adc_read(uint8_t ch)
{
    ADMUX = (1 << REFS0) | (ch & 0x0F);       /* AVCC reference */
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC)) { }
    return ADC;
}

enum { DIR_UP = 0, DIR_RIGHT = 1, DIR_DOWN = 2, DIR_LEFT = 3, NO_DIR = 0xFF };
static const int8_t DX[4] = { 0, 1, 0, -1 };
static const int8_t DY[4] = { -1, 0, 1, 0 };

static uint8_t joy_dir(void)
{
    int16_t jx = (int16_t)adc_read(0) - 512;
    int16_t jy = (int16_t)adc_read(1) - 512;
#ifdef JOY_SWAP_XY
    int16_t t = jx; jx = jy; jy = t;
#endif
#ifdef JOY_INVERT_X
    jx = -jx;
#endif
#ifdef JOY_INVERT_Y
    jy = -jy;
#endif
    int16_t ax = abs(jx), ay = abs(jy);
    if (ax < JOY_THRESH && ay < JOY_THRESH) return NO_DIR;
    if (ax >= ay) return (jx > 0) ? DIR_RIGHT : DIR_LEFT;
    return (jy > 0) ? DIR_DOWN : DIR_UP;
}

/* ------------------------------------------------------------------ */
/* Nokia 5110 (PCD8544)                                                */
/* ------------------------------------------------------------------ */

static uint8_t fb[LCD_W * LCD_H / 8];

static void spi_tx(uint8_t b)
{
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
}

static void lcd_cmd(uint8_t c)
{
    LCD_DC_LO();
    LCD_SCE_LO();
    spi_tx(c);
    LCD_SCE_HI();
}

static void lcd_init(void)
{
    LCD_RST_LO();
    _delay_ms(10);
    LCD_RST_HI();
    _delay_ms(10);

    lcd_cmd(0x21);          /* function set: extended instructions */
    lcd_cmd(LCD_VOP);       /* contrast */
    lcd_cmd(0x04);          /* temperature coefficient */
    lcd_cmd(0x14);          /* bias 1:48 */
    lcd_cmd(0x20);          /* function set: basic, horizontal addressing */
    lcd_cmd(0x0C);          /* normal display mode */
}

static void lcd_flush(void)
{
    lcd_cmd(0x80);          /* X = 0 */
    lcd_cmd(0x40);          /* Y = 0 */
    LCD_DC_HI();
    LCD_SCE_LO();
    for (uint16_t i = 0; i < sizeof fb; i++) spi_tx(fb[i]);
    LCD_SCE_HI();
}

static void fb_clear(void)
{
    memset(fb, 0, sizeof fb);
}

static void fb_px(uint8_t x, uint8_t y, uint8_t on)
{
    if (x >= LCD_W || y >= LCD_H) return;
    uint8_t  m = (uint8_t)(1 << (y & 7));
    uint8_t *p = &fb[(y >> 3) * LCD_W + x];
    if (on) *p |= m; else *p &= (uint8_t)~m;
}

static void fb_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on)
{
    for (uint8_t j = 0; j < h; j++)
        for (uint8_t i = 0; i < w; i++)
            fb_px(x + i, y + j, on);
}

/* ------------------------------------------------------------------ */
/* 5x7 font (only the characters this game prints)                     */
/* ------------------------------------------------------------------ */

static const char FONT_ORDER[] = " 0123456789ACEGIKMNORSTUVWY";

static const uint8_t FONT[] PROGMEM = {
    0x00,0x00,0x00,0x00,0x00,   /* space */
    0x3E,0x51,0x49,0x45,0x3E,   /* 0 */
    0x00,0x42,0x7F,0x40,0x00,   /* 1 */
    0x42,0x61,0x51,0x49,0x46,   /* 2 */
    0x21,0x41,0x45,0x4B,0x31,   /* 3 */
    0x18,0x14,0x12,0x7F,0x10,   /* 4 */
    0x27,0x45,0x45,0x45,0x39,   /* 5 */
    0x3C,0x4A,0x49,0x49,0x30,   /* 6 */
    0x01,0x71,0x09,0x05,0x03,   /* 7 */
    0x36,0x49,0x49,0x49,0x36,   /* 8 */
    0x06,0x49,0x49,0x29,0x1E,   /* 9 */
    0x7E,0x11,0x11,0x11,0x7E,   /* A */
    0x3E,0x41,0x41,0x41,0x22,   /* C */
    0x7F,0x49,0x49,0x49,0x41,   /* E */
    0x3E,0x41,0x49,0x49,0x7A,   /* G */
    0x00,0x41,0x7F,0x41,0x00,   /* I */
    0x7F,0x08,0x14,0x22,0x41,   /* K */
    0x7F,0x02,0x0C,0x02,0x7F,   /* M */
    0x7F,0x04,0x08,0x10,0x7F,   /* N */
    0x3E,0x41,0x41,0x41,0x3E,   /* O */
    0x7F,0x09,0x19,0x29,0x46,   /* R */
    0x46,0x49,0x49,0x49,0x31,   /* S */
    0x01,0x01,0x7F,0x01,0x01,   /* T */
    0x3F,0x40,0x40,0x40,0x3F,   /* U */
    0x1F,0x20,0x40,0x20,0x1F,   /* V */
    0x3F,0x40,0x38,0x40,0x3F,   /* W */
    0x07,0x08,0x70,0x08,0x07    /* Y */
};

static void draw_char(uint8_t x, uint8_t y, char c, uint8_t sc)
{
    uint8_t idx = 0;
    while (FONT_ORDER[idx] && FONT_ORDER[idx] != c) idx++;
    if (!FONT_ORDER[idx]) return;

    for (uint8_t col = 0; col < 5; col++) {
        uint8_t bits = pgm_read_byte(&FONT[idx * 5 + col]);
        for (uint8_t row = 0; row < 7; row++)
            if (bits & (1 << row))
                fb_rect(x + col * sc, y + row * sc, sc, sc, 1);
    }
}

static void draw_text_centered(uint8_t y, const char *s, uint8_t sc)
{
    uint8_t len = (uint8_t)strlen(s);
    int16_t w = (int16_t)len * 6 * sc - sc;
    int16_t x = (LCD_W - w) / 2;
    if (x < 0) x = 0;
    for (uint8_t i = 0; i < len; i++)
        draw_char((uint8_t)(x + i * 6 * sc), y, s[i], sc);
}

/* ------------------------------------------------------------------ */
/* Game state                                                          */
/* ------------------------------------------------------------------ */

static uint8_t  sx[MAX_LEN], sy[MAX_LEN];   /* ring buffer of segments */
static uint8_t  head;                       /* index of the newest segment */
static uint8_t  len;                        /* current snake length */
static uint8_t  ax, ay;                     /* apple cell */
static uint8_t  dir, next_dir;
static uint16_t score;

static uint8_t seg_index(uint8_t k)         /* k-th segment back from head */
{
    return (head >= k) ? (uint8_t)(head - k) : (uint8_t)(head + MAX_LEN - k);
}

static uint8_t occupied(uint8_t x, uint8_t y)
{
    for (uint8_t k = 0; k < len; k++) {
        uint8_t i = seg_index(k);
        if (sx[i] == x && sy[i] == y) return 1;
    }
    return 0;
}

static void place_apple(void)
{
    uint8_t  free_cells = (uint8_t)(MAX_LEN - len);
    uint8_t  r = (uint8_t)(rand() % free_cells);

    for (uint8_t y = 0; y < ROWS; y++) {
        for (uint8_t x = 0; x < COLS; x++) {
            if (occupied(x, y)) continue;
            if (r == 0) { ax = x; ay = y; return; }
            r--;
        }
    }
}

static void new_game(void)
{
    srand((unsigned)(millis() ^ ((uint32_t)adc_read(0) << 4) ^ adc_read(1)));

    len  = START_LEN;
    head = START_LEN - 1;
    for (uint8_t i = 0; i < START_LEN; i++) {
        sx[i] = (uint8_t)(4 + i);
        sy[i] = ROWS / 2;
    }
    dir = next_dir = DIR_RIGHT;
    score = 0;
    score_display(0);
    place_apple();
}

enum { STEP_OK = 0, STEP_DEAD = 1, STEP_WIN = 2 };

static uint8_t game_step(void)
{
    dir = next_dir;
    int8_t nx = (int8_t)sx[head] + DX[dir];
    int8_t ny = (int8_t)sy[head] + DY[dir];

    if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) return STEP_DEAD;

    uint8_t eat = ((uint8_t)nx == ax && (uint8_t)ny == ay);

    /* Hit itself? The tail cell is free to enter unless we are growing. */
    for (uint8_t k = 0; k < len; k++) {
        if (!eat && k == len - 1) break;
        uint8_t i = seg_index(k);
        if (sx[i] == (uint8_t)nx && sy[i] == (uint8_t)ny) return STEP_DEAD;
    }

    head = (uint8_t)((head + 1) % MAX_LEN);
    sx[head] = (uint8_t)nx;
    sy[head] = (uint8_t)ny;

    if (eat) {
        len++;
        score++;
        score_display(score);
        if (len >= MAX_LEN) return STEP_WIN;     /* board is full */
        beep(APPLE_BEEP_HZ, APPLE_BEEP_MS);
        place_apple();
    }
    return STEP_OK;
}

static uint16_t step_interval_ms(void)
{
    uint16_t sub = (uint16_t)(score * 3);
    return (sub > 160) ? 90 : (uint16_t)(250 - sub);
}

/* ------------------------------------------------------------------ */
/* Screens                                                             */
/* ------------------------------------------------------------------ */

static void draw_cell(uint8_t cx, uint8_t cy)
{
    fb_rect(cx * CELL, cy * CELL, CELL - 1, CELL - 1, 1);
}

static void draw_apple(void)
{
    uint8_t x = ax * CELL, y = ay * CELL;
    fb_rect(x, y, CELL - 1, CELL - 1, 1);
    fb_rect(x + 1, y + 1, CELL - 3, CELL - 3, 0);
    fb_px(x + 2, y + 2, 1);
}

static void draw_game(void)
{
    fb_clear();
    for (uint8_t k = 0; k < len; k++) {
        uint8_t i = seg_index(k);
        draw_cell(sx[i], sy[i]);
    }
    if (len < MAX_LEN) draw_apple();
    lcd_flush();
}

static void draw_title(void)
{
    fb_clear();
    draw_text_centered(6,  "SNAKE", 2);
    draw_text_centered(28, "MOVE STICK", 1);
    draw_text_centered(38, "TO START", 1);
    lcd_flush();
}

static void draw_end(const char *l1, const char *l2)
{
    char buf[12] = "SCORE ";
    uint16_t s = score;
    uint8_t n = 6;
    if (s >= 100) buf[n++] = (char)('0' + s / 100);
    if (s >= 10)  buf[n++] = (char)('0' + (s / 10) % 10);
    buf[n++] = (char)('0' + s % 10);
    buf[n] = 0;

    fb_clear();
    draw_text_centered(2,  l1, 2);
    draw_text_centered(20, l2, 2);
    draw_text_centered(40, buf, 1);
    lcd_flush();
}

/* ------------------------------------------------------------------ */
/* Hardware init                                                       */
/* ------------------------------------------------------------------ */

static void hw_init(void)
{
    /* Score display: all of PORTD are outputs */
    DDRD  = 0xFF;
    PORTD = 0x00;

    /* PB0 D/C, PB1 buzzer (latch stays 0), PB2 SCE, PB3 MOSI, PB5 SCK */
    DDRB  = (1 << PB0) | (1 << PB1) | (1 << PB2) | (1 << PB3) | (1 << PB5);
    PORTB = (1 << PB2);                       /* SCE idle high */

    /* PC3 LCD reset (out), PC0/PC1 joystick (in), PC2 SW (in + pull-up) */
    DDRC  = (1 << PC3);
    PORTC = (1 << PC3) | (1 << PC2);
    DIDR0 = (1 << ADC0D) | (1 << ADC1D);

    /* SPI master, mode 0, MSB first, clk/4 */
    SPCR = (1 << SPE) | (1 << MSTR);

    /* ADC */
    ADCSRA = (1 << ADEN) | ADC_PS;

    /* Timer0: CTC, 1 ms */
    TCCR0A = (1 << WGM01);
    OCR0A  = (uint8_t)(F_CPU / T0_DIV / 1000UL - 1);
    TCCR0B = T0_CS;
    TIMSK0 = (1 << OCIE0A);

    score_display(0);
    sei();

    lcd_init();
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

typedef enum { S_TITLE, S_PLAY, S_OVER, S_WIN } state_t;

int main(void)
{
    state_t  state = S_TITLE;
    uint32_t next_step = 0, end_ms = 0, sw_ms = 0;
    uint8_t  paused = 0, sw_prev = 0;

    hw_init();
    draw_title();

    for (;;) {
        uint32_t now = millis();

        switch (state) {

        case S_TITLE:
            if (SW_PRESSED() || joy_dir() != NO_DIR) {
                new_game();
                sw_prev = SW_PRESSED();
                sw_ms = now;
                paused = 0;
                draw_game();
                next_step = now + step_interval_ms();
                state = S_PLAY;
            }
            break;

        case S_PLAY: {
            uint8_t d = joy_dir();
            if (d != NO_DIR && d != (uint8_t)((dir + 2) & 3)) next_dir = d;

            uint8_t sw = SW_PRESSED();
            if (sw && !sw_prev && (now - sw_ms) > 50) {
                sw_ms = now;
                paused ^= 1;
                lcd_cmd(paused ? 0x0D : 0x0C);   /* inverse video while paused */
                if (!paused) next_step = now + step_interval_ms();
            }
            sw_prev = sw;

            if (!paused && (int32_t)(now - next_step) >= 0) {
                uint8_t r = game_step();
                if (r == STEP_OK) {
                    draw_game();
                    next_step = now + step_interval_ms();
                } else if (r == STEP_WIN) {
                    draw_game();
                    beep(WIN_BEEP_HZ, WIN_BEEP_MS);
                    draw_end("YOU", "WIN");
                    end_ms = now;
                    state = S_WIN;
                } else {
                    beep(OVER_BEEP_HZ, OVER_BEEP_MS);
                    draw_end("GAME", "OVER");
                    end_ms = now;
                    state = S_OVER;
                }
            }
            break;
        }

        case S_OVER:
        case S_WIN:
            if ((now - end_ms) > 1500 && (SW_PRESSED() || joy_dir() != NO_DIR)) {
                new_game();
                sw_prev = SW_PRESSED();
                sw_ms = now;
                paused = 0;
                draw_game();
                next_step = now + step_interval_ms();
                state = S_PLAY;
            }
            break;
        }
    }
}
