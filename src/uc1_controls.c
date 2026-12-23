/*
 * Gunfight Championship's control schemes: Unreal Championship's own pad
 * layout, or a modern one; a mouse aim switch; and a Controls reference card
 * for each (KB guides/controls-template.md).
 *
 * Unreal Championship's layout, as its own Settings > Controller card draws
 * the DEFAULT preset (checked in game 2026-12-23):
 *
 *   left stick   move (the D-pad moves too)    right stick  look
 *   LT           primary fire                  RT           secondary fire
 *   A            jump (left click too)         B / X        next / previous weapon
 *   Y            taunts and orders             Black (RB)   scoreboard
 *   White (LB)   stats                         Start        menu
 *   Back         voice channels                right click  centre the view
 *
 * Modern (the default, agreed with the user 2026-12-23) changes only:
 *
 *   RT          primary fire (was LT)
 *   LT          secondary fire (was RT)
 *   RB          next weapon (B still does it)
 *   LB          previous weapon (X still does it)
 *   Back        scoreboard (voice channels needs Xbox Live, so it did nothing)
 *   D-pad down  still moves back; a tap also shows stats (the stats screen
 *               stays up until B, so holding down to walk back must not)
 *
 * It is done on the finished USB report (g_xbox_pad_report_hook,
 * usb_gamepad.c), after the pad, keyboard, mouse and any RECOMP_PAD_SCRIPT
 * have gone in, so all of them get it. The game also remaps any action
 * itself (a CUSTOM preset on that screen) and has Invert Look Y under
 * Settings > Input, so there is no Look up/down row here.
 *
 * Keyboard, Modern: WASD move, arrows look, Space jump, Right Ctrl primary
 * fire, Right Shift secondary fire, Q / E previous / next weapon, Tab
 * scoreboard, F stats, T taunts, Enter or Esc menu, Backspace back.
 * Original keeps the toolkit's key map.
 *
 * Mouse aim ([input] mouse_aim=1, UC1_MOUSE_AIM), off by default: the
 * toolkit's mouse layer aims with the mouse and holds the pointer while the
 * game has the focus (F9 lets go; the settings menu gives it back). Left
 * click is primary fire, right click secondary fire, the wheel picks the
 * next weapon and X1 jumps, in both schemes.
 *
 * Settings > Controls: Control scheme ([input] controls=modern or original,
 * UC1_CONTROLS) and Mouse aim in gunfightchampionship.ini.
 */
#include <windows.h>
#include <stdint.h>
#include <string.h>

#include "input_map.h"
#include "mkb_input.h"
#include "fb_game.h"
#include "fb_ui.h"

extern void (*g_xbox_pad_report_hook)(int pad, uint8_t *report);
extern void (*g_xbox_keyboard_bindings_hook)(InputBindings *b);
int xbox_InputGetSuspended(void);

enum { UC1_ORIGINAL, UC1_MODERN };
static volatile int s_scheme = UC1_MODERN;
static volatile int s_mouse;            /* mouse aim, off until asked for */

/* ---- the pad: the report the title reads ----------------------------------
 *
 * Report bytes (usb_gamepad.c): 2 the digital buttons (up 0x01, down 0x02,
 * left 0x04, right 0x08, Start 0x10, Back 0x20, left click 0x40, right click
 * 0x80), 4..11 the analog ones (A B X Y Black White LT RT). */
enum { R_DIG = 2, R_B = 5, R_X = 6, R_BLACK = 8, R_WHITE = 9, R_LT = 10, R_RT = 11 };
enum { D_DOWN = 0x02, D_BACK = 0x20 };

static uint8_t either(uint8_t a, uint8_t b) { return a > b ? a : b; }

/* F, Modern's stats key: D-pad down would walk back as well, so the hook
 * reads it itself, for the first pad and only while our window has the keys. */
static int stats_key(void)
{
    HWND fg;
    DWORD pid = 0;
    if (!(GetAsyncKeyState('F') & 0x8000) || xbox_InputGetSuspended())
        return 0;
    fg = GetForegroundWindow();
    if (fg)
        GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

/* Stats is a whole screen that stays up until B, so D-pad down opens it only
 * on a tap: let go within UC1_TAP_MS and White is held for UC1_PULSE_MS
 * after. Holding down to walk back never opens it. */
#define UC1_TAP_MS   250
#define UC1_PULSE_MS 120

static int down_tap(int pad, int down)
{
    static DWORD since[4], pulse_until[4];
    DWORD now = GetTickCount();
    if (down) {
        if (!since[pad])
            since[pad] = now ? now : 1;
    } else if (since[pad]) {
        if (now - since[pad] < UC1_TAP_MS)
            pulse_until[pad] = now + UC1_PULSE_MS;
        since[pad] = 0;
    }
    return pulse_until[pad] && (LONG)(pulse_until[pad] - now) > 0;
}

static void modern_report(int pad, uint8_t *r)
{
    uint8_t lt = r[R_LT], white = r[R_WHITE], black = r[R_BLACK];

    if (pad < 0 || pad > 3)
        return;
    r[R_LT] = r[R_RT];                           /* triggers swapped */
    r[R_RT] = lt;
    r[R_B] = either(r[R_B], black);              /* RB: next weapon */
    r[R_X] = either(r[R_X], white);              /* LB: previous weapon */
    r[R_BLACK] = (r[R_DIG] & D_BACK) ? 0xFF : 0; /* Back: scoreboard */
    r[R_DIG] &= (uint8_t)~D_BACK;                /* no voice channels */
    r[R_WHITE] = (down_tap(pad, r[R_DIG] & D_DOWN) || (pad == 0 && stats_key())) ? 0xFF : 0;
}

static void report_hook(int pad, uint8_t *r)
{
    if (s_scheme == UC1_MODERN)
        modern_report(pad, r);
}

/* ---- the keyboard ------------------------------------------------------- */

static void bind(InputBindings *b, int control, int vk)
{
    if (b->count[control] < INPUT_BINDINGS_PER_CONTROL)
        b->key[control][b->count[control]++] = (uint8_t)vk;
}

/* Keys bind to the pad as the player holds it, before the report hook:
 * Right Ctrl is RT, which Modern makes primary fire, and so on. */
static void keys_hook(InputBindings *b)
{
    if (s_scheme != UC1_MODERN)
        return;
    memset(b->count, 0, sizeof b->count);
    b->diagonal = INPUT_DIAGONAL_ROUND;
    bind(b, INPUT_LSTICK_UP, 'W');
    bind(b, INPUT_LSTICK_DOWN, 'S');
    bind(b, INPUT_LSTICK_LEFT, 'A');
    bind(b, INPUT_LSTICK_RIGHT, 'D');
    bind(b, INPUT_RSTICK_UP, VK_UP);
    bind(b, INPUT_RSTICK_DOWN, VK_DOWN);
    bind(b, INPUT_RSTICK_LEFT, VK_LEFT);
    bind(b, INPUT_RSTICK_RIGHT, VK_RIGHT);
    bind(b, INPUT_A, VK_SPACE);                  /* jump, and OK in menus */
    bind(b, INPUT_RIGHT_TRIGGER, VK_RCONTROL);   /* primary fire */
    bind(b, INPUT_LEFT_TRIGGER, VK_RSHIFT);      /* secondary fire */
    bind(b, INPUT_WHITE, 'Q');                   /* previous weapon */
    bind(b, INPUT_BLACK, 'E');                   /* next weapon */
    bind(b, INPUT_B, VK_BACK);                   /* back in menus */
    bind(b, INPUT_Y, 'T');                       /* taunts and orders */
    bind(b, INPUT_BACK, VK_TAB);                 /* scoreboard */
    bind(b, INPUT_START, VK_RETURN);
    bind(b, INPUT_START, VK_ESCAPE);
    /* F (stats) is read by the report hook. */
}

/* ---- the mouse ---------------------------------------------------------- */

static void mouse_apply(void)
{
    if (!s_mouse) {
        mkb_set_enabled(0);
        return;
    }
    mkb_configure("keys", "0");              /* the key map has the keys */
    /* Before the report hook, so Modern's swap makes these primary and
     * secondary fire in both schemes. */
    mkb_configure("btn_left", s_scheme == UC1_MODERN ? "rt" : "lt");
    mkb_configure("btn_right", s_scheme == UC1_MODERN ? "lt" : "rt");
    mkb_configure("btn_middle", "none");
    mkb_configure("btn_x1", "a");            /* jump */
    mkb_configure("btn_x2", "none");
    mkb_configure("wheel", "b");             /* next weapon */
    mkb_set_enabled(1);
}

/* ---- the menu ----------------------------------------------------------- */

static int scheme_get(void) { return s_scheme; }

static void scheme_set(int v)
{
    s_scheme = v == UC1_ORIGINAL ? UC1_ORIGINAL : UC1_MODERN;
    mouse_apply();
}

static const char *const s_names[] = { "Original", "Modern" };
static const char *const s_values[] = { "original", "modern" };

static const FbGameChoice s_choice = {
    "Control scheme", "Layout",
    "Modern fires with RT and changes weapon with the bumpers, with the scoreboard on "
    "Back and stats on a tap of D-pad down. Original is the 2002 layout, with primary fire on LT.",
    "input", "controls", "UC1_CONTROLS",
    2, s_names, s_values, UC1_MODERN, scheme_get, scheme_set
};

static int mouse_get(void) { return s_mouse; }

static void mouse_set(int v)
{
    s_mouse = v != 0;
    mouse_apply();
}

static const char *const s_onoff[] = { "Off", "On" };
static const char *const s_onoff_ini[] = { "0", "1" };

static const FbGameChoice s_mouse_choice = {
    "Mouse aim", "Layout",
    "Aims with the mouse and fires with a click, hiding the pointer while the game has "
    "the focus. F9 lets go of it; this menu always gives it back.",
    "input", "mouse_aim", "UC1_MOUSE_AIM",
    2, s_onoff, s_onoff_ini, 0, mouse_get, mouse_set
};

static const FbControlsCard s_card_modern = {
    "Modern controls",
    {
        [UI_PAD_LT]     = "Secondary fire",
        [UI_PAD_LB]     = "Previous weapon",
        [UI_PAD_BACK]   = "Scoreboard",
        [UI_PAD_LSTICK] = "Move; click: jump",
        [UI_PAD_DPAD]   = "Move; tap down: stats",
        [UI_PAD_RT]     = "Primary fire",
        [UI_PAD_RB]     = "Next weapon",
        [UI_PAD_START]  = "Menu",
        [UI_PAD_Y]      = "Taunts and orders",
        [UI_PAD_X]      = "Previous weapon",
        [UI_PAD_B]      = "Next weapon",
        [UI_PAD_A]      = "Jump",
        [UI_PAD_RSTICK] = "Look; click: centre view",
    },
    "Keyboard: WASD move, arrows look, Space jump, Right Ctrl / Right Shift fire, Q E weapons, "
    "Tab scoreboard, F stats, T taunts, Enter menu.\n"
    "Mouse aim on: click primary fire, right click secondary, wheel next weapon, X1 jump."
};

static const FbControlsCard s_card_original = {
    "Original controls",
    {
        [UI_PAD_LT]     = "Primary fire",
        [UI_PAD_LB]     = "Stats",
        [UI_PAD_BACK]   = "Voice channels",
        [UI_PAD_LSTICK] = "Move; click: jump",
        [UI_PAD_DPAD]   = "Move",
        [UI_PAD_RT]     = "Secondary fire",
        [UI_PAD_RB]     = "Scoreboard",
        [UI_PAD_START]  = "Menu",
        [UI_PAD_Y]      = "Taunts and orders",
        [UI_PAD_X]      = "Previous weapon",
        [UI_PAD_B]      = "Next weapon",
        [UI_PAD_A]      = "Jump",
        [UI_PAD_RSTICK] = "Look; click: centre view",
    },
    "Jump again in the air to double jump; tap a direction twice to dodge.\n"
    "Mouse aim on: click primary fire, right click secondary fire, wheel next weapon, X1 jump."
};

static const FbControlsCard *card(void)
{
    return s_scheme == UC1_MODERN ? &s_card_modern : &s_card_original;
}

void uc1_controls_init(void)
{
    g_xbox_pad_report_hook = report_hook;
    g_xbox_keyboard_bindings_hook = keys_hook;
    xbox_FbAddChoice(&s_choice);
    xbox_FbAddChoice(&s_mouse_choice);
    xbox_FbSetControlsCard(card, "Controls reference",
                           "The chosen control scheme on a controller, with the keyboard and mouse under it.");
}
