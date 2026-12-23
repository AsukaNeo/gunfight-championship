/*
 * Gunfight Championship's controls: the game's own pad layout, a mouse aim
 * switch and a Controls reference card (KB guides/controls-template.md).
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
 * The game also remaps any action itself (a CUSTOM preset on that screen)
 * and has Invert Look Y under Settings > Input.
 *
 * No Modern scheme yet: one needs the user's yes first (the template's
 * rule 2), and no Look up/down row, as the game has its own.
 *
 * Mouse aim ([input] mouse_aim=1, UC1_MOUSE_AIM), off by default: the
 * toolkit's mouse layer aims with the mouse and holds the pointer while the
 * game has the focus (F9 lets go; the settings menu gives it back). Left
 * click is primary fire (LT), right click secondary fire (RT), the wheel
 * picks the next weapon and X1 jumps.
 */
#include <windows.h>
#include <stdint.h>

#include "mkb_input.h"
#include "fb_game.h"
#include "fb_ui.h"

static volatile int s_mouse;

static void mouse_apply(void)
{
    if (!s_mouse) {
        mkb_set_enabled(0);
        return;
    }
    mkb_configure("keys", "0");              /* the key map has the keys */
    mkb_configure("btn_left", "lt");         /* primary fire */
    mkb_configure("btn_right", "rt");        /* secondary fire */
    mkb_configure("btn_middle", "none");
    mkb_configure("btn_x1", "a");            /* jump */
    mkb_configure("btn_x2", "none");
    mkb_configure("wheel", "b");             /* next weapon */
    mkb_set_enabled(1);
}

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

static const FbControlsCard s_card = {
    "Controls",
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

static const FbControlsCard *card(void) { return &s_card; }

void uc1_controls_init(void)
{
    xbox_FbAddChoice(&s_mouse_choice);
    xbox_FbSetControlsCard(card, "Controls reference",
                           "What each button does, with the mouse under it.");
}
