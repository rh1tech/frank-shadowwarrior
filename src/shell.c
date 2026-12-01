/*
 * frank-shadowwarrior — the boot shell, in the game's look: a crimson field
 * with a black brush band across it (the game's own menu), SHADOW WARRIOR in
 * red on the band between two yin-yangs, the boot log in a black lacquer
 * panel trimmed in gold, and cherry blossom petals drifting down; and the
 * error screens (no SD card, missing game data, a fatal game error), drawn
 * into the frame on screen with their own palette until the game shows its
 * first frame.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The petals move in the scanout's frame callback, on core 1, so they keep
 * going while core 0 is busy: that code and its data are in SRAM (an
 * interrupt on core 1 must never wait for the flash), and it draws only
 * outside the panel and the footer, where core 0 writes. It draws on the
 * background only, behind the title (title_mask, made once in SRAM), and
 * erases by drawing the background again (bg() is a function of the
 * position: no copy of the screen).
 */
#include "shell.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/stdlib.h"

#include "display.h"
#include "font6x8.h"

#ifndef FRANK_SW_VERSION
#define FRANK_SW_VERSION "?"
#endif
#ifndef FRANK_BOARD_ID
#define FRANK_BOARD_ID "?"
#endif

#define W DISPLAY_W
#define H DISPLAY_H

enum {
    C_BG = 0,    /* black: the bands */
    C_TEXT,      /* parchment */
    C_HI,        /* bright red */
    C_ERR,       /* hot red */
    C_DIM,       /* faded parchment */
    C_PANEL,     /* black lacquer */
    C_GOLD,      /* the panel's trim */
    C_GOLD_DK,
    C_RED_LINE,
    C_ERRBAR,
    C_WHITE,
    C_YIN,       /* the yin-yang's dark half */
    C_PETAL0,    /* cherry blossom, shadow .. light */
    C_PETAL1,
    C_PETAL2,
    C_TGLOW,     /* the title's dark red rim */
    C_FIELD,     /* 32 shades of the crimson field, dark .. light */
    C_TITLE = C_FIELD + 32, /* TITLE_ROWS rows of the title's gradient */
};
#define TITLE_ROWS 24

/* layout (320x200) */
#define BAND_Y0 6        /* the title's black band */
#define BAND_Y1 40
#define TITLE_Y 11       /* 8 rows at 3x: to 35 */
#define PX0 24           /* the panel */
#define PY0 45
#define PX1 (W - 24)
#define PY1 170
#define FOOT_Y0 173      /* the footer's band */
#define TX0 (PX0 + 7)
#define TX1 (PX1 - 7)
#define SUB_Y (PY0 + 6)
#define SEP1_Y (SUB_Y + 19)
#define LOG_BOTTOM (PY1 - 5)
#define LOG_COLS ((TX1 - TX0) / 6)

static uint8_t *scr;
static int log_y0, log_rows, log_col, log_row;
static uint32_t shown_us;
bool shell_active;

/* ---- The background (core 0 draws it once, core 1 again behind petals) ---- */

/* the crimson field (shaded to dark at the top and bottom, a soft grain)
 * and the two black brush bands with ragged edges */
static uint32_t __not_in_flash_func(hash2)(uint32_t x, uint32_t y) {
    uint32_t h = x * 0x9e3779b1u ^ y * 0x85ebca77u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}

/* tables made once (bg_tables): the field's shade by row, the bands'
 * ragged edges by column, so that bg() on core 1 is a few loads */
static uint8_t row_shade[H];
static uint8_t col_rag[W];

static void bg_tables(void) {
    for (int y = 0; y < H; y++) {
        int d = y - 80;
        if (d < 0) d = -d;
        const int shade = 31 - d * 31 / 110;
        row_shade[y] = (uint8_t)(shade < 1 ? 1 : shade > 30 ? 30 : shade);
    }
    for (int x = 0; x < W; x++) col_rag[x] = (uint8_t)hash2((uint32_t)x >> 1, 7u);
}

static uint8_t __not_in_flash_func(bg)(int x, int y) {
    const uint32_t r = col_rag[x];
    if (y >= BAND_Y0 + (int)(r & 3) && y < BAND_Y1 - (int)((r >> 4) & 3)) return C_BG;
    if (y >= FOOT_Y0 + (int)((r >> 2) & 1)) return C_BG;
    /* a soft grain on the field: one pixel in eight a shade lighter */
    uint32_t h = (uint32_t)x * 0x9e3779b1u + (uint32_t)y * 0x85ebca77u;
    h ^= h >> 15;
    return (uint8_t)(C_FIELD + row_shade[y] + ((h & 7) == 0));
}

/* the title and the emblems, a bit per pixel, so that petals pass behind
 * them (only the band's rows are marked) */
static uint8_t title_mask[W * (BAND_Y1 - BAND_Y0) / 8];

static bool __not_in_flash_func(masked)(int x, int y) {
    if (y < BAND_Y0 || y >= BAND_Y1) return false;
    const int i = (y - BAND_Y0) * W + x;
    return (title_mask[i >> 3] >> (i & 7)) & 1;
}

static bool __not_in_flash_func(petal_area)(int x, int y) {
    if ((unsigned)x >= W || (unsigned)y >= FOOT_Y0) return false;
    if (x >= PX0 - 1 && x <= PX1 && y >= PY0 - 1 && y <= PY1) return false;
    return !masked(x, y);
}

/* ---- Petals (core 1, in the frame callback) ---- */

#define NPETALS 30

typedef struct {
    int16_t x, y;       /* in 1/16 pixels */
    int16_t px, py;     /* where it was drawn (pixels), -1: not drawn */
    uint8_t speed;      /* 1/16 pixels a frame down */
    uint8_t phase;      /* its sway */
    uint8_t shape;
} petal_t;

static petal_t petals[NPETALS];
static uint32_t petal_seed = 0x6d2b79f5u;
static uint8_t *volatile petal_scr;
static uint32_t petal_frame;

/* a sway of +-1.5 pixels, 64 steps (no flash: a table in SRAM) */
static const int8_t __not_in_flash("petals") sway[64] = {
    0, 2, 5, 7, 9, 11, 13, 15, 17, 18, 20, 21, 22, 23, 23, 24, 24, 24, 23, 23, 22, 21, 20, 18,
    17, 15, 13, 11, 9, 7, 5, 2, 0, -2, -5, -7, -9, -11, -13, -15, -17, -18, -20, -21, -22, -23,
    -23, -24, -24, -24, -23, -23, -22, -21, -20, -18, -17, -15, -13, -11, -9, -7, -5, -2,
};

static uint32_t __not_in_flash_func(petal_rand)(void) {
    petal_seed ^= petal_seed << 13;
    petal_seed ^= petal_seed >> 17;
    petal_seed ^= petal_seed << 5;
    return petal_seed;
}

static void __not_in_flash_func(petal_spawn)(petal_t *p, bool anywhere) {
    const uint32_t r = petal_rand();
    p->x = (int16_t)((r % W) << 4);
    p->y = (int16_t)(anywhere ? (int)((r >> 9) % FOOT_Y0) << 4 : -(int)((r >> 9) % 40) << 4);
    p->speed = (uint8_t)(4 + (r >> 18) % 9);
    p->phase = (uint8_t)(r >> 24);
    p->shape = (uint8_t)((r >> 30) & 1);
}

/* a petal: six pixels, a lit edge and a shadow, in two poses */
#define PETAL_PX 6
static const int8_t __not_in_flash("petals") petal_px[2][PETAL_PX][3] = {
    {{1, 0, C_PETAL2}, {2, 0, C_PETAL2}, {0, 1, C_PETAL1}, {1, 1, C_PETAL1}, {2, 1, C_PETAL1}, {1, 2, C_PETAL0}},
    {{0, 0, C_PETAL2}, {1, 0, C_PETAL1}, {1, 1, C_PETAL1}, {2, 1, C_PETAL1}, {2, 2, C_PETAL0}, {3, 2, C_PETAL0}},
};

static void __not_in_flash_func(petal_draw)(uint8_t *f, const petal_t *p, bool erase) {
    for (int k = 0; k < PETAL_PX; k++) {
        const int x = p->px + petal_px[p->shape][k][0], y = p->py + petal_px[p->shape][k][1];
        if (!petal_area(x, y)) continue;
        f[y * W + x] = erase ? bg(x, y) : (uint8_t)petal_px[p->shape][k][2];
    }
}

static void __not_in_flash_func(petals_frame)(void) {
    uint8_t *f = petal_scr;
    if (!f) return;
    petal_frame++;
    /* half the petals each frame: the hook runs in the scanout's frame
     * callback, which must stay short */
    for (int i = (int)(petal_frame & 1); i < NPETALS; i += 2) {
        petal_t *p = &petals[i];
        p->y = (int16_t)(p->y + 2 * p->speed);
        p->phase++;
        const int x = ((p->x + sway[p->phase & 63]) >> 4) + (int)((petal_frame >> 3) % W) / 64;
        const int y = p->y >> 4;
        if (x == p->px && y == p->py) continue;
        if (p->px >= 0) petal_draw(f, p, true);
        if ((p->phase & 31) == 0) p->shape ^= 1;   /* tumbling */
        p->px = (int16_t)x;
        p->py = (int16_t)y;
        if (y >= FOOT_Y0) {
            p->px = -1;
            petal_spawn(p, false);
            continue;
        }
        petal_draw(f, p, false);
    }
}

static void petals_stop(void) {
    display_set_vsync_hook(NULL);
    petal_scr = NULL;
}

static void petals_start(uint8_t *f) {
    for (int i = 0; i < NPETALS; i++) {
        petal_spawn(&petals[i], true);
        petals[i].px = -1;
    }
    petal_scr = f;
    display_set_vsync_hook(petals_frame);
}

/* ---- Drawing ---- */

static void fill(int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y < y1; y++) memset(scr + y * W + x0, c, (size_t)(x1 - x0));
}

static void put(int x, int y, uint8_t c) {
    if ((unsigned)x < W && (unsigned)y < H) scr[y * W + x] = c;
}

static void mark(int x, int y) {
    if ((unsigned)x >= W || y < BAND_Y0 || y >= BAND_Y1) return;
    const int i = (y - BAND_Y0) * W + x;
    title_mask[i >> 3] |= (uint8_t)(1u << (i & 7));
}

static uint8_t pal_rgb[256 * 3];

static void palette(void) {
    static const uint8_t base[C_FIELD * 3] = {
        0, 0, 0,        /* bands */
        232, 214, 178,  /* text: parchment */
        255, 72, 48,    /* highlight */
        255, 40, 24,    /* error */
        150, 132, 104,  /* dim */
        10, 6, 6,       /* lacquer */
        214, 172, 86,   /* gold */
        120, 88, 36,
        150, 14, 10,    /* the red line */
        140, 10, 6,     /* error bar */
        255, 255, 255,  /* white (the yin-yang's light half) */
        24, 18, 18,     /* yin */
        176, 92, 118,   /* petals */
        236, 150, 176,
        255, 214, 226,
        70, 0, 0,       /* the title's rim */
    };
    memset(pal_rgb, 0, sizeof(pal_rgb));
    memcpy(pal_rgb, base, sizeof(base));
    for (int i = 0; i < 32; i++) {         /* the field: dark crimson .. crimson */
        uint8_t *p = pal_rgb + (C_FIELD + i) * 3;
        p[0] = (uint8_t)(40 + i * 4);
        p[1] = (uint8_t)(2 + i / 4);
        p[2] = (uint8_t)(4 + i / 3);
    }
    for (int i = 0; i < TITLE_ROWS; i++) { /* the title: orange-red .. deep red */
        uint8_t *p = pal_rgb + (C_TITLE + i) * 3;
        p[0] = (uint8_t)(255 - i * 3);
        p[1] = (uint8_t)(i < 4 ? 120 - i * 20 : 40 - i);
        p[2] = (uint8_t)(i < 4 ? 60 - i * 10 : 18);
    }
    display_set_palette(pal_rgb, 0, 256);
}

static void glyph(int x, int y, char ch, uint8_t c) {
    unsigned u = (unsigned char)ch;
    const uint8_t *g = font6x8[(u >= 32 && u < 127) ? u - 32 : '?' - 32];
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 6; k++)
            if (g[r] & (0x80 >> k)) scr[(y + r) * W + x + k] = c;
}

static void text(int x, int y, const char *s, uint8_t c) {
    for (; *s; s++, x += 6) glyph(x, y, *s, c);
}

static void text_center(int y, const char *s, uint8_t c) {
    text((W - 6 * (int)strlen(s)) / 2, y, s, c);
}

/* The title: the font at 3x, a dark red rim, the gradient by row. */
#define T_SCALE 3
static bool title_bit(const char *s, int n, int tx, int ty) {
    if (tx < 0 || ty < 0 || ty >= 8 * T_SCALE || tx >= n * 6 * T_SCALE) return false;
    const int ci = tx / (6 * T_SCALE), k = (tx % (6 * T_SCALE)) / T_SCALE;
    const uint8_t *g = font6x8[(unsigned char)s[ci] - 32];
    return (g[ty / T_SCALE] & (0x80 >> k)) != 0;
}

static void title(const char *s, int x0) {
    const int n = (int)strlen(s), tw = n * 6 * T_SCALE, th = 8 * T_SCALE;
    for (int ty = -1; ty <= th; ty++)
        for (int tx = -1; tx <= tw; tx++) {
            const int x = x0 + tx, y = TITLE_Y + ty;
            if (title_bit(s, n, tx, ty)) {
                put(x, y, (uint8_t)(C_TITLE + ty));
                mark(x, y);
            } else if (title_bit(s, n, tx - 1, ty) || title_bit(s, n, tx + 1, ty) ||
                       title_bit(s, n, tx, ty - 1) || title_bit(s, n, tx, ty + 1)) {
                put(x, y, C_TGLOW);
                mark(x, y);
            }
        }
}

/* A yin-yang, radius r: the light half on the left, a dark rim, the two dots. */
static void yinyang(int cx, int cy, int r) {
    for (int dy = -r - 1; dy <= r + 1; dy++)
        for (int dx = -r - 1; dx <= r + 1; dx++) {
            const int d2 = dx * dx + dy * dy;
            if (d2 > (r + 1) * (r + 1)) continue;
            uint8_t c;
            if (d2 > r * r) {
                c = C_TGLOW;                              /* the rim */
            } else {
                /* the S: the upper half-circle dark, the lower light, by x side */
                const int du = dx * dx + (dy + r / 2) * (dy + r / 2);
                const int dl = dx * dx + (dy - r / 2) * (dy - r / 2);
                const int h2 = (r / 2) * (r / 2);
                bool light = dx < 0;
                if (du <= h2) light = false;
                if (dl <= h2) light = true;
                if (du <= h2 / 9) light = true;           /* the dots */
                if (dl <= h2 / 9) light = false;
                c = light ? C_WHITE : C_YIN;
            }
            put(cx + dx, cy + dy, c);
            mark(cx + dx, cy + dy);
        }
}

static void separator(int y) {
    fill(TX0, y, TX1, y + 1, C_RED_LINE);
}

/* a gold corner ornament: an L with a notch, mirrored by (sx, sy) */
static void corner(int x, int y, int sx, int sy) {
    for (int i = 0; i < 9; i++) {
        put(x + sx * i, y, C_GOLD);
        put(x, y + sy * i, C_GOLD);
    }
    for (int i = 2; i < 6; i++) {
        put(x + sx * i, y + sy * 2, C_GOLD_DK);
        put(x + sx * 2, y + sy * i, C_GOLD_DK);
    }
    put(x + sx * 3, y + sy * 3, C_GOLD);
}

/* the panel: black lacquer, a gold line, a red line inside it, gold corners */
static void panel(void) {
    fill(PX0, PY0, PX1, PY1, C_PANEL);
    fill(PX0, PY0, PX1, PY0 + 1, C_GOLD_DK);
    fill(PX0, PY1 - 1, PX1, PY1, C_GOLD_DK);
    fill(PX0, PY0, PX0 + 1, PY1, C_GOLD_DK);
    fill(PX1 - 1, PY0, PX1, PY1, C_GOLD_DK);
    fill(PX0 + 2, PY0 + 2, PX1 - 2, PY0 + 3, C_RED_LINE);
    fill(PX0 + 2, PY1 - 3, PX1 - 2, PY1 - 2, C_RED_LINE);
    fill(PX0 + 2, PY0 + 2, PX0 + 3, PY1 - 2, C_RED_LINE);
    fill(PX1 - 3, PY0 + 2, PX1 - 2, PY1 - 2, C_RED_LINE);
    corner(PX0, PY0, 1, 1);
    corner(PX1 - 1, PY0, -1, 1);
    corner(PX0, PY1 - 1, 1, -1);
    corner(PX1 - 1, PY1 - 1, -1, -1);
}

static void footer(const char *hint) {
    char line[64];
    if (hint) {
        text_center(FOOT_Y0 + 2, hint, C_HI);
    } else {
        const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
        const unsigned psram = sys / ((qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB);
        const unsigned flash = sys / ((qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB);
        /* the board's short name: frank-sdk's full one does not fit the line */
        snprintf(line, sizeof(line), "FRANK %s  CPU %u  PSRAM %u  FLASH %u MHz", FRANK_BOARD_ID, sys, psram, flash);
        text_center(FOOT_Y0 + 2, line, C_DIM);
    }
    text_center(FOOT_Y0 + 11, "Port (c) 2026 Mikhail Matveev", C_TEXT);
    text_center(FOOT_Y0 + 19, "github.com/rh1tech/frank-shadowwarrior", C_HI);
}

/* The whole screen; with an error, a red bar over the log. */
static void screen(const char *error, const char *hint) {
    petals_stop();
    scr = display_front();
    palette();
    bg_tables();
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) scr[y * W + x] = bg(x, y);
    memset(title_mask, 0, sizeof(title_mask));
    static const char name[] = "SHADOW WARRIOR";
    const int tw = (int)(sizeof(name) - 1) * 6 * T_SCALE;
    const int x0 = (W - tw) / 2 + 1;
    title(name, x0);
    yinyang(x0 - 18, (BAND_Y0 + BAND_Y1) / 2, 11);
    yinyang(x0 + tw + 16, (BAND_Y0 + BAND_Y1) / 2, 11);
    panel();
    text_center(SUB_Y, "for RP2350  -  frank-shadowwarrior " FRANK_SW_VERSION, C_TEXT);
    text_center(SUB_Y + 10, "Shadow Warrior (c) 1997 3D Realms", C_DIM);
    separator(SEP1_Y);
    log_y0 = SEP1_Y + 4;
    if (error) {
        fill(TX0, log_y0, TX1, log_y0 + 12, C_ERRBAR);
        fill(TX0, log_y0, TX1, log_y0 + 1, C_ERR);
        text_center(log_y0 + 2, error, C_WHITE);
        log_y0 += 16;
    }
    log_rows = (LOG_BOTTOM - log_y0) / 9;
    log_col = log_row = 0;
    footer(hint);
    petals_start(scr);
    shell_active = true;
}

void shell_welcome(void) {
    screen(NULL, NULL);
    shown_us = time_us_32();
}

void shell_error(const char *title_text, const char *hint) {
    screen(title_text, hint);
}

void shell_end(unsigned min_ms) {
    while (time_us_32() - shown_us < min_ms * 1000u) tight_loop_contents();
}

/* The game's first frame: hand the screen and the palette over. */
void shell_release(const uint8_t *game_rgb) {
    if (!shell_active) return;
    petals_stop();
    scr = NULL;
    shell_active = false;
    if (game_rgb) display_set_palette(game_rgb, 0, 256);
}

/* ---- The log ---- */

static void log_scroll(void) {
    /* the log's columns only: beside the panel are the field and the petals */
    for (int y = log_y0; y < log_y0 + 9 * (log_rows - 1); y++)
        memmove(scr + y * W + TX0, scr + (y + 9) * W + TX0, (size_t)(TX1 - TX0));
    fill(TX0, log_y0 + 9 * (log_rows - 1), TX1, log_y0 + 9 * log_rows, C_PANEL);
    log_row = log_rows - 1;
}

static void log_newline(void) {
    log_col = 0;
    if (++log_row >= log_rows) log_scroll();
}

static void log_putc(char ch, uint8_t c) {
    if (ch == '\n') { log_newline(); return; }
    if (ch == '\r') {
        log_col = 0;
        fill(TX0, log_y0 + log_row * 9, TX1, log_y0 + log_row * 9 + 9, C_PANEL);
        return;
    }
    if (log_col >= LOG_COLS) log_newline();
    const int x = TX0 + log_col * 6, y = log_y0 + log_row * 9;
    fill(x, y, x + 6, y + 9, C_PANEL);
    glyph(x, y, ch, c);
    log_col++;
}

static void log_text(uint8_t c, const char *buf) {
    if (!scr) return;
    for (const char *s = buf; *s;) {     /* word wrap */
        if (*s != ' ' && *s != '\n' && *s != '\r') {
            int n = 0;
            while (s[n] && s[n] != ' ' && s[n] != '\n' && s[n] != '\r') n++;
            if (log_col > 0 && log_col + n > LOG_COLS) log_newline();
            while (n--) log_putc(*s++, c);
        } else {
            if (*s == ' ' && log_col >= LOG_COLS) log_newline();
            else log_putc(*s, c);
            s++;
        }
    }
}

static void log_vprint(uint8_t c, const char *fmt, va_list ap) {
    char buf[256];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    fputs(buf, stdout);
    log_text(c, buf);
}

void shell_puts_quiet(const char *s) {
    log_text(C_DIM, s);
}

void shell_printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    log_vprint(C_TEXT, fmt, ap);
    va_end(ap);
}

void shell_highlight(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    log_vprint(C_HI, fmt, ap);
    va_end(ap);
}

void shell_errorf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    log_vprint(C_ERR, fmt, ap);
    va_end(ap);
}
