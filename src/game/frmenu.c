/*
 * frank-shadowwarrior — the settings window (F12), in the look of Shadow
 * Warrior's own option menus: drawn with the game's art through the engine
 * (rotatesprite), in the game's palette. The title on the menus' backdrop
 * bar (tile 2427) in the big font, the rows in the menu font (STARTALPHANUM,
 * palette 16) with the yin-yang beside the selected one, the game's slider
 * and radio buttons, its menu sounds (the star, the sword's swoosh); the
 * frozen game picture darkened behind it with the game's own shade table.
 * The layout is frank-idtech1's settings window: the settings of a page on
 * the left, the selected one's control and help on the right, a status
 * line, a confirmation for a restart.
 *
 * It edits the game's own settings (sound, mouse look, aiming, brightness,
 * the screen) as its option menus do (menus.c MNU_DoButton, MNU_DoSlider),
 * and the board's (settings.c: the sound output, the volume, stereo, the
 * mouse's scale, vsync, the fps counter). On closing, what changed is saved:
 * the game's to its sw.cfg (CONFIG_WriteSetup), the board's to frank.cfg
 * (settings.c).
 *
 * It runs from handleevents (frlayer.c), which the game calls from its
 * top-level loops only, never from inside the renderer: drawing with the
 * engine here does not disturb a frame being drawn.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "build.h"
#include "names2.h"
#include "panel.h"
#include "game.h"
#include "control.h"
#include "menus.h"
#include "pal.h"
#include "function.h"
#include "gamedefs.h"
#include "config.h"
#include "demo.h"
#include "fx_man.h"

#include <stdio.h>
#include <string.h>

#include "display.h"
#include "../settings.h"   /* the board's: the game has a settings.h of its own */

#define W 320
#define H 200

/* main.c */
extern int frank_vsync;
void __attribute__((noreturn)) frank_restart(void);

/* the game's (menus.c, game.c, sounds.c) */
extern BOOL MenuButtonAutoRun, MenuButtonAutoAim;
extern BOOL InMenuLevel;
extern char LevelSong[];
extern BYTE RedBookSong[];
extern int PanelScale;
extern int curbrightness;
extern int totalclocklock;   /* engine.c: the clock the tile animations go by */
void COVERsetbrightness(int bright, unsigned char *pal);
void StopFX(void);
void FlipStereo(void);
void StopSong(void);
void StartAmbientSound(void);
void StopAmbientSound(void);
BOOL PlaySong(char *song_file_name, int cdaudio_track, BOOL loop, BOOL restart);
void SetSongVolume(int volume);
void SetBorder(PLAYERp pp, int value);

/* ---- the settings model (frank-idtech1's fui_menu.c) ---- */

enum { K_SUB, K_INT, K_BOOL, K_RADIO, K_ACTION };

typedef struct node {
    const char *label;
    unsigned char kind;
    int lo, hi;
    const char *const *opts;     /* K_RADIO: one per value lo..hi */
    const struct node *kids;     /* K_SUB */
    int nkids;
    bool (*opt_ok)(int v);       /* K_RADIO: the values this board has, or all */
    bool (*visible)(void);       /* shown on this build, or always */
    int *var;                    /* the setting itself, or get/set */
    int (*get)(void);
    void (*set)(int v);
    void (*fmt)(int v, char *buf);   /* K_INT: the value as shown, or the number */
    void (*run)(void);           /* K_ACTION */
    bool game;                   /* a setting of the game's (sw.cfg) */
    const char *help;
} node_t;

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static bool game_dirty;      /* sw.cfg to be written on closing */
static bool closing;
static char status_msg[40];

#define MAX_ROWS 16

/* the rows of a page, without the hidden ones */
static int rows_of(const node_t *n, const node_t **out) {
    int c = 0;
    for (int i = 0; i < n->nkids && c < MAX_ROWS; i++)
        if (!n->kids[i].visible || n->kids[i].visible()) out[c++] = &n->kids[i];
    return c;
}

static int node_get(const node_t *n) {
    const int v = n->get ? n->get() : *n->var;
    return n->kind == K_BOOL ? v != 0 : clampi(v, n->lo, n->hi);
}

static void node_set(const node_t *n, int v) {
    if (n->set) n->set(v);
    else *n->var = v;
    if (n->game) game_dirty = true;
}

/* ---- the settings themselves (as menus.c sets them) ---- */

static settings_t *B;   /* the board's (settings.c) */
static PLAYERp me(void) { return &Player[myconnectindex]; }

/* sound */
static int get_out(void) { return B->audio; }
static void set_out(int v) {
    B->audio = v;
    settings_apply();   /* the output switches now (frank-sdk) */
    snprintf(status_msg, sizeof(status_msg), "Sound: %s", settings_out_name(v));
}
static int get_volume(void) { return B->volume; }
static void set_volume(int v) { B->volume = v; settings_apply(); }
static void fmt_percent(int v, char *buf) { snprintf(buf, 12, "%d%%", v * 10); }
static int get_stereo(void) { return B->stereo; }
static void set_stereo(int v) { B->stereo = v; settings_apply(); }
static int get_sound(void) { return gs.FxOn; }
static void set_sound(int v) {
    gs.FxOn = v;
    if (!v) StopFX();
}
static int get_fxvol(void) { return gs.SoundVolume / 16; }   /* the menu's 16 steps */
static void set_fxvol(int v) {
    gs.SoundVolume = v * 16;
    FX_SetVolume(gs.SoundVolume);
}
static int get_music(void) { return gs.MusicOn; }
static void set_music(int v) {
    gs.MusicOn = v;
    const BOOL bak = DemoMode;
    if (v) PlaySong(LevelSong, RedBookSong[Level], TRUE, TRUE);
    else StopSong();
    DemoMode = bak;
}
static int get_musvol(void) { return gs.MusicVolume / 16; }
static void set_musvol(int v) {
    gs.MusicVolume = v * 16;
    SetSongVolume(gs.MusicVolume);
}
static int get_talk(void) { return gs.Talking; }
static void set_talk(int v) { gs.Talking = v; }
static int get_ambience(void) { return gs.Ambient; }
static void set_ambience(int v) {
    gs.Ambient = v;
    if (!InMenuLevel) {
        if (v) StartAmbientSound();
        else StopAmbientSound();
    }
}
static int get_flip(void) { return gs.FlipStereo; }
static void set_flip(int v) {
    if (gs.FlipStereo != v) FlipStereo();
    gs.FlipStereo = v;
}

/* mouse: the look as the game's "Mouse Aiming", toggled on, all the time */
static int get_look(void) { return gs.MouseAimingType == 0 && TEST(me()->Flags, PF_MOUSE_AIMING_ON); }
static void set_look(int v) {
    gs.MouseAimingType = 0;
    gs.MouseAimingOn = v;
    if (v) SET(me()->Flags, PF_MOUSE_AIMING_ON);
    else RESET(me()->Flags, PF_MOUSE_AIMING_ON);
}
static int get_minvert(void) { return gs.MouseInvert; }
static void set_minvert(int v) { gs.MouseInvert = v; }
static int get_sens(void) { return gs.MouseSpeed / (MOUSE_SENS_MAX_VALUE / SLDR_MOUSESENSEMAX); }
static void set_sens(int v) {
    gs.MouseSpeed = v * (MOUSE_SENS_MAX_VALUE / SLDR_MOUSESENSEMAX);
    CONTROL_SetMouseSensitivity(gs.MouseSpeed);
}
static int get_scale(void) { return B->mouse; }
static void set_scale(int v) { B->mouse = v; }
static void fmt_tenths(int v, char *buf) { snprintf(buf, 12, "%d.%dx", v / 10, v % 10); }
static int get_invert(void) { return B->invert; }
static void set_invert(int v) { B->invert = v; }

/* the gamepad (frlayer.c gives it to jfmact as SDL's game controller) */
static int get_pad(void) { return UseJoystick; }
static void set_pad(int v) {
    UseJoystick = v;
    CONTROL_JoystickEnabled = v && CONTROL_JoyPresent;
}
/* the game's two layouts (its Input menu's "Apply ... Defaults"): told
 * apart by what A does */
static int get_layout(void) { return JoystickButtons[0] == gamefunc_Jump; }
static void set_layout(int v) { CONFIG_SetJoystickDefaults(v ? CONFIG_DEFAULTS_MODERN : CONFIG_DEFAULTS_CLASSIC); }
static int get_dead(void) { return (JoystickAnalogDead[0] * 20 + 16383) / 32767; }
static void set_dead(int v) {
    for (int i = 0; i < 4; i++) {   /* the sticks */
        JoystickAnalogDead[i] = v * 32767 / 20;
        CONTROL_SetJoyAxisDead(i, JoystickAnalogDead[i]);
    }
}
static void fmt_five(int v, char *buf) { snprintf(buf, 12, "%d%%", v * 5); }

/* the game: auto run and auto aim as its menu does them, through the next
 * input (game.c getinput) */
static int get_autoaim(void) { return gs.AutoAim; }
static void set_autoaim(int v) { if (gs.AutoAim != v) MenuButtonAutoAim = TRUE; gs.AutoAim = v; }
static int get_run(void) { return gs.AutoRun; }
static void set_run(int v) { if (gs.AutoRun != v) MenuButtonAutoRun = TRUE; gs.AutoRun = v; }
static int get_crosshair(void) { return gs.Crosshair; }
static void set_crosshair(int v) { gs.Crosshair = v; }
static int get_messages(void) { return gs.Messages; }
static void set_messages(int v) { gs.Messages = v; }
static int get_stats(void) { return gs.Stats; }
static void set_stats(int v) { gs.Stats = v; }
static int get_shadows(void) { return gs.Shadows; }
static void set_shadows(int v) { gs.Shadows = v; }

/* the display */
static int get_bright(void) { return gs.Brightness; }
static void set_bright(int v) {   /* the picture around the window shows it */
    gs.Brightness = v;
    COVERsetbrightness(gs.Brightness, &palette_data[0][0]);
}
/* the game's Screen Size: 13 is the whole screen, 0 the smallest view */
static int get_size(void) { return (SLDR_SCRSIZEMAX - 1) - gs.BorderNum; }
static void set_size(int v) {
    gs.BorderNum = (SLDR_SCRSIZEMAX - 1) - v;
    SetBorder(me(), gs.BorderNum);
    snprintf(status_msg, sizeof(status_msg), "From closing this window");
}
static int get_panel(void) { return gs.PanelScale; }
static void set_panel(int v) {
    gs.PanelScale = v;
    PanelScale = gs.PanelScale << 13;
}
static int get_vsync(void) { return frank_vsync; }
static void set_vsync(int v) { frank_vsync = v; }
static int get_fps(void) { return B->showfps; }
static void set_fps(int v) { B->showfps = v; }
static bool is_composite(void) {
#if FRANK_VIDEO_OUT_COMPOSITE
    return true;
#else
    return false;
#endif
}
static int get_tv(void) { return B->tvpal; }
static void set_tv(int v) {
    B->tvpal = v;
    snprintf(status_msg, sizeof(status_msg), "From the next start");
}
static const char *const tv_opts[] = { "NTSC", "PAL" };

static bool confirm(const char *question);

static void do_back(void) { closing = true; }
static void do_restart(void) {
    if (!confirm("Restart the board?")) return;
    settings_save();
    if (game_dirty) CONFIG_WriteSetup();
    frank_restart();
}

static const char *const stereo_opts[] = { "Stereo", "Swapped", "Mono" };
static const char *const layout_opts[] = { "Classic", "Modern" };
static const char *out_names[6];   /* settings.c's, for this board */

static bool out_ok(int v) { return settings_out_ok(v); }

static const node_t sound_kids[] = {
    { "Output", K_RADIO, 0, 5, .opts = out_names, .opt_ok = out_ok, .get = get_out, .set = set_out,
      .help = "Where the sound goes:\nthe TV (HDMI), the\nboard's DAC (I2S) or\nits codec's outputs,\nPWM, a DAC HAT; what\nthis board has.\nIt switches now." },
    { "Volume", K_INT, 0, 10, .get = get_volume, .set = set_volume, .fmt = fmt_percent,
      .help = "Everything the board\nplays, on every\noutput." },
    { "Channels", K_RADIO, 0, 2, .opts = stereo_opts, .get = get_stereo, .set = set_stereo,
      .help = "Swapped: left and\nright change places.\nMono: both the same." },
    { "Sounds", K_BOOL, .get = get_sound, .set = set_sound, .game = true,
      .help = "The sound effects." },
    { "Sound Volume", K_INT, 0, SLDR_SNDFXVOLMAX - 1, .get = get_fxvol, .set = set_fxvol, .game = true,
      .help = "The effects' volume\n(the game's)." },
    { "Music", K_BOOL, .get = get_music, .set = set_music, .game = true,
      .help = "The OPL music." },
    { "Music Volume", K_INT, 0, SLDR_MUSICVOLMAX - 1, .get = get_musvol, .set = set_musvol, .game = true,
      .help = "The music's volume." },
    { "Talking", K_BOOL, .get = get_talk, .set = set_talk, .game = true,
      .help = "Lo Wang's one-liners." },
    { "Ambience", K_BOOL, .get = get_ambience, .set = set_ambience, .game = true,
      .help = "The levels' ambient\nsounds." },
    { "Flip Stereo", K_BOOL, .get = get_flip, .set = set_flip, .game = true,
      .help = "The game's own left\nand right swapped." },
};

static const node_t mouse_kids[] = {
    { "Mouse Look", K_BOOL, .get = get_look, .set = set_look, .game = true,
      .help = "On: the mouse looks\nup and down, all the\ntime. Off: it moves\nforward and back." },
    { "Invert Mouse", K_BOOL, .get = get_minvert, .set = set_minvert, .game = true,
      .help = "Push the mouse\nforward to look down." },
    { "Mouse Speed", K_INT, 0, SLDR_MOUSESENSEMAX - 1, .get = get_sens, .set = set_sens, .game = true,
      .help = "The game's mouse\nsensitivity." },
    { "Scale", K_INT, 1, 30, .get = get_scale, .set = set_scale, .fmt = fmt_tenths,
      .help = "The mouse's counts\ntimes this: for mice\ntoo fast or too slow\nat any speed." },
    { "Invert Y", K_BOOL, .get = get_invert, .set = set_invert,
      .help = "The mouse's forward\nand back reversed,\nfor moving and for\nlooking." },
};

static const node_t pad_kids[] = {
    { "Gamepad", K_BOOL, .get = get_pad, .set = set_pad, .game = true,
      .help = "A USB gamepad plays\nthe game. Select+Start\nopens this window\nalways." },
    { "Layout", K_RADIO, 0, 1, .opts = layout_opts, .get = get_layout, .set = set_layout, .game = true,
      .help = "Classic: A fire, B\nstrafe, X run, Y open,\nthe d-pad moves.\nModern: the sticks\nmove and look, RB\nfires, A jumps, B\ncrouches, X opens.\nThe game's Input menu\nchanges each button." },
    { "Dead Zone", K_INT, 0, 10, .get = get_dead, .set = set_dead, .fmt = fmt_five, .game = true,
      .help = "How far a stick moves\nbefore it counts." },
};

static const node_t game_kids[] = {
    { "Auto-Aiming", K_BOOL, .get = get_autoaim, .set = set_autoaim, .game = true,
      .help = "Shots find a target\nabove or below." },
    { "Auto Run", K_BOOL, .get = get_run, .set = set_run, .game = true,
      .help = "Run all the time;\nthe run key then\nwalks." },
    { "Crosshair", K_BOOL, .get = get_crosshair, .set = set_crosshair, .game = true,
      .help = "The crosshair in the\nmiddle of the view." },
    { "Messages", K_BOOL, .get = get_messages, .set = set_messages, .game = true,
      .help = "Pickup and other\nmessages at the top." },
    { "Level Stats", K_BOOL, .get = get_stats, .set = set_stats, .game = true,
      .help = "Time, kills and\nsecrets on the screen." },
    { "Shadows", K_BOOL, .get = get_shadows, .set = set_shadows, .game = true,
      .help = "Sprites' shadows on\nthe floor." },
};

static const node_t display_kids[] = {
    { "Brightness", K_INT, 0, SLDR_BRIGHTNESSMAX - 1, .get = get_bright, .set = set_bright, .game = true,
      .help = "As the game's Screen\nmenu." },
    { "Screen Size", K_INT, 0, SLDR_SCRSIZEMAX - 1, .get = get_size, .set = set_size, .game = true,
      .help = "The view: 13 is the\nwhole screen, 12\nwith the status bar,\nsmaller below." },
    { "Panel Scale", K_INT, 1, SLDR_PANELSCALEMAX, .get = get_panel, .set = set_panel, .game = true,
      .help = "The size of the\nweapons in hand." },
    { "VSync", K_BOOL, .get = get_vsync, .set = set_vsync,
      .help = "On: each frame waits\nfor the TV's next one\n(60 fps, no tearing).\nOff: as fast as it\ndraws." },
    { "FPS Counter", K_BOOL, .get = get_fps, .set = set_fps,
      .help = "Frames per second in\nthe top right." },
    { "TV System", K_RADIO, 0, 1, .opts = tv_opts, .visible = is_composite, .get = get_tv, .set = set_tv,
      .help = "Composite: the TV's\ncolour system.\nFrom the next start." },
};

static const node_t root_kids[] = {
    { "Sound", K_SUB, .kids = sound_kids, .nkids = COUNT(sound_kids),
      .help = "The output, volumes,\nmusic." },
    { "Mouse", K_SUB, .kids = mouse_kids, .nkids = COUNT(mouse_kids),
      .help = "Mouse look and the\nmouse's speed." },
    { "Gamepad", K_SUB, .kids = pad_kids, .nkids = COUNT(pad_kids),
      .help = "A USB gamepad: on or\noff, its layout." },
    { "Game", K_SUB, .kids = game_kids, .nkids = COUNT(game_kids),
      .help = "Aiming, running,\nwhat the screen\nshows." },
    { "Display", K_SUB, .kids = display_kids, .nkids = COUNT(display_kids),
      .help = "Brightness, the view\nsize, vsync." },
    { "Restart", K_ACTION, .run = do_restart,
      .help = "Saves the settings,\nthen restarts." },
    { "Back to Game", K_ACTION, .run = do_back,
      .help = "Esc or F12 does the\nsame. What changed\nis saved to the SD\ncard." },
};

static const node_t root = { "Settings", K_SUB, .kids = root_kids, .nkids = COUNT(root_kids) };

static void value_text(const node_t *n, char *buf) {
    buf[0] = 0;
    switch (n->kind) {
    case K_INT:
        if (n->fmt) n->fmt(node_get(n), buf);
        else snprintf(buf, 12, "%d", node_get(n));
        break;
    case K_BOOL: strcpy(buf, node_get(n) ? "On" : "Off"); break;
    case K_RADIO: snprintf(buf, 16, "%s", n->opts[node_get(n) - n->lo]); break;
    case K_SUB: strcpy(buf, ">"); break;
    default: break;
    }
}

/* ---- drawing: the game's art, the game's palette ---- */

static uint8_t *fb;          /* the frame drawn into */
static uint8_t backdrop[W * H] __attribute__((aligned(4), section(".psram_bss")));   /* the game picture, darkened */
static int tick;             /* frames since the window opened: the pulse */
static uint8_t c_edge, c_edge_dk, c_sel;

/* Composite shows dark colours darker and 1-pixel detail blurred: there the
 * window is lighter (the title bar at full shade, a brighter selection and
 * edge, the game picture behind it less dark). */
#if FRANK_VIDEO_OUT_COMPOSITE
#define BACK_SHADE 10        /* the game picture behind the window */
#define PANE_SHADE 20        /* behind the panes */
#define SEL_RGB 168, 24, 16  /* the selected row's bar */
#define EDGE_RGB 255, 96, 64
#define EDGE_DK_RGB 112, 24, 16
#else
#define BACK_SHADE 24
#define PANE_SHADE 26
#define SEL_RGB 88, 4, 4
#define EDGE_RGB 200, 32, 24
#define EDGE_DK_RGB 64, 8, 8
#endif

/* the nearest colour of the game's palette (255 is the engine's transparent) */
static uint8_t nearest(int r, int g, int b) {
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < 255; i++) {
        const int dr = curpalette[i].r - r, dg = curpalette[i].g - g, db = curpalette[i].b - b;
        const int d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = i; }
    }
    return (uint8_t)best;
}

static void fill(int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y < y1; y++) memset(fb + y * W + x0, c, (size_t)(x1 - x0));
}

/* darker through the game's shade table, as the engine shades walls */
static void shade_rect(int x0, int y0, int x1, int y1, int shade) {
    const uint8_t *t = (const uint8_t *)palookup[0] + (shade << 8);
    for (int y = y0; y < y1; y++)
        for (uint8_t *p = fb + y * W + x0, *e = p + (x1 - x0); p < e; p++) *p = t[*p];
}

/* a pane: the picture darker still, a red edge with a dark one inside */
static void pane(int x0, int y0, int x1, int y1) {
    shade_rect(x0, y0, x1, y1, PANE_SHADE);
    fill(x0, y0, x1, y0 + 1, c_edge);
    fill(x0, y1 - 1, x1, y1, c_edge);
    fill(x0, y0, x0 + 1, y1, c_edge);
    fill(x1 - 1, y0, x1, y1, c_edge);
    fill(x0 + 1, y0 + 1, x1 - 1, y0 + 2, c_edge_dk);
    fill(x0 + 1, y0 + 1, x0 + 2, y1 - 1, c_edge_dk);
}

/* the engine's flags as the game's menus use them (MenuDrawFlags: scaled,
 * not clipped to the view; the corner flag for the bar and the big font) */
#define FL_MENU (2 | 8)
#define FL_CORNER (2 | 8 | 16)

/* the menu font (MNU_DrawString: STARTALPHANUM in ASCII order, space 4) */
static int glyph_w(char ch) {
    if (ch == ' ') return 4;
    const int ac = ch - '!' + STARTALPHANUM;
    if (ac < STARTALPHANUM || ac > ENDALPHANUM) return 0;
    return tilesizx[ac];
}

static int text_w(const char *s) {
    int w = 0;
    for (; *s && *s != '\n'; s++) w += glyph_w(*s);
    return w;
}

static int text(int x, int y, const char *s, int shade, int pal) {
    for (; *s && *s != '\n'; s++) {
        const int ac = *s - '!' + STARTALPHANUM;
        if (*s != ' ' && ac >= STARTALPHANUM && ac <= ENDALPHANUM)
            rotatesprite(x << 16, y << 16, MZ, 0, ac, shade, pal, FL_MENU, 0, 0, xdim - 1, ydim - 1);
        x += glyph_w(*s);
    }
    return x;
}

static void text_right(int x1, int y, const char *s, int shade, int pal) { text(x1 - text_w(s), y, s, shade, pal); }
static void text_center(int cx, int y, const char *s, int shade, int pal) { text(cx - text_w(s) / 2, y, s, shade, pal); }

/* the big font (MNU_DrawStringLarge: letters and digits, space 10) */
#define FONT_LARGE_ALPHA 3706
#define FONT_LARGE_DIGIT 3732
static int large_pic(char c) {
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if (c >= 'A' && c <= 'Z') return FONT_LARGE_ALPHA + (c - 'A');
    if (c >= '0' && c <= '9') return FONT_LARGE_DIGIT + (c - '0');
    return -1;
}
static int large_w(const char *s) {
    int w = 0;
    for (; *s; s++) {
        const int p = large_pic(*s);
        w += *s == ' ' ? 10 : p >= 0 ? tilesizx[p] + 1 : 0;
    }
    return w;
}
static void large(int x, int y, const char *s, int shade) {
    for (; *s; s++) {
        const int p = large_pic(*s);
        if (*s == ' ') x += 10;
        if (p < 0) continue;
        rotatesprite(x << 16, y << 16, MZ, 0, p, shade, 0, FL_CORNER, 0, 0, xdim - 1, ydim - 1);
        x += tilesizx[p] + 1;
    }
}

#if FRANK_VIDEO_OUT_COMPOSITE
/* Composite: the game's small font does not survive the signal, so the help
 * and the page preview are in the board's 6x8 font, light grey and yellow */
#include "font6x8.h"
#define MINI_W 6
#define MINI_LH 9            /* a line */
static uint8_t c_mini, c_mini_value;
static int mini(int x, int y, const char *s, bool value) {
    const uint8_t c = value ? c_mini_value : c_mini;
    for (; *s && *s != '\n'; s++, x += MINI_W) {
        const unsigned u = (unsigned char)*s;
        const uint8_t *g = font6x8[(u >= 32 && u < 127) ? u - 32 : '?' - 32];
        for (int r = 0; r < 8; r++)
            for (int k = 0; k < 6; k++)
                if ((g[r] & (0x80 >> k)) && (unsigned)(x + k) < W && (unsigned)(y - 1 + r) < H)
                    fb[(y - 1 + r) * W + x + k] = c;
    }
    return x;
}
static int mini_w(const char *s) {
    int n = 0;
    while (s[n] && s[n] != '\n') n++;
    return MINI_W * n;
}
#else
/* the game's small font (MNU_DrawSmallString: tiles 2930.., space 4) */
#define SMALL_FONT 2930
#define MINI_LH 8
static int mini_glyph_w(char ch) {
    if (ch == ' ') return 4;
    const int ac = ch - '!' + SMALL_FONT;
    return (ac >= SMALL_FONT && ac <= SMALL_FONT + 93) ? tilesizx[ac] : 0;
}
static int mini(int x, int y, const char *s, bool value) {
    for (; *s && *s != '\n'; s++) {
        const int ac = *s - '!' + SMALL_FONT;
        if (*s != ' ' && ac >= SMALL_FONT && ac <= SMALL_FONT + 93)
            rotatesprite(x << 16, y << 16, MZ, 0, ac, value ? 0 : 8, value ? 0 : 16, FL_MENU, 0, 0, xdim - 1, ydim - 1);
        x += mini_glyph_w(*s);
    }
    return x;
}
static int mini_w(const char *s) {
    int w = 0;
    for (; *s && *s != '\n'; s++) w += mini_glyph_w(*s);
    return w;
}
#endif

static void mini_right(int x1, int y, const char *s, bool value) { mini(x1 - mini_w(s), y, s, value); }

/* the yin-yang beside the selected item, at half size (MNU_DrawItemIcon) */
static void yinyang(int x, int y, int shade) {
    rotatesprite(x << 16, y << 16, MZ / 2, 0, pic_yinyang, shade, 0, FL_MENU, 0, 0, xdim - 1, ydim - 1);
}

/* the selected row's shade: a slow pulse, bright */
#if FRANK_VIDEO_OUT_COMPOSITE
static int pulse(void) { return 2 - (sintable[(tick << 5) & 2047] >> 13); }   /* 0..4 */
#else
static int pulse(void) { return 4 - (sintable[(tick << 5) & 2047] >> 11); }
#endif

/* the game's slider (MNU_DoSlider): the ends, the bar, the knob; v of lo..hi */
static void slider(int x, int y, int v, int lo, int hi) {
    const int barwidth = hi - lo + 1, offset = v - lo;
    rotatesprite(x << 16, y << 16, MZ, 0, pic_slidelend, 0, 0, FL_MENU, 0, 0, xdim - 1, ydim - 1);
    x += tilesizx[pic_slidelend];
    int knobx = x;
    for (int i = 0; i < min(barwidth, MAX_SLDR_WIDTH); i++) {
        rotatesprite(x << 16, y << 16, MZ, 0, pic_slidebar, 0, 0, FL_MENU, 0, 0, xdim - 1, ydim - 1);
        x += tilesizx[pic_slidebar];
    }
    rotatesprite(x << 16, y << 16, MZ, 0, pic_sliderend, 0, 0, FL_MENU, 0, 0, xdim - 1, ydim - 1);
    if (barwidth > MAX_SLDR_WIDTH)
        knobx += offset * (MAX_SLDR_WIDTH * tilesizx[pic_slidebar] - tilesizx[pic_sliderknob]) / (barwidth - 1);
    else
        knobx += tilesizx[pic_slidebar] * offset;
    rotatesprite(knobx << 16, (y + 2) << 16, MZ, 0, pic_sliderknob, 0, 0, FL_MENU, 0, 0, xdim - 1, ydim - 1);
}
static int slider_w(int lo, int hi) {
    return tilesizx[pic_slidelend] + min(hi - lo + 1, MAX_SLDR_WIDTH) * tilesizx[pic_slidebar] + tilesizx[pic_sliderend];
}

/* the game's radio button (MNU_DoButton): 2817 set, 2816 not */
static void radio(int x, int y, bool on) {
    rotatesprite(x << 16, y << 16, MZ, 0, on ? pic_radiobuttn2 : pic_radiobuttn1, 0, 0, FL_MENU, 0, 0, xdim - 1, ydim - 1);
}

/* the menu font's palettes: 16 as the option menus draw it, 2 their
 * highlight (PALETTE_MENU_HIGHLIGHT) */
#define P_TEXT 16
#define P_VALUE PALETTE_MENU_HIGHLIGHT
#if FRANK_VIDEO_OUT_COMPOSITE
#define SH_DIM 6
#define SH_HINT 2
#else
#define SH_DIM MENU_SHADE_INACTIVE
#define SH_HINT 8           /* the status line's hint: readable, not loud */
#endif

/* layout (the game's 320x200) */
#define TITLE_Y 5            /* the option menus' title line */
#define CRUMB_Y 36
#define LX0 6
#define LX1 176
#define RX0 180
#define RX1 314
#define PY0 46
#define PY1 178
#define ROW_H 10
#define LIST_ROWS ((PY1 - PY0 - 6) / ROW_H)
#define SY0 181
#define SY1 196

#define MAX_DEPTH 3
static const node_t *stack[MAX_DEPTH];
static int sel_stack[MAX_DEPTH], top_stack[MAX_DEPTH];
static int depth;

static void help_text(int x, int y, const char *s) {
    while (s && *s) {
        if (y + MINI_LH - 2 > PY1 - 3) break;
        mini(x, y, s, false);
        y += MINI_LH;
        s = strchr(s, '\n');
        if (s) s++;
    }
}

static void draw_right(const node_t *n) {
    char buf[16];
    pane(RX0, PY0, RX1, PY1);
    const int ix = RX0 + 8, cx = (RX0 + RX1) / 2;
    int y = PY0 + 6;
    text(ix, y, n->label, 0, P_VALUE);
    y += 15;
    switch (n->kind) {
    case K_INT: {
        const int v = node_get(n);
        slider(cx - slider_w(n->lo, n->hi) / 2, y, v, n->lo, n->hi);
        y += 14;
        value_text(n, buf);
        text_center(cx, y, buf, 0, P_VALUE);
        y += 16;
        break;
    }
    case K_BOOL:
    case K_RADIO: {
        static const char *const bool_opts[] = { "Off", "On" };
        const char *const *opts = n->kind == K_BOOL ? bool_opts : n->opts;
        const int lo = n->kind == K_BOOL ? 0 : n->lo;
        const int count = n->kind == K_BOOL ? 2 : n->hi - n->lo + 1;
        const int v = node_get(n);
        for (int i = 0; i < count; i++) {
            if (n->opt_ok && !n->opt_ok(lo + i)) continue;
            const bool on = v == lo + i;
            radio(ix, y, on);
            text(ix + tilesizx[pic_radiobuttn1] + 6, y, opts[i], on ? 0 : SH_DIM, on ? P_VALUE : P_TEXT);
            y += 11;
        }
        y += 5;
        break;
    }
    case K_SUB: {
        const node_t *rows[MAX_ROWS];
        const int c = rows_of(n, rows);
        for (int i = 0; i < c && y < PY1 - 24; i++, y += MINI_LH) {
            mini(ix, y, rows[i]->label, false);
            value_text(rows[i], buf);
            mini_right(RX1 - 8, y, buf, true);
        }
        y += 8;
        break;
    }
    case K_ACTION:
        text_center(cx, y, "Press Enter", 0, P_VALUE);
        y += 16;
        break;
    }
    help_text(ix, y, n->help);
}

static void draw_status(const node_t *n) {
    pane(LX0, SY0, RX1, SY1);
    const char *h = depth ? "Up/Down move  Enter open  Esc back" : "Up/Down move  Enter open  Esc close";
    switch (n->kind) {
    case K_INT: h = "Left/Right adjust  Esc back"; break;
    case K_BOOL: case K_RADIO: h = "Left/Right/Enter change  Esc back"; break;
    case K_ACTION: h = "Enter do it  Esc close"; break;
    default: break;
    }
    /* a message takes the hint's place until the next key */
    if (status_msg[0]) text(LX0 + 6, SY0 + 4, status_msg, 0, P_VALUE);
    else text(LX0 + 6, SY0 + 4, h, SH_HINT, P_TEXT);
}

static void draw(void) {
    fb = (uint8_t *)frameplace;
    memcpy(fb, backdrop, sizeof(backdrop));

    /* the option menus' title: the backdrop bar, the big font on it */
    rotatesprite(10 << 16, (TITLE_Y - 3) << 16, MZ, 0, 2427, m_defshade, 0, FL_CORNER, 0, 0, xdim - 1, ydim - 1);
    large(TEXT_XCENTER(large_w("Settings")), TITLE_Y, "Settings", 0);

    /* where this page is, under the title: the levels above dim */
    if (depth) {
        int x = LX0 + 2;
        for (int i = 0; i <= depth; i++) {
            if (i) x = text(x, CRUMB_Y, " > ", SH_DIM, P_TEXT);
            x = text(x, CRUMB_Y, stack[i]->label, i == depth ? 0 : SH_DIM, P_TEXT);
        }
    }

    const node_t *cur = stack[depth];
    const node_t *rows[MAX_ROWS];
    const int c = rows_of(cur, rows);
    int *sel = &sel_stack[depth], *top = &top_stack[depth];
    if (*sel >= c) *sel = c - 1;
    if (*sel < *top) *top = *sel;
    if (*sel >= *top + LIST_ROWS) *top = *sel - LIST_ROWS + 1;

    pane(LX0, PY0, LX1, PY1);
    char buf[16];
    for (int r = 0; r < LIST_ROWS && *top + r < c; r++) {
        const int i = *top + r;
        const node_t *n = rows[i];
        const int y = PY0 + 5 + r * ROW_H;
        const bool s = i == *sel;
        if (s) {
            fill(LX0 + 3, y - 1, LX1 - 3, y + ROW_H - 1, c_sel);
            yinyang(LX0 + 10, y + 4, 0);
        }
        text(LX0 + 19, y, n->label, s ? pulse() : 4, s ? P_VALUE : P_TEXT);
        value_text(n, buf);
        text_right(LX1 - 6, y, buf, s ? 0 : 4, P_VALUE);
    }
    draw_right(rows[*sel]);
    draw_status(rows[*sel]);
}

/* ---- the session ---- */

/* Build scancodes */
#define K_UP 0xc8
#define K_DOWN 0xd0
#define K_LEFTK 0xcb
#define K_RIGHTK 0xcd
#define K_ENTER 0x1c
#define K_KPENTER 0x9c
#define K_SPACE 0x39
#define K_ESC 0x01
#define K_BKSP 0x0e
#define K_F12 0x58
#define K_PGUP 0xc9
#define K_PGDN 0xd1
#define K_HOME 0xc7
#define K_END 0xcf
#define K_Y 0x15
#define K_N 0x31

static void (*poll_fn)(void);

/* the game's menu sounds: the star on a move, the sword on open and back */
static void snd(int num) {
    int zero = 0;
    PlaySound(num, &zero, &zero, &zero, v3df_dontpan);
}

static void present(void) {
    display_present(true);
    frameplace = (intptr_t)display_backbuffer();
    tick++;
}

/* a line and (Y/N) over the screen, as the game asks; Enter or Y is yes */
static bool confirm(const char *question) {
    for (;;) {
        totalclocklock += tick * 2;
        draw();
        totalclocklock -= tick * 2;
        pane(40, 76, 280, 124);
        text_center(160, 88, question, 0, P_TEXT);
        text_center(160, 102, "(Y/N)", pulse(), P_VALUE);
        present();
        poll_fn();
        const int k = settings_next_key();
        if (k == K_Y || k == K_ENTER || k == K_KPENTER) { snd(DIGI_SWORDSWOOSH); return true; }
        if (k == K_N || k == K_ESC || k == K_F12) { snd(DIGI_SWORDSWOOSH); return false; }
    }
}

static void adjust(const node_t *n, int dir) {
    const int v = node_get(n);
    if (n->kind == K_INT) {
        const int nv = clampi(v + dir, n->lo, n->hi);
        if (nv != v) node_set(n, nv);
    } else if (n->kind == K_BOOL) {
        node_set(n, !v);
    } else if (n->kind == K_RADIO) {
        const int span = n->hi - n->lo + 1;
        int nv = v;
        for (int k = 0; k < span; k++) {   /* the next value the board has */
            nv = n->lo + ((nv - n->lo + dir) % span + span) % span;
            if (!n->opt_ok || n->opt_ok(nv)) break;
        }
        if (nv != v) node_set(n, nv);
    }
    snd(DIGI_STAR);
}

static void handle_key(int k) {
    const node_t *cur = stack[depth];
    const node_t *rows[MAX_ROWS];
    const int c = rows_of(cur, rows);
    int *sel = &sel_stack[depth];
    const node_t *n = rows[*sel];
    status_msg[0] = 0;

    switch (k) {
    case K_F12:
        closing = true;
        break;
    case K_ESC:
    case K_BKSP:
        snd(DIGI_SWORDSWOOSH);
        if (depth == 0) closing = true;
        else depth--;
        break;
    case K_UP: *sel = (*sel + c - 1) % c; snd(DIGI_STAR); break;
    case K_DOWN: *sel = (*sel + 1) % c; snd(DIGI_STAR); break;
    case K_PGUP: case K_HOME: *sel = 0; break;
    case K_PGDN: case K_END: *sel = c - 1; break;
    case K_LEFTK:
        if (n->kind == K_INT || n->kind == K_BOOL || n->kind == K_RADIO) adjust(n, -1);
        else if (depth > 0) { depth--; snd(DIGI_SWORDSWOOSH); }
        break;
    case K_RIGHTK:
    case K_ENTER:
    case K_KPENTER:
    case K_SPACE:
        if (n->kind == K_SUB && depth + 1 < MAX_DEPTH) {
            stack[++depth] = n;
            sel_stack[depth] = top_stack[depth] = 0;
            snd(DIGI_SWORDSWOOSH);
        } else if (n->kind == K_ACTION) {
            if (k != K_RIGHTK) { snd(DIGI_SWORDSWOOSH); n->run(); }
        } else if (n->kind != K_INT || k == K_RIGHTK) {
            adjust(n, +1);
        }
        break;
    default:
        break;
    }
}

void frmenu_run(void (*poll)(void)) {
    poll_fn = poll;
    B = settings_board();
    for (int i = 0; i < COUNT(out_names); i++) out_names[i] = settings_out_name(i);
    closing = false;
    game_dirty = false;
    status_msg[0] = 0;
    depth = 0;
    stack[0] = &root;
    sel_stack[0] = top_stack[0] = 0;

    /* The game tints the palette itself (menus.c SetFadeAmt, DoPaletteFlash:
     * a hit's red, a pickup's flash, under water) and the intro animation
     * has a palette of its own. The window is drawn in the game's plain
     * palette, as a flash ends (COVERsetbrightness); what was shown comes
     * back on closing. With a palette of the game's (the plain one or a
     * tint of it) the picture behind is the game's, darkened; with another
     * (the animation's) the window is over black. */
    static unsigned char pal_before[256 * 3];
    for (int i = 0; i < 256; i++) {
        pal_before[i * 3] = curpalette[i].r >> 2;
        pal_before[i * 3 + 1] = curpalette[i].g >> 2;
        pal_before[i * 3 + 2] = curpalette[i].b >> 2;
    }
    const int bright_before = curbrightness;
    int differ = 0;
    for (int i = 0; i < 256 * 3; i++) differ += pal_before[i] != (&palette_data[0][0])[i];
    const bool own_pal = differ > 0 && !me()->FadeAmt;
    COVERsetbrightness(gs.Brightness, &palette_data[0][0]);
    if (own_pal) {
        memset(backdrop, 0, sizeof(backdrop));
    } else {
        const uint8_t *t = (const uint8_t *)palookup[0] + (BACK_SHADE << 8);
        const uint8_t *shown = display_front();
        for (int i = 0; i < W * H; i++) backdrop[i] = t[shown[i]];
    }
    c_edge = nearest(EDGE_RGB);
    c_edge_dk = nearest(EDGE_DK_RGB);
    c_sel = nearest(SEL_RGB);
#if FRANK_VIDEO_OUT_COMPOSITE
    c_mini = nearest(224, 224, 224);
    c_mini_value = nearest(255, 208, 64);
#endif
    frameplace = (intptr_t)display_backbuffer();
    snd(DIGI_SWORDSWOOSH);

    /* The yin-yang spins as in the game's menus: an animated tile, which the
     * engine steps by totalclocklock (drawrooms takes it from totalclock).
     * The game's clock stands still while the window is open (its timer is
     * the game loop's); a clock of the window's own drives the art, the
     * game's comes back after. */
    const int lock_saved = totalclocklock;
    while (!closing) {
        totalclocklock = lock_saved + tick * 2;   /* 120 Hz at 60 frames a second */
        draw();
        totalclocklock = lock_saved;
        present();
        poll();
        for (int k; !closing && (k = settings_next_key()) >= 0;) handle_key(k);
    }
    if (game_dirty) {   /* sw.cfg; frank.cfg is settings.c's */
        CONFIG_WriteSetup();
        printf("settings: the game's saved to sw.cfg\n");
    }
    /* the palette shown before, at the brightness now (night vision keeps
     * its own) */
    setbrightness(NightVision ? bright_before : gs.Brightness, pal_before, 0);
}
