/*
 * main.c — RP2040 USB Composite Device
 *
 * Exposes:
 *   • HID Boot-protocol Mouse   (interface 2)
 *   • HID Boot-protocol Keyboard (interface 3)
 *   • CDC Serial Port            (interfaces 0+1)
 *
 * The CDC port accepts simple text commands to control the HID devices.
 *
 * ─── CDC COMMAND PROTOCOL ────────────────────────────────────────────
 *
 *  Commands are newline-terminated ASCII strings ('\n' or '\r\n').
 *
 *  Mouse commands
 *  ──────────────
 *    M <dx> <dy>                Move mouse by (dx, dy) pixels
 *    M <dx> <dy> <buttons>     Move + set button mask
 *    M <dx> <dy> <buttons> <wheel>   Move + buttons + vertical scroll
 *
 *    dx, dy    : signed integers  –127 … +127
 *    buttons   : bitmask  (bit0 = left, bit1 = right, bit2 = middle)
 *    wheel     : signed integer   –127 … +127
 *
 *    Examples:
 *      M 10 -5          — move right 10, up 5
 *      M 0 0 1          — left-click (press)
 *      M 0 0 0          — release all buttons
 *      M 0 0 0 -3       — scroll down 3 ticks
 *
 *  Keyboard commands
 *  ─────────────────
 *    K <modifier> <keycode> [keycode …]   Press key(s)
 *    K 0 0                                Release all keys
 *
 *    modifier  : HID modifier bitmask (0x00–0xFF)
 *                  bit0 = L-Ctrl, bit1 = L-Shift, bit2 = L-Alt,
 *                  bit3 = L-GUI,  bit4 = R-Ctrl  …
 *    keycode   : HID usage ID (decimal), up to 6 simultaneous keys
 *
 *    Examples:
 *      K 0 4              — press 'a' (HID keycode 0x04)
 *      K 0 0              — release
 *      K 2 4              — Shift + 'a' → 'A'
 *      K 1 4 5            — Ctrl+a+b
 *
 *  LED query
 *  ─────────
 *    L                    — prints current keyboard LED state
 *
 * ─────────────────────────────────────────────────────────────────────
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"
#include "bsp/board.h"
#include "tusb.h"

#include "usb_descriptors.h"

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

static uint8_t keyboard_leds = 0;      /* LED state from host */

/* CDC line buffer */
#define CDC_BUF_SIZE 128
static char     cdc_buf[CDC_BUF_SIZE];
static uint32_t cdc_buf_pos = 0;

/* ------------------------------------------------------------------ */
/*  Forward declarations                                               */
/* ------------------------------------------------------------------ */
static void cdc_task(void);
static void process_command(const char *line);
static void send_mouse_report(int8_t dx, int8_t dy, uint8_t buttons, int8_t wheel);
static void send_keyboard_report(uint8_t modifier, const uint8_t keycodes[6]);
static void cdc_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void led_heartbeat_task(void);

/* ------------------------------------------------------------------ */
/*  Main                                                               */
/* ------------------------------------------------------------------ */
int main(void) {
    board_init();
    tusb_init();

    while (1) {
        tud_task();             /* TinyUSB device task */
        cdc_task();             /* read & parse CDC data */
        led_heartbeat_task();   /* blink on-board LED */
    }

    return 0;
}

/* ------------------------------------------------------------------ */
/*  CDC helpers                                                        */
/* ------------------------------------------------------------------ */

static void cdc_printf(const char *fmt, ...) {
    char tmp[128];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n > 0) {
        tud_cdc_write(tmp, (uint32_t)n);
        tud_cdc_write_flush();
    }
}

/* ------------------------------------------------------------------ */
/*  CDC task — accumulate bytes, dispatch on newline                    */
/* ------------------------------------------------------------------ */
static void cdc_task(void) {
    if (!tud_cdc_connected() || !tud_cdc_available()) return;

    while (tud_cdc_available()) {
        char ch;
        uint32_t count = tud_cdc_read(&ch, 1);
        if (count == 0) break;

        if (ch == '\r') continue;               /* ignore CR */

        if (ch == '\n') {
            cdc_buf[cdc_buf_pos] = '\0';
            if (cdc_buf_pos > 0) {
                process_command(cdc_buf);
            }
            cdc_buf_pos = 0;
            continue;
        }

        if (cdc_buf_pos < CDC_BUF_SIZE - 1) {
            cdc_buf[cdc_buf_pos++] = ch;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Command parser                                                     */
/* ------------------------------------------------------------------ */
static void process_command(const char *line) {
    char cmd = line[0];
    const char *args = (line[1] == ' ') ? &line[2] : &line[1];

    switch (cmd) {
        /* --- Mouse --- */
        case 'M':
        case 'm': {
            int dx = 0, dy = 0, buttons = 0, wheel = 0;
            int parsed = sscanf(args, "%d %d %d %d", &dx, &dy, &buttons, &wheel);
            if (parsed < 2) {
                cdc_printf("ERR: M <dx> <dy> [buttons] [wheel]\r\n");
                break;
            }

            /* Clamp to int8 range */
            if (dx < -127) dx = -127; if (dx > 127) dx = 127;
            if (dy < -127) dy = -127; if (dy > 127) dy = 127;
            if (wheel < -127) wheel = -127; if (wheel > 127) wheel = 127;

            send_mouse_report((int8_t)dx, (int8_t)dy,
                              (uint8_t)(buttons & 0x07), (int8_t)wheel);
            cdc_printf("OK M %d %d %d %d\r\n", dx, dy, buttons, wheel);
            break;
        }

        /* --- Keyboard --- */
        case 'K':
        case 'k': {
            uint8_t modifier = 0;
            uint8_t keycodes[6] = {0};
            int vals[8];
            int n = sscanf(args, "%d %d %d %d %d %d %d %d",
                           &vals[0], &vals[1], &vals[2], &vals[3],
                           &vals[4], &vals[5], &vals[6], &vals[7]);
            if (n < 2) {
                cdc_printf("ERR: K <modifier> <keycode> [keycode …]\r\n");
                break;
            }
            modifier = (uint8_t)(vals[0] & 0xFF);
            for (int i = 1; i < n && (i - 1) < 6; i++) {
                keycodes[i - 1] = (uint8_t)(vals[i] & 0xFF);
            }

            send_keyboard_report(modifier, keycodes);
            cdc_printf("OK K mod=0x%02X keys=%d,%d,%d,%d,%d,%d\r\n",
                       modifier,
                       keycodes[0], keycodes[1], keycodes[2],
                       keycodes[3], keycodes[4], keycodes[5]);
            break;
        }

        /* --- LED query --- */
        case 'L':
        case 'l':
            cdc_printf("LEDS 0x%02X (num=%d caps=%d scroll=%d)\r\n",
                       keyboard_leds,
                       (keyboard_leds & KEYBOARD_LED_NUMLOCK)    ? 1 : 0,
                       (keyboard_leds & KEYBOARD_LED_CAPSLOCK)   ? 1 : 0,
                       (keyboard_leds & KEYBOARD_LED_SCROLLLOCK) ? 1 : 0);
            break;

        /* --- Help / unknown --- */
        default:
            cdc_printf("ERR: unknown cmd '%c'. Use M/K/L\r\n", cmd);
            break;
    }
}

/* ------------------------------------------------------------------ */
/*  HID report senders                                                 */
/* ------------------------------------------------------------------ */

static void send_mouse_report(int8_t dx, int8_t dy, uint8_t buttons, int8_t wheel) {
    /* Wait until the previous report for this instance has been sent */
    if (!tud_hid_n_ready(HID_INST_MOUSE)) return;

    tud_hid_n_mouse_report(HID_INST_MOUSE, 0, buttons, dx, dy, wheel, 0);
}

static void send_keyboard_report(uint8_t modifier, const uint8_t keycodes[6]) {
    if (!tud_hid_n_ready(HID_INST_KEYBOARD)) return;

    tud_hid_n_keyboard_report(HID_INST_KEYBOARD, 0, modifier, (uint8_t *)keycodes);
}

/* ------------------------------------------------------------------ */
/*  TinyUSB HID callbacks                                              */
/* ------------------------------------------------------------------ */

/*
 * Invoked when the host sends a SET_REPORT or an output report on the
 * interrupt-OUT endpoint (e.g. keyboard LEDs).
 */
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                            hid_report_type_t report_type,
                            uint8_t const *buffer, uint16_t bufsize)
{
    (void)report_id;

    if (instance == HID_INST_KEYBOARD &&
        report_type == HID_REPORT_TYPE_OUTPUT && bufsize >= 1) {
        keyboard_leds = buffer[0];
    }
}

/*
 * Invoked when the host sends a GET_REPORT control request.
 * Return a zero-filled report.
 */
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                                hid_report_type_t report_type,
                                uint8_t *buffer, uint16_t reqlen)
{
    (void)instance; (void)report_id; (void)report_type;
    memset(buffer, 0, reqlen);
    return reqlen;
}

/* ------------------------------------------------------------------ */
/*  CDC callbacks                                                      */
/* ------------------------------------------------------------------ */

/* Invoked when CDC line state changes (DTR/RTS). */
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    (void)itf; (void)rts;

    if (dtr) {
        /* Terminal connected — send a welcome banner */
        cdc_printf("\r\n=== RP2040 HID+CDC ready ===\r\n");
        cdc_printf("Commands: M dx dy [btn] [wheel] | K mod key... | L\r\n\r\n");
    }
}

/* Invoked when CDC data is received (optional — we poll in cdc_task). */
void tud_cdc_rx_cb(uint8_t itf) { (void)itf; }

/* ------------------------------------------------------------------ */
/*  LED heartbeat (blink on-board LED)                                 */
/* ------------------------------------------------------------------ */
static void led_heartbeat_task(void) {
    static uint32_t start_ms = 0;
    static bool led_state = false;

    if (get_absolute_time() - start_ms < 500) return;
    start_ms = get_absolute_time();

    led_state = !led_state;
    board_led_write(led_state);
}
