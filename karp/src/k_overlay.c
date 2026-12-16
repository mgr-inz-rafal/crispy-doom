//
// DESCRIPTION:
//	Karp overlay (-karpoverlay): for showing the
//	bot to an audience, without a broadcast program - the Karp logo at the
//	top of the game's picture and under it a line saying what the bot is
//	about, drawn over each frame in the window's own pixels (H13), so
//	neither Doom's palette, its low resolution nor its screen flashes touch
//	them, and they stay over the menus and the finale too - the lines over
//	the intermission, not the logo.
//
//	The logo is karp_logo.png next to the executable (the build copies
//	karp/assets/karp_logo.png there), read once, trimmed to what shows and
//	shrunk to the size it is drawn at. The line is in Doom's own HUD font,
//	read from the IWAD (STCFN), in the logo lettering's lime, outlined in
//	black, at a whole multiple of its pixels.
//
//	Two lines, coarse (the user: they cannot flicker, and need far less than
//	the console says; two levels, 2026-11-28, after one line was mostly
//	"fighting monsters" and "collecting loot"). The goal's, steady: what
//	the bot is after (k_brain.h: k_activity_t) - a key, the exit, the loot
//	before it, a boss - "exploring while" it while an explorer's place is
//	gone to on the way; a run out of a fight and a fall back over it. Under
//	it, smaller and quicker, the subgoal's: a fight - with the chainsaw
//	chosen for it, one of its own lines (an easter egg) - a hold, a switch
//	while it is worked ("opening a door with a switch"), barrels while shot
//	at, a lift waited for or ridden, the goal standing with no way for now
//	or resting, an item fetched; nothing shown when there is none.
//
//	A new line shows once it has held for a moment (ENTER_MS and the like:
//	passing pickups never show; the goal's ENTER_GOAL_MS), and a line shown
//	stays at least SHOW_MS (a switch's SHOW_FIX_MS, the goal's SHOW_GOAL_MS)
//	while it is still true; once what it says is over, the next shows at
//	once (ENTER_OVER_MS), as do a run out of a fight, a fall back, the
//	level's end or the player's death. Short, so the subgoal's line is a
//	second behind the game at most - a little shaky rather than stale (the
//	user). Lines cross-fade. Each line shown is logged, to count the
//	changes.
//

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "SDL.h"

#include "doomstat.h"
#include "i_swap.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_misc.h"
#include "v_patch.h"
#include "w_wad.h"
#include "z_zone.h"

#include "karp.h"
#include "k_brain.h"
#include "k_combat.h"
#include "k_demo.h"
#include "k_items.h"
#include "k_log.h"
#include "k_nav.h"
#include "k_overlay.h"
#include "k_specials.h"

// Our own logo only, never an image from elsewhere (third_party/stb/VERSION).
// Not STBI_NO_LINEAR: with it and PNG only, v2.31 leaves a function it uses
// undefined (stbi__mad4sizes_valid).
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

// The logo: its file, next to the executable; its width, a share of the
// game's picture; its gap from the top, a share of the picture's height;
// the alpha from which one of its pixels shows (the empty margins round it
// are trimmed).
#define LOGO_FILE "karp_logo.png"
#define LOGO_SHARE 0.40
#define LOGO_GAP 0.015
#define LOGO_SEEN 8

// The line: its gap under the logo, a share of the picture's height; the
// picture's height for each whole multiple of the font's pixels (5 at
// 1080); the most of the picture's width it may take; the lime of the
// logo's lettering.
#define LINE_GAP 0.008
#define LINE_STEP 216
#define LINE_FIT 0.96
#define LINE_R 140
#define LINE_G 255
#define LINE_B 0

// The subgoal's line under it: its gap, a share of the picture's height;
// the picture's height for each whole multiple of the font's pixels (3 at
// 1080, 3/5 of the goal's); a light grey (the user: the eye reads the
// goal's first).
#define SUB_GAP 0.006
#define SUB_STEP 360
#define SUB_R 230
#define SUB_G 230
#define SUB_B 230

// Doom's HUD font (hu_stuff.c: HU_FONTSTART to HU_FONTEND, a space 4 wide).
#define FONT_FIRST '!'
#define FONT_LAST '_'
#define FONT_COUNT (FONT_LAST - FONT_FIRST + 1)
#define FONT_SPACE 4

// How long a new line holds before it shows: the goal's (steady: a place
// begun or done, an item's detour, settle first); and the subgoal's - most,
// an item fetched (the quickest pickups never show), a switch, barrels or a
// lift worked, a fight - a run out of one or a fall back, the level over or
// the player dead. Short: the subgoal's line half a second behind the game
// at most (the user: rather a little shaky than "fighting monsters" for
// seconds after the last imp died; then, E3M1, "getting the rocket
// launcher" 1.3 s after it was gone for, with 1.2 s for an item, read late).
#define ENTER_GOAL_MS 1500
#define ENTER_MS 700
#define ENTER_ITEM_MS 600
#define ENTER_FIX_MS 500
#define ENTER_FIGHT_MS 300

// A fight goes on through moments with nothing to fight in sight - monsters
// stepping out of it, the target changing, combat's battle over for a tic -
// of up to FIGHT_GRACE_MS, unless no monster is awake after the player any
// more (the user's E3M1 run: imps in and out of sight, the line wanted went
// from the fight to the hold and back every 0.4-0.5 s, and none showed for
// 2.7 s; the gaps in a fight 0.1-0.7 s, between fights 1.8 s or more).
#define FIGHT_GRACE_MS 800
#define ENTER_URGENT_MS 500
#define ENTER_NOW_MS 200

// Once what the line shown says is over (the key picked up, the fight won,
// the switch's door open), the next shows as soon as it has held this long
// - the brain's goals settling over a tic or two, not a flash of one in
// between - whatever the waits above and the stays below.
#define ENTER_OVER_MS 200

// How long a line shown stays at least, but for an urgent one (a run out
// of a fight, a fall back, the level over, the player dead): the goal's,
// most, and a switch's, barrels' or lift's (gone soon after the work, not
// over the run on - the user: "opening..." stayed while the bot ran on
// through a corridor).
#define SHOW_GOAL_MS 3000
#define SHOW_MS 1500
#define SHOW_FIX_MS 1000

// The least a line shown stays, even once what it says is over or a line
// before it comes (a fight while an item is fetched), but for an urgent one
// (a clip picked up 0.1 s after its line showed flashed it).
#define SHOW_LEAST_MS 800

// The cross-fade; how recent a fight makes a run for health one out of it.
#define FADE_MS 250
#define FOUGHT_MS 3000

// The chainsaw's lines, for a fight with it (the user, 2026-11-26: the bot
// is very good with it - an easter egg), in place of the other fight lines:
// one at random, kept for another fight with it within SAW_SAME_MS of the
// last, so a pack sawn through reads as one.
#define SAW_SAME_MS 5000

static const char *saw_lines[] =
{
    "Rip and tear",
    "Meat processing initiated",
    "Going full Doomguy",
    "Chainsaw diplomacy",
    "Applying melee solution",
    "Organ redistribution",
    "Preparing monster mince",
    "Chunk generation",
    "Here's Johnny!",
    "Texas-style landscaping",
    "Look mom, I'm a lumberjack!",
};

#define LINE_LEN 64

// A glyph in the font's strip: where, its size, and its patch offsets.
typedef struct
{
    int x, w, h;
    int left, top;
} glyph_t;

static unsigned char *logo;         // RGBA, trimmed
static int logo_w, logo_h;

static glyph_t glyphs[FONT_COUNT];
static unsigned char *font;         // RGBA strip of every glyph
static int font_w, font_h;

// Made for the renderer they belong to: gone with it if it is made again.
static SDL_Renderer *made_for;
static SDL_Texture *logo_texture;
static int logo_texture_w, logo_texture_h;
static SDL_Texture *font_texture;

// A line of the overlay: the goal's, or the subgoal's under it.
typedef struct
{
    const char *name;               // for the log
    char shown[LINE_LEN];           // the line on screen, since when, for
    Uint32 shown_since;             // how long at least
    Uint32 shown_stay;
    char shown_base[LINE_LEN];      // what it says undecorated (GoalLine)
    char fading[LINE_LEN];          // the one before, fading out
    char pending[LINE_LEN];         // the one that would follow, since when
    Uint32 pending_since;
} slot_t;

// The line wanted in a slot now.
typedef struct
{
    boolean say;                    // false for no say: the line shown stays
    char text[LINE_LEN];            // "" hides the line
    char base[LINE_LEN];            // undecorated
    int enter;                      // how long it must hold before it shows
    int stay;                       // how long it stays once shown
    boolean urgent;                 // it may cut the line shown short
    boolean live;                   // the line shown is still true
    boolean outranks;               // it comes before the line shown, still
                                    // true: that one stays SHOW_LEAST_MS only
} want_t;

static slot_t goal_slot = { "overlay" };
static slot_t sub_slot = { "overlay below" };
static Uint32 fought_at;            // when last in a fight; 0 never
static Uint32 fight_seen_at;        // when last with something to fight; 0
                                    // never (FIGHT_GRACE_MS)
static int fight_kind = -1;         // the tougher kind named for the fight
                                    // going on (FightLine), -1 none

static int saw_order[arrlen(saw_lines)];    // the chainsaw lines to come
static int saw_left;
static unsigned int saw_seed;
static int saw_line = -1;           // the one for the fight, -1 none yet
static Uint32 saw_at;               // when a chainsaw line was last true
static boolean saw_fight;           // a fight the chainsaw was chosen in, on

void K_Overlay_Enable(void)
{
    K_Log(K_LOG_SYS, K_LOG_INFO, "overlay enabled");
}

// Reads the logo, trimmed to the box of its pixels that show.
static void LoadLogo(void)
{
    char *path = M_StringJoin(exedir, LOGO_FILE, NULL);
    int w, h, channels, x, y, x0, y0, x1 = -1, y1 = -1;
    unsigned char *pixels = stbi_load(path, &w, &h, &channels, 4);

    if (pixels == NULL)
    {
        K_Log(K_LOG_SYS, K_LOG_WARN, "overlay: no logo - %s: %s", path, stbi_failure_reason());
        free(path);
        return;
    }

    x0 = w;
    y0 = h;

    for (y = 0; y < h; ++y)
    {
        for (x = 0; x < w; ++x)
        {
            if (pixels[(y * w + x) * 4 + 3] >= LOGO_SEEN)
            {
                x0 = SDL_min(x0, x);
                x1 = SDL_max(x1, x);
                y0 = SDL_min(y0, y);
                y1 = SDL_max(y1, y);
            }
        }
    }

    if (x1 < 0)
    {
        K_Log(K_LOG_SYS, K_LOG_WARN, "overlay: the logo %s shows nothing", path);
        stbi_image_free(pixels);
        free(path);
        return;
    }

    logo_w = x1 - x0 + 1;
    logo_h = y1 - y0 + 1;
    logo = malloc(logo_w * logo_h * 4);

    for (y = 0; y < logo_h; ++y)
    {
        memcpy(logo + y * logo_w * 4, pixels + ((y0 + y) * w + x0) * 4, logo_w * 4);
    }

    K_Log(K_LOG_SYS, K_LOG_INFO, "overlay: logo %s, %dx%d, of it %dx%d shown", path, w, h,
          logo_w, logo_h);
    stbi_image_free(pixels);
    free(path);
}

// Doom's HUD font from the IWAD, as hu_stuff.c loads it, into one strip:
// each pixel grey by its colour's brightness (the brightest white), so the
// lime it is drawn in keeps the font's shading.
static void LoadFont(void)
{
    const byte *palette;
    byte *index, *mask;
    int lumps[FONT_COUNT];
    int c, x = 0, brightest = 1, i, palette_lump;
    char name[9];

    for (c = 0; c < FONT_COUNT; ++c)
    {
        const patch_t *patch;

        M_snprintf(name, sizeof(name), "STCFN%.3d", c + FONT_FIRST);
        lumps[c] = W_CheckNumForName(name);
        memset(&glyphs[c], 0, sizeof(glyphs[c]));

        if (lumps[c] < 0)
        {
            continue;
        }

        patch = W_CacheLumpNum(lumps[c], PU_STATIC);
        glyphs[c].x = x;
        glyphs[c].w = SHORT(patch->width);
        glyphs[c].h = SHORT(patch->height);
        glyphs[c].left = SHORT(patch->leftoffset);
        glyphs[c].top = SHORT(patch->topoffset);
        x += glyphs[c].w + 1;
        font_h = SDL_max(font_h, glyphs[c].h);
    }

    font_w = x;

    if (font_w == 0 || font_h == 0)
    {
        K_Log(K_LOG_SYS, K_LOG_WARN, "overlay: no HUD font in the IWAD - no line");
        return;
    }

    index = calloc(font_w * font_h, 1);
    mask = calloc(font_w * font_h, 1);

    // The posts of each column (r_draw: a delta not past the last one is
    // relative, as crispy reads tall patches).
    for (c = 0; c < FONT_COUNT; ++c)
    {
        const patch_t *patch;
        int col;

        if (lumps[c] < 0)
        {
            continue;
        }

        patch = W_CacheLumpNum(lumps[c], PU_STATIC);

        for (col = 0; col < glyphs[c].w; ++col)
        {
            const column_t *column = (const column_t *) ((const byte *) patch
                                                          + LONG(patch->columnofs[col]));
            int top = -1;

            while (column->topdelta != 0xff)
            {
                const byte *source = (const byte *) column + 3;

                top = column->topdelta <= top ? top + column->topdelta : column->topdelta;

                for (i = 0; i < column->length; ++i)
                {
                    int y = top + i;

                    if (y >= 0 && y < font_h)
                    {
                        index[y * font_w + glyphs[c].x + col] = source[i];
                        mask[y * font_w + glyphs[c].x + col] = 1;
                    }
                }

                column = (const column_t *) ((const byte *) column + column->length + 4);
            }
        }

        W_ReleaseLumpNum(lumps[c]);
        W_ReleaseLumpNum(lumps[c]);
    }

    palette_lump = W_GetNumForName("PLAYPAL");
    palette = W_CacheLumpNum(palette_lump, PU_STATIC);

    for (i = 0; i < font_w * font_h; ++i)
    {
        const byte *rgb = palette + index[i] * 3;

        if (mask[i])
        {
            brightest = SDL_max(brightest, SDL_max(rgb[0], SDL_max(rgb[1], rgb[2])));
        }
    }

    font = calloc(font_w * font_h * 4, 1);

    for (i = 0; i < font_w * font_h; ++i)
    {
        const byte *rgb = palette + index[i] * 3;
        int grey = SDL_max(rgb[0], SDL_max(rgb[1], rgb[2])) * 255 / brightest;

        if (mask[i])
        {
            font[i * 4] = font[i * 4 + 1] = font[i * 4 + 2] = (unsigned char) grey;
            font[i * 4 + 3] = 255;
        }
    }

    W_ReleaseLumpNum(palette_lump);
    free(index);
    free(mask);
    K_Log(K_LOG_SYS, K_LOG_INFO, "overlay: HUD font, %d glyphs in a %dx%d strip", FONT_COUNT,
          font_w, font_h);
}

void K_Overlay_Open(void)
{
    LoadLogo();
    LoadFont();
}

void K_Overlay_Close(void)
{
    // The renderer is still there (I_ShutdownGraphics comes after).
    if (made_for != NULL)
    {
        if (logo_texture != NULL)
        {
            SDL_DestroyTexture(logo_texture);
        }

        if (font_texture != NULL)
        {
            SDL_DestroyTexture(font_texture);
        }
    }

    made_for = NULL;
    logo_texture = NULL;
    font_texture = NULL;
    free(logo);
    free(font);
    logo = NULL;
    font = NULL;
}

//
// The line
//

// A kind of monster's name, for more than one of it: "barons of hell",
// "mancubi", "cyberdemons".
static void Plural(const char *name, char *buf, int len)
{
    const char *of = strstr(name, " of ");
    size_t n = strlen(name);

    if (of != NULL)
    {
        M_snprintf(buf, len, "%.*ss%s", (int) (of - name), name, of);
    }
    else if (n > 2 && !strcmp(name + n - 2, "us"))
    {
        M_snprintf(buf, len, "%.*si", (int) (n - 2), name);
    }
    else
    {
        M_snprintf(buf, len, "%ss", name);
    }
}

// The kind a map needs dead, by how many are left: "the baron of hell",
// "the barons of hell".
static void Bosses(int kind, const char *name, char *buf, int len)
{
    k_vec2_t at[16];
    char plural[48];

    if (K_Specials_FindMonsters(kind, at, arrlen(at)) > 1)
    {
        Plural(name, plural, sizeof(plural));
        M_snprintf(buf, len, "THE %s", plural);
    }
    else
    {
        M_snprintf(buf, len, "THE %s", name);
    }
}

// An item fetched, by what it is (k_itemkind_t): the spheres and berserk by
// name, other health as health.
static void ItemLine(int kind, const char *name, char *buf, int len)
{
    boolean big;

    name = name != NULL ? name : "";
    big = !strcmp(name, "soulsphere") || !strcmp(name, "megasphere") || !strcmp(name, "berserk");

    switch (kind)
    {
        case K_ITEM_HEALTH:
            if (big)
            {
                M_snprintf(buf, len, "GRABBING THE %s", name);
            }
            else
            {
                M_StringCopy(buf, "GETTING HEALTH", len);
            }
            break;

        // Spelt as Doom spells it, on screen (the user); "armour" in the code.
        // Green or blue by name (the user).
        case K_ITEM_ARMOUR:
            M_StringCopy(buf, !strcmp(name, "green armour") ? "GETTING GREEN ARMOR"
                            : !strcmp(name, "blue armour") ? "GETTING BLUE ARMOR"
                            : "GETTING AN ARMOR BONUS", len);
            break;

        case K_ITEM_AMMO:
            M_StringCopy(buf, "REPLENISHING AMMO", len);
            break;

        case K_ITEM_WEAPON:
            M_snprintf(buf, len, !strcmp(name, "backpack") ? "GETTING A %s" : "GETTING THE %s",
                       name);
            break;

        default:
            M_snprintf(buf, len, "GRABBING THE %s", name);
            break;
    }
}

// A switch or walk-over line worked for the way (k_opens_t, k_worked_t):
// "opening a door with a switch"; a walk-over line, crossed in passing, by
// the wait for what it moves.
static void TriggerLine(int opens, int worked, char *buf, int len)
{
    static const char *doing[] = { "OPENING THE WAY", "OPENING A DOOR", "LOWERING A LIFT",
                                   "RAISING A FLOOR", "LOWERING A FLOOR",
                                   "OPENING THE WAY BACK" };
    static const char *waiting[] = { "WAITING FOR THE WAY TO OPEN", "WAITING FOR A DOOR TO OPEN",
                                     "WAITING FOR A LIFT", "WAITING FOR A FLOOR TO RISE",
                                     "WAITING FOR A FLOOR TO LOWER", "WAITING FOR THE WAY BACK" };

    if (opens < 0 || opens >= (int) arrlen(doing))
    {
        opens = K_OPENS_WAY;
    }

    if (worked == K_WORKED_PRESS)
    {
        M_snprintf(buf, len, "%s WITH A SWITCH", doing[opens]);
    }
    else if (worked == K_WORKED_SHOOT)
    {
        M_snprintf(buf, len, "%s BY SHOOTING A SWITCH", doing[opens]);
    }
    else
    {
        M_StringCopy(buf, waiting[opens], len);
    }
}

// The goal's line - what the player is after - and its base, the line
// undecorated: while an explorer's place is gone to on the way to a key or
// the exit, "exploring on the way to" it (the user, 2026-11-28: exploring as
// a decoration of the goal; "exploring while getting the blue key" read as
// both at once, the key in hand); in the sweep before the exit, exploring
// before leaving; with no goal under the place, exploring the level. The
// goal is the same while the base is. False for none.
static boolean GoalLine(const k_activity_t *activity, char *buf, char *base, int len)
{
    static const char *keys[] = { "BLUE", "YELLOW", "RED" };
    boolean exploring = activity->exploring != K_EXPLORING_NONE;
    char bosses[64], target[32];

    switch (activity->kind)
    {
        case K_ACT_NONE:
            if (!exploring)
            {
                return false;
            }

            M_StringCopy(base, "EXPLORING THE LEVEL", len);
            M_StringCopy(buf, base, len);
            return true;

        case K_ACT_EXIT:
            M_StringCopy(target, activity->detail == 1 ? "THE SECRET EXIT" : "THE EXIT",
                         sizeof(target));
            M_snprintf(base, len, "GOING TO %s", target);
            break;

        case K_ACT_LOOT:
            M_StringCopy(base, "COLLECTING LOOT", len);
            M_StringCopy(buf, exploring ? "EXPLORING BEFORE LEAVING" : base, len);
            return true;

        case K_ACT_KEY:
            M_snprintf(target, sizeof(target), "THE %s KEY",
                       activity->detail >= 0 && activity->detail < (int) arrlen(keys)
                       ? keys[activity->detail] : "");
            M_snprintf(base, len, "GETTING %s", target);
            break;

        // Alone on the list: the switch or barrels the way needs.
        case K_ACT_TRIGGER:
            TriggerLine(activity->detail, activity->flag, base, len);
            M_StringCopy(buf, base, len);
            return true;

        case K_ACT_BARREL:
            M_StringCopy(base, "CLEARING BARRELS FROM THE WAY", len);
            M_StringCopy(buf, base, len);
            return true;

        // A line of its own (the user): what is crushed.
        case K_ACT_CRUSH:
            if (activity->detail > 1)
            {
                Plural(activity->name != NULL ? activity->name : "monster", target,
                       sizeof(target));
                M_snprintf(base, len, "CRUSHING THE %s", target);
            }
            else
            {
                M_snprintf(base, len, "CRUSHING THE %s",
                           activity->name != NULL ? activity->name : "MONSTER");
            }

            M_StringCopy(buf, base, len);
            return true;

        case K_ACT_BOSS:
            if (activity->flag)
            {
                M_snprintf(base, len, "CHASING THE %s", activity->name);
            }
            else
            {
                Bosses(activity->detail, activity->name, bosses, sizeof(bosses));
                M_snprintf(base, len, "HUNTING %s", bosses);
            }

            M_StringCopy(buf, base, len);
            return true;

        default:
            return false;
    }

    // A key or the exit.
    if (exploring)
    {
        M_snprintf(buf, len, "EXPLORING ON THE WAY TO %s", target);
    }
    else
    {
        M_StringCopy(buf, base, len);
    }

    return true;
}

// The toughest kind of monster in sight in the fight, not of the weak tier
// (k_combat.h: K_Combat_Weak) - of the target, and those seen awake after the
// player; -1 for none.
static int ToughKind(const k_combatstatus_t *combat)
{
    int i, kind = -1;
    double cost = 0.0;

    for (i = 0; i < K_Combat_MonsterCount(); ++i)
    {
        const k_monster_t *monster = K_Combat_Monster(i);

        if ((i == combat->target || (monster->visible && monster->awake && !monster->infighting))
         && !K_Combat_Weak(monster->type) && K_Combat_KindCost(monster->type) > cost)
        {
            kind = monster->type;
            cost = K_Combat_KindCost(monster->type);
        }
    }

    return kind;
}

// How many monsters of a kind (any, for -1) are awake after the player - the
// target too - in sight or not.
static int AwakeOf(const k_combatstatus_t *combat, int kind)
{
    int i, count = 0;

    for (i = 0; i < K_Combat_MonsterCount(); ++i)
    {
        const k_monster_t *monster = K_Combat_Monster(i);

        count += (kind < 0 || monster->type == kind)
              && (i == combat->target || (monster->awake && !monster->infighting));
    }

    return count;
}

// A fight going on: a boss on the player, or the kind the map needs dead
// fought, by name; a rocket volley; outmatched, from cover; a monster
// tougher than the weak tier by its kind (the user, 2026-11-28: "fighting
// monsters", and its own line for the tougher ones) - named for the rest of
// the fight while one of the kind is awake, in sight or not (a cacodemon
// out of sight for a moment, imps in it, no "fighting monsters" between);
// else the weak tier, as the small fry (the user: "fighting monsters" next
// to "fighting a cacodemon" read oddly to anyone new to it).
static void FightLine(const k_activity_t *activity, char *buf, int len)
{
    const k_combatstatus_t *combat = K_Combat_GetStatus();
    const k_monster_t *target = combat->target >= 0 && combat->target < K_Combat_MonsterCount()
                              ? K_Combat_Monster(combat->target) : NULL;
    int boss = K_Combat_Boss(), tough, count;
    char bosses[64];
    const char *name;

    if (fight_kind >= 0 && AwakeOf(combat, fight_kind) == 0)
    {
        fight_kind = -1;
    }

    tough = ToughKind(combat);

    if (tough >= 0 && (fight_kind < 0 || K_Combat_KindCost(tough) > K_Combat_KindCost(fight_kind)))
    {
        fight_kind = tough;
    }

    if (boss >= 0)
    {
        M_snprintf(buf, len, "FIGHTING THE %s", K_Combat_KindName(boss));
    }
    else if (activity->kind == K_ACT_BOSS && target != NULL && target->type == activity->detail)
    {
        Bosses(activity->detail, activity->name, bosses, sizeof(bosses));
        M_snprintf(buf, len, "FIGHTING %s", bosses);
    }
    else if (combat->volley > 0)
    {
        M_snprintf(buf, len, "ROCKET VOLLEY AT A PACK OF %d", combat->volley);
    }
    else if (K_Combat_Outmatched())
    {
        M_StringCopy(buf, "OUTNUMBERED - FIGHTING FROM COVER", len);
    }
    else if (fight_kind >= 0)
    {
        name = K_Combat_KindName(fight_kind);
        count = AwakeOf(combat, fight_kind);

        if (count > 1)
        {
            Plural(name, bosses, sizeof(bosses));
            M_snprintf(buf, len, "FIGHTING %s", bosses);
        }
        else
        {
            M_snprintf(buf, len, "FIGHTING %s %s",
                       name[0] != '\0' && strchr("aeiou", name[0]) != NULL ? "AN" : "A", name);
        }
    }
    else
    {
        M_StringCopy(buf, "FIGHTING THE SMALL FRY", len);
    }
}

// A lift or crusher on the route waited at (k_nav.h: walked up to it, past
// the walk); not doors - 90 of 103 open within 1.5 s (the user's Episode 2
// run), a line each would be all change. Else the goal standing with no
// way for now (k_waiting_t; the user, 2026-11-28: E3M6's secret exit waited
// for 30 s with nothing saying so), or resting after a fall back. False for
// none.
static boolean WaitLine(const k_activity_t *activity, char *buf, int len)
{
    if (!K_Nav_Waiting())
    {
        switch (activity->waiting)
        {
            case K_WAITING_WAY:
                M_StringCopy(buf, "NO WAY THERE YET - WAITING", len);
                return true;

            case K_WAITING_MOVING:
                M_StringCopy(buf, "WAITING FOR THE WAY TO OPEN", len);
                return true;

            case K_WAITING_REST:
                M_StringCopy(buf, "LYING LOW", len);
                return true;

            default:
                return false;
        }
    }

    switch (K_Nav_GetStatus()->action)
    {
        case K_ACTION_LIFT:
            M_StringCopy(buf, "WAITING FOR A LIFT", len);
            return true;

        case K_ACTION_RIDE:
            M_StringCopy(buf, "RIDING A LIFT", len);
            return true;

        case K_ACTION_CRUSHER:
            M_StringCopy(buf, K_Nav_GetStatus()->crusher_blocked
                              ? "WAITING FOR THE WAY UNDER A CRUSHER TO CLEAR"
                              : "WAITING FOR A CRUSHER TO RISE", len);
            return true;

        default:
            return false;
    }
}

// The next chainsaw line: all of them in a random order, each once before
// any again, never the same twice running (a new order's first is not the
// old one's last). Its own random numbers, not the game's (m_random.c): the
// overlay touches nothing of the game.
static int NextSawLine(void)
{
    int n = (int) arrlen(saw_lines), i, j, swap;

    if (saw_left == 0)
    {
        if (saw_seed == 0)
        {
            saw_seed = (unsigned int) time(NULL) ^ SDL_GetTicks();
        }

        for (i = 0; i < n; ++i)
        {
            saw_order[i] = i;
        }

        for (i = n - 1; i > 0; --i)
        {
            saw_seed = saw_seed * 1103515245u + 12345u;
            j = (int) ((saw_seed >> 16) % (unsigned int) (i + 1));
            swap = saw_order[i];
            saw_order[i] = saw_order[j];
            saw_order[j] = swap;
        }

        // Drawn from the end.
        if (saw_order[n - 1] == saw_line)
        {
            saw_order[n - 1] = saw_order[0];
            saw_order[0] = saw_line;
        }

        saw_left = n;
    }

    return saw_order[--saw_left];
}

// A chainsaw line while the chainsaw is chosen for the target (k_combat.h:
// sawing - brought up for it, if no fight starts too), and on through the
// fight while it stays in hand, between the monsters of a pack; not for a
// chainsaw merely in hand (the user: not when the game brought it up at its
// pickup, nor carried on after the sweep). False for none.
static boolean SawLine(const player_t *player, const k_combatstatus_t *combat,
                       boolean fighting, char *buf, int len, Uint32 now)
{
    boolean in_hand = player->readyweapon == wp_chainsaw
                   && (player->pendingweapon == wp_nochange
                       || player->pendingweapon == wp_chainsaw);

    if (combat->sawing)
    {
        saw_fight = true;
    }
    else if (!fighting || !in_hand)
    {
        saw_fight = false;
    }

    if (!saw_fight)
    {
        return false;
    }

    if (saw_line < 0 || now - saw_at > SAW_SAME_MS)
    {
        saw_line = NextSawLine();
    }

    saw_at = now;
    M_StringCopy(buf, saw_lines[saw_line], len);
    return true;
}

// Whether a line true now is the one shown in the slot.
static boolean Shown(char *line, const slot_t *slot)
{
    M_ForceUppercase(line);
    return line[0] != '\0' && !strcmp(line, slot->shown);
}

// A slot's line wanted: what it says (its base the same), and how it shows.
static void Want(want_t *want, const char *text, int enter, int stay, boolean urgent)
{
    want->say = true;
    M_StringCopy(want->text, text, sizeof(want->text));
    M_ForceUppercase(want->text);
    M_StringCopy(want->base, want->text, sizeof(want->base));
    want->enter = enter;
    want->stay = stay;
    want->urgent = urgent;
    want->live = false;
    want->outranks = false;
}

// The lines wanted now. The goal's: a run out of a fight, a fall back, the
// level ending with a boss's death, else the goal (GoalLine) - live while
// the goal is the same, decorated or not. The subgoal's: of the lines true
// for it now (an item run for out of a fight, a fight or the chainsaw, a
// hold, a switch or barrels worked, a lift or crusher waited at or the goal
// standing (WaitLine), getting
// unstuck, an item fetched, a telefrag, a secret looked for, the route walked
// warily) the first -
// live while the one shown is any of them; "" for none. Live: once the line
// shown is not, what it said is over, and the next shows at once. No say in
// a menu, nor for the goal's with nothing on the bot's list: the line shown
// stays.
static void Lines(want_t *goal, want_t *sub, Uint32 now)
{
    const player_t *player = &players[consoleplayer];
    const k_combatstatus_t *combat;
    k_activity_t activity;
    boolean fighting, escaping, invulnerability;
    char escape[LINE_LEN] = "", fight[LINE_LEN] = "", hold[LINE_LEN] = "", fix[LINE_LEN] = "";
    char wait[LINE_LEN] = "", stuck[LINE_LEN] = "", item[LINE_LEN] = "";
    char telefrag[LINE_LEN] = "", secret[LINE_LEN] = "", wary[LINE_LEN] = "";
    char *candidates[] = { escape, fight, hold, fix, wait, stuck, item, telefrag, secret, wary };
    int i, shown_rank = -1, first = -1;

    Want(goal, "", ENTER_NOW_MS, SHOW_GOAL_MS, true);
    Want(sub, "", ENTER_NOW_MS, SHOW_MS, true);

    if (gamestate == GS_INTERMISSION)
    {
        Want(goal, "LEVEL COMPLETE", ENTER_NOW_MS, SHOW_GOAL_MS, true);
        return;
    }

    if (gamestate == GS_FINALE)
    {
        Want(goal, "EPISODE COMPLETE", ENTER_NOW_MS, SHOW_GOAL_MS, true);
        return;
    }

    if (gamestate != GS_LEVEL || !K_AutoplayEnabled())
    {
        return;
    }

    if (player->playerstate == PST_DEAD)
    {
        if (K_Demo_Enabled())
        {
            Want(goal, "TRYING AGAIN", ENTER_NOW_MS, SHOW_GOAL_MS, true);
        }

        return;
    }

    if (menuactive || paused)
    {
        goal->say = sub->say = false;
        return;
    }

    // Demo mode, trapped for good: the level tried again soon (k_demo.c).
    if (K_Demo_Trapped())
    {
        Want(goal, "TRAPPED FOR GOOD", ENTER_NOW_MS, SHOW_GOAL_MS, true);
        Want(sub, "RELOADING SOON", ENTER_NOW_MS, SHOW_MS, true);
        return;
    }

    // A fight while there is something to fight: combat's battle goes on
    // a second past the last kill, to be sure (E1M1: the imp dead at 19.8 s,
    // the fight over at 20.8 s). On through a moment with nothing in sight
    // (FIGHT_GRACE_MS), while a monster is awake after the player.
    combat = K_Combat_GetStatus();

    if (combat->battle && (combat->target >= 0 || combat->awake > 0))
    {
        fight_seen_at = SDL_max(now, 1);
    }

    fighting = fight_seen_at != 0 && now - fight_seen_at < FIGHT_GRACE_MS
            && (now == fight_seen_at || AwakeOf(combat, -1) > 0);

    if (fighting)
    {
        fought_at = SDL_max(now, 1);
    }
    else
    {
        fight_kind = -1;
    }

    K_Brain_Activity(&activity);
    escaping = activity.sub == K_ACT_ESCAPE && fought_at != 0 && now - fought_at < FOUGHT_MS
            && !K_Combat_Invulnerable();
    invulnerability = escaping && activity.sub_name != NULL
                   && !strcmp(activity.sub_name, "invulnerability");

    // The goal's.
    if (escaping)
    {
        Want(goal, invulnerability ? "RUNNING FOR THE INVULNERABILITY" : "ESCAPING THE FIGHT",
             ENTER_URGENT_MS, SHOW_GOAL_MS, true);
    }
    else if (activity.kind == K_ACT_FALLBACK)
    {
        Want(goal, "FALLING BACK TO RECOVER", ENTER_URGENT_MS, SHOW_GOAL_MS, true);
    }
    else if (activity.kind == K_ACT_IDLE)
    {
        Want(goal, "IDLE", ENTER_NOW_MS, SHOW_GOAL_MS, true);
    }
    else if (GoalLine(&activity, goal->text, goal->base, LINE_LEN))
    {
        M_ForceUppercase(goal->text);
        M_ForceUppercase(goal->base);
        goal->enter = ENTER_GOAL_MS;
        goal->urgent = false;
    }
    else
    {
        goal->say = false;
    }

    goal->live = goal_slot.shown[0] != '\0' && !strcmp(goal->base, goal_slot.shown_base);

    // The boss dying: nothing under it.
    if (activity.kind == K_ACT_IDLE)
    {
        return;
    }

    // The subgoal's: every line true now.
    if (escaping && !invulnerability)
    {
        ItemLine(activity.sub_detail, activity.sub_name, escape, sizeof(escape));
    }

    if (!SawLine(player, combat, fighting, fight, sizeof(fight), now) && fighting)
    {
        FightLine(&activity, fight, sizeof(fight));
    }

    if (combat->holding)
    {
        M_StringCopy(hold, "LURING THE MONSTERS OUT", sizeof(hold));
    }

    if (combat->wary)
    {
        M_StringCopy(wary, combat->wary_waiting ? "WAITING FOR THEM TO COME"
                                                : "ADVANCING CAREFULLY", sizeof(wary));
    }

    if (activity.sub == K_ACT_TRIGGER)
    {
        TriggerLine(activity.sub_detail, activity.sub_flag, fix, sizeof(fix));
    }
    else if (activity.sub == K_ACT_BARREL)
    {
        M_StringCopy(fix, "CLEARING BARRELS FROM THE WAY", sizeof(fix));
    }
    else if (activity.sub == K_ACT_CRUSH)
    {
        M_StringCopy(fix, activity.sub_flag ? "WAITING FOR MONSTERS TO BE CRUSHED"
                                            : "STARTING THE CRUSHER", sizeof(fix));
    }

    WaitLine(&activity, wait, sizeof(wait));

    if (K_Nav_Unsticking())
    {
        M_StringCopy(stuck, "GETTING UNSTUCK", sizeof(stuck));
    }

    if (!escaping && (activity.sub == K_ACT_ITEM || activity.sub == K_ACT_ESCAPE))
    {
        ItemLine(activity.sub_detail, activity.sub_name, item, sizeof(item));
    }
    else if (activity.sub == K_ACT_TELEFRAG && activity.sub_name != NULL)
    {
        M_snprintf(telefrag, sizeof(telefrag), "TELEFRAGGING THE %s", activity.sub_name);
    }

    if (activity.exploring == K_EXPLORING_SECRET)
    {
        M_StringCopy(secret, "LOOKING FOR A SECRET", sizeof(secret));
    }

    // Which of them is the one shown, and the first.
    for (i = 0; i < (int) arrlen(candidates); ++i)
    {
        if (Shown(candidates[i], &sub_slot) && shown_rank < 0)
        {
            shown_rank = i;
        }

        if (candidates[i][0] != '\0' && first < 0)
        {
            first = i;
        }
    }

    // The first of them.
    if (escape[0] != '\0')
    {
        Want(sub, escape, ENTER_URGENT_MS, SHOW_MS, true);
    }
    else if (fight[0] != '\0')
    {
        Want(sub, fight, ENTER_FIGHT_MS, SHOW_MS, false);
    }
    else if (hold[0] != '\0')
    {
        Want(sub, hold, ENTER_MS, SHOW_MS, false);
    }
    else if (fix[0] != '\0')
    {
        Want(sub, fix, ENTER_FIX_MS, SHOW_FIX_MS, false);
    }
    else if (wait[0] != '\0')
    {
        Want(sub, wait, ENTER_FIX_MS, SHOW_FIX_MS, false);
    }
    else if (stuck[0] != '\0')
    {
        Want(sub, stuck, ENTER_MS, SHOW_MS, false);
    }
    else if (item[0] != '\0')
    {
        Want(sub, item, ENTER_ITEM_MS, SHOW_MS, false);
    }
    else if (telefrag[0] != '\0')
    {
        Want(sub, telefrag, ENTER_MS, SHOW_MS, false);
    }
    else if (secret[0] != '\0')
    {
        Want(sub, secret, ENTER_MS, SHOW_MS, false);
    }
    else if (wary[0] != '\0')
    {
        Want(sub, wary, ENTER_MS, SHOW_MS, false);
    }
    else
    {
        Want(sub, "", ENTER_OVER_MS, SHOW_MS, false);
    }

    sub->live = shown_rank >= 0;
    sub->outranks = shown_rank >= 0 && first >= 0 && first < shown_rank;
}

// A slot's line shown: a new one once it has held long enough, and the one
// shown has stayed long enough or is cut short - or at once, near enough,
// once what the one shown says is over (the user: the blue key picked up,
// its line stayed a second or two).
static void UpdateSlot(slot_t *slot, const want_t *want, Uint32 now)
{
    int enter = want->enter;

    if (!want->say || !strcmp(want->text, slot->shown))
    {
        slot->pending[0] = '\0';
        return;
    }

    if (strcmp(want->text, slot->pending))
    {
        M_StringCopy(slot->pending, want->text, sizeof(slot->pending));
        slot->pending_since = now;
        return;
    }

    if (!want->live && slot->shown[0] != '\0')
    {
        enter = SDL_min(enter, ENTER_OVER_MS);
    }

    if (now - slot->pending_since < (Uint32) enter
     || (slot->shown[0] != '\0' && !want->urgent
         && now - slot->shown_since < (want->live && !want->outranks ? slot->shown_stay
                                                                    : SHOW_LEAST_MS)))
    {
        return;
    }

    M_StringCopy(slot->fading, slot->shown, sizeof(slot->fading));
    M_StringCopy(slot->shown, want->text, sizeof(slot->shown));
    M_StringCopy(slot->shown_base, want->base, sizeof(slot->shown_base));
    slot->shown_since = now;
    slot->shown_stay = want->stay;
    slot->pending[0] = '\0';
    K_Log(K_LOG_SYS, K_LOG_INFO, "%s: %s", slot->name,
          slot->shown[0] != '\0' ? slot->shown : "(no line)");
}

static void UpdateLines(Uint32 now)
{
    want_t goal, sub;

    Lines(&goal, &sub, now);
    UpdateSlot(&goal_slot, &goal, now);
    UpdateSlot(&sub_slot, &sub, now);
}

//
// Drawing
//

// The textures, made for the renderer (again if it was made again: theirs
// went with the old one).
static void MakeTextures(SDL_Renderer *renderer)
{
    if (renderer != made_for)
    {
        made_for = renderer;
        logo_texture = NULL;
        font_texture = NULL;
        logo_texture_w = logo_texture_h = 0;
    }

    if (font != NULL && font_texture == NULL)
    {
        font_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                         SDL_TEXTUREACCESS_STATIC, font_w, font_h);

        if (font_texture != NULL)
        {
            SDL_UpdateTexture(font_texture, NULL, font, font_w * 4);
            SDL_SetTextureBlendMode(font_texture, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(font_texture, SDL_ScaleModeNearest);
        }
    }
}

// The logo shrunk to w by h: each pixel the average of those it covers,
// weighed by how much they show (no dark fringe at the edges).
static unsigned char *Shrink(int w, int h)
{
    unsigned char *out = malloc(w * h * 4);
    int x, y, i, j;

    for (y = 0; y < h; ++y)
    {
        int y0 = y * logo_h / h, y1 = SDL_max(y0 + 1, (y + 1) * logo_h / h);

        for (x = 0; x < w; ++x)
        {
            int x0 = x * logo_w / w, x1 = SDL_max(x0 + 1, (x + 1) * logo_w / w);
            double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
            unsigned char *to = out + (y * w + x) * 4;

            for (j = y0; j < y1; ++j)
            {
                for (i = x0; i < x1; ++i)
                {
                    const unsigned char *from = logo + (j * logo_w + i) * 4;

                    r += from[0] * from[3];
                    g += from[1] * from[3];
                    b += from[2] * from[3];
                    a += from[3];
                }
            }

            to[0] = a > 0.0 ? (unsigned char) (r / a + 0.5) : 0;
            to[1] = a > 0.0 ? (unsigned char) (g / a + 0.5) : 0;
            to[2] = a > 0.0 ? (unsigned char) (b / a + 0.5) : 0;
            to[3] = (unsigned char) (a / ((x1 - x0) * (y1 - y0)) + 0.5);
        }
    }

    return out;
}

// The logo's texture at w by h: shrunk to it once (again when the window
// changes size); larger than the file, the file, scaled smoothly.
static void SizeLogo(SDL_Renderer *renderer, int w, int h)
{
    unsigned char *pixels;
    int tw = SDL_min(w, logo_w), th = w < logo_w ? h : logo_h;

    if (logo_texture != NULL && logo_texture_w == tw && logo_texture_h == th)
    {
        return;
    }

    if (logo_texture != NULL)
    {
        SDL_DestroyTexture(logo_texture);
    }

    pixels = tw < logo_w ? Shrink(tw, th) : logo;
    logo_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                     tw, th);

    if (logo_texture != NULL)
    {
        SDL_UpdateTexture(logo_texture, NULL, pixels, tw * 4);
        SDL_SetTextureBlendMode(logo_texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(logo_texture, SDL_ScaleModeLinear);
    }

    if (pixels != logo)
    {
        free(pixels);
    }

    logo_texture_w = tw;
    logo_texture_h = th;
}

// A line's width in the font's pixels.
static int TextWidth(const char *text)
{
    int width = 0;

    for (; *text != '\0'; ++text)
    {
        int c = *text - FONT_FIRST;

        width += c >= 0 && c < FONT_COUNT && glyphs[c].w > 0 ? glyphs[c].w : FONT_SPACE;
    }

    return width;
}

// The whole multiple of the font's pixels a line is drawn at (step: the
// picture's height for each), and the height of a line so drawn, its
// outline included.
static int TextScale(const SDL_Rect *picture, int step)
{
    return SDL_max(1, picture->h / step);
}

static int TextHeight(const SDL_Rect *picture, int step)
{
    int scale = TextScale(picture, step);

    return font_h * scale + 2 * SDL_max(1, scale / 2);
}

// A line centred on the picture, its top at top, at a whole multiple of the
// font's pixels (TextScale; less if it would not fit): outlined in black
// (eight copies round it), then in its colour on top.
static void DrawText(SDL_Renderer *renderer, const char *text, const SDL_Rect *picture,
                     int top, Uint8 alpha, int step, const Uint8 *colour)
{
    int scale = TextScale(picture, step);
    int width, outline, pass, x0, x;

    while (scale > 1 && TextWidth(text) * scale > picture->w * LINE_FIT)
    {
        --scale;
    }

    width = TextWidth(text) * scale;
    outline = SDL_max(1, scale / 2);
    x0 = picture->x + (picture->w - width) / 2;
    top += outline;
    SDL_SetTextureAlphaMod(font_texture, alpha);

    // Passes 0 to 8 the ring round a 3 by 3 grid but its middle, 9 the
    // colour.
    for (pass = 0; pass < 10; ++pass)
    {
        int dx = pass == 9 ? 0 : (pass % 3 - 1) * outline;
        int dy = pass == 9 ? 0 : (pass / 3 - 1) * outline;
        const char *at;

        if (pass == 4)
        {
            continue;
        }

        if (pass == 9)
        {
            SDL_SetTextureColorMod(font_texture, colour[0], colour[1], colour[2]);
        }
        else
        {
            SDL_SetTextureColorMod(font_texture, 0, 0, 0);
        }

        for (at = text, x = x0; *at != '\0'; ++at)
        {
            int c = *at - FONT_FIRST;
            const glyph_t *glyph;
            SDL_Rect from, to;

            if (c < 0 || c >= FONT_COUNT || glyphs[c].w == 0)
            {
                x += FONT_SPACE * scale;
                continue;
            }

            glyph = &glyphs[c];
            from.x = glyph->x;
            from.y = 0;
            from.w = glyph->w;
            from.h = glyph->h;
            to.x = x - glyph->left * scale + dx;
            to.y = top - glyph->top * scale + dy;
            to.w = glyph->w * scale;
            to.h = glyph->h * scale;
            SDL_RenderCopy(renderer, font_texture, &from, &to);
            x += glyph->w * scale;
        }
    }
}

// A slot's line, the one before it fading out under it.
static void DrawSlot(SDL_Renderer *renderer, const slot_t *slot, const SDL_Rect *picture,
                     int top, int step, const Uint8 *colour, Uint32 now)
{
    Uint32 age = now - slot->shown_since;

    if (slot->fading[0] != '\0' && age < FADE_MS)
    {
        DrawText(renderer, slot->fading, picture, top, (Uint8) (255 * (FADE_MS - age) / FADE_MS),
                 step, colour);
    }

    if (slot->shown[0] != '\0')
    {
        DrawText(renderer, slot->shown, picture, top,
                 (Uint8) (age < FADE_MS ? 255 * age / FADE_MS : 255), step, colour);
    }
}

void K_Overlay_Draw(SDL_Renderer *renderer)
{
    static const Uint8 line_colour[3] = { LINE_R, LINE_G, LINE_B };
    static const Uint8 sub_colour[3] = { SUB_R, SUB_G, SUB_B };
    Uint32 now = SDL_GetTicks();
    SDL_Rect view, picture;
    float scale_x, scale_y;
    int logical_w, logical_h, top;

    UpdateLines(now);
    MakeTextures(renderer);

    // The game's picture in the window's pixels (SDL letterboxes the
    // logical size into the window), then drawn in those pixels.
    SDL_RenderGetLogicalSize(renderer, &logical_w, &logical_h);
    SDL_RenderGetViewport(renderer, &view);
    SDL_RenderGetScale(renderer, &scale_x, &scale_y);
    picture.x = (int) lround(view.x * scale_x);
    picture.y = (int) lround(view.y * scale_y);
    picture.w = (int) lround(view.w * scale_x);
    picture.h = (int) lround(view.h * scale_y);

    if (picture.w <= 0 || picture.h <= 0)
    {
        return;
    }

    SDL_RenderSetLogicalSize(renderer, 0, 0);
    top = picture.y + (int) lround(picture.h * LOGO_GAP);

    // Not over the intermission's tally and map (the user, 2026-11-28), its
    // place kept, the lines where they always are; over the finale's text
    // and pictures still.
    if (logo != NULL)
    {
        int w = (int) lround(picture.w * LOGO_SHARE);
        int h = (int) lround((double) w * logo_h / logo_w);
        SDL_Rect to;

        SizeLogo(renderer, w, h);
        to.x = picture.x + (picture.w - w) / 2;
        to.y = top;
        to.w = w;
        to.h = h;

        if (logo_texture != NULL && gamestate != GS_INTERMISSION)
        {
            SDL_RenderCopy(renderer, logo_texture, NULL, &to);
        }

        top += h + (int) lround(picture.h * LINE_GAP);
    }

    // The subgoal's line in its place under the goal's, whether or not that
    // shows or fits at its full size.
    if (font_texture != NULL)
    {
        DrawSlot(renderer, &goal_slot, &picture, top, LINE_STEP, line_colour, now);
        top += TextHeight(&picture, LINE_STEP) + (int) lround(picture.h * SUB_GAP);
        DrawSlot(renderer, &sub_slot, &picture, top, SUB_STEP, sub_colour, now);
    }

    if (logical_w > 0 && logical_h > 0)
    {
        SDL_RenderSetLogicalSize(renderer, logical_w, logical_h);
    }
}
