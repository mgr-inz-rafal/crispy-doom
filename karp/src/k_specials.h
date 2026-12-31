//
// DESCRIPTION:
//	Karp's knowledge of what lines and things do: exit lines, lines that
//	move other sectors (switches and walk-over lines), keys, the floor that
//	ends E1M8, and the bosses whose death moves sectors or ends the level.
//
//	Plain C types only.
//

#ifndef __K_SPECIALS__
#define __K_SPECIALS__

#include "k_map.h"

#ifdef __cplusplus
extern "C" {
#endif

struct mobj_s;

typedef enum
{
    K_KEY_BLUE,
    K_KEY_YELLOW,
    K_KEY_RED,
    K_NUM_KEYS
} k_key_t;

// How a line is set off.
typedef enum
{
    K_TRIGGER_NONE,
    K_TRIGGER_USE,          // a switch: press use on its front side
    K_TRIGGER_CROSS,        // a walk-over line: cross it
    K_TRIGGER_SHOOT,        // a gun switch: hit it with a hitscan attack
} k_trigger_t;

// Which way a mover line moves the sectors it targets (flags).
typedef enum
{
    K_MOVE_FLOOR_UP = 1,
    K_MOVE_FLOOR_DOWN = 2,
    K_MOVE_CEILING_UP = 4,
    K_MOVE_DOOR = 8,        // a manual door: its own line opens it
} k_move_t;

// A key lying in the level.
typedef struct
{
    k_vec2_t at;
    int skull;              // a skull key rather than a keycard
} k_keything_t;

// A boss of the map (A_BossDeath): when the last monster of its kind dies,
// the sectors with the tag move one of the ways in moves (k_move_t); with
// tag 0, the level ends.
typedef struct
{
    int type;               // mobjtype_t
    int tag;
    int moves;
} k_boss_t;

// Called on every level load, after the map.
void K_Specials_Build(void);

// Whether (x, y) lies within 128 of a walk-over exit line (k_specials.c:
// EXIT_CLEAR) - no spot to go to: gone to, the player may run on over it.
int K_Specials_ByExitLine(double x, double y);

// Whether (x, y) lies in a sector whose ceiling a crusher line works
// (K_Specials_CrusherStart), running or not - no spot to go to: one may be
// a pit with no way out but under the crusher (the user's E3M4: the
// chaingun's pit, 56 below the floor round it, the crusher set going on the
// way in, the floor raised only by a switch outside; crushed).
int K_Specials_UnderCrusher(double x, double y);

// The live monsters a crusher line's crusher would crush, shut in where they
// stand: with no way out for a monster of their height (no step nor drop
// over 24 for one that walks, no line that blocks monsters crossed, no
// teleporter) but to a few map cells, a quarter or more of their floor in
// the sectors with the line's tag. With player, none of those cells the
// player's: a crusher to set going is for monsters that cannot come at the
// player; one already gone for keeps them while the player passes among
// them (MUJDOOM MAP03: the way to line 398 from the hall's east end runs
// through the Cyberdemon's pen - the player crosses what blocks monsters).
// Returns how many; cost gets what fighting them would take in health
// (K_Combat_KindCost), kind the costliest one's (mobjtype_t, -1 for none);
// at and eye, if not NULL, where each stands and the height its eyes are
// at, up to max.
int K_Specials_CrushTargets(int line, int player, double *cost, int *kind, k_vec2_t *at,
                            double *eye, int max);

// Whether the monster is one of those (K_Specials_CrushTargets, the player
// not counted).
int K_Specials_Crushes(int line, const struct mobj_s *mo);

// Exit lines (11 and 51 are pressed, 52 and 124 crossed); K_TRIGGER_NONE
// for any other special.
k_trigger_t K_Specials_ExitTrigger(int special, int *secret);

// Lines that move the sectors with their tag in a way that can open a way:
// doors that open, floors, lifts, stairs, ceilings that rise, crushers (one
// stopped low, set going again); and manual doors, which open the sector
// behind them, whatever the tag. K_TRIGGER_NONE for anything else (doors
// that close, crushers stopped, lights, teleporters).
k_trigger_t K_Specials_MoverTrigger(int special);

// Doors opened by using their own line from the front (EV_VerticalDoor);
// the door is the line's back sector.
int K_Specials_ManualDoor(int special);

// Doors that close again by themselves once open (open, wait, close),
// manual or opened from elsewhere.
int K_Specials_DoorCloses(int special);

// How a mover line moves the sectors it targets, as k_move_t flags (a lift
// goes down, and back up only to where it was; a perpetual one also up to
// the highest neighbouring floor); 0 for any other special.
int K_Specials_MoverMoves(int special);

// Lifts: down, then back up after a while (EV_DoPlat downWaitUpStay, and
// the perpetual ones).
int K_Specials_Lift(int special);

// A line's live special: one-shot lines lose theirs once used.
int K_Specials_LineSpecial(int line);

// Walk-over lines of any kind (W1, WR, teleporters and exits too): crossing
// one sets something off.
int K_Specials_WalkOver(int special);

// Whether the player crossing a walk-over line with this special, from its
// back side (back) or its front, leaves nothing changed for good: the
// lights; a teleporter for monsters only, or one crossed from behind
// (EV_Teleport works from the front only); a lift that lowers and rises
// again, a door that opens and shuts again, the line left to work again
// (WR). Not a one-shot (W1) lift or door: crossed, the line would be used up.
int K_Specials_CrossHarmless(int special, int back);

// Whether crossing a walk-over line shuts a sector with its tag: a door that
// closes, a ceiling that comes down to 8 over the floor, a floor that goes up
// to 8 under the ceiling. Not a door the player opens by hand (one of its
// lines is a manual door, with no key it lacks): it walks up and opens it.
// With sector -1, whether it shuts any.
int K_Specials_LineShuts(int line, int sector);

// Walk-over lines that set a crusher going (EV_DoCeiling: crushAndRaise,
// fastCrushAndRaise, silentCrushAndRaise); fast tells which.
int K_Specials_CrusherStart(int special, int *fast);

// Any line that sets a crusher going: those walk-over lines, and switch 49
// (S1 crushAndRaise).
int K_Specials_Crusher(int special);

// Where a mover line sends a sector it moves, worked out from the heights
// now: the floor and ceiling once it gets there (a door open, a floor at its
// destination, a step of stairs). False for a mover that does not stay
// (lifts) or one not worked out (donuts, raising to a texture's height).
int K_Specials_MoverTarget(int line, int sector, double *floor, double *ceiling);

// How a mover line moves one sector it targets now, as k_move_t flags: its
// special's way (K_Specials_MoverMoves), but a floor sent past its target
// the other way goes there at once (T_MovePlane), so the way the target lies
// from the floor now is the way it moves (E4M7: walk-over lines 505 and 612
// "raise" block 92 to the lowest ceiling round it, 72, and drop it from 192).
int K_Specials_LineMoves(int line, int sector);

// The lines that move a sector (by its tag, or as a manual door's line),
// from the specials at level load.
int K_Specials_TriggerCount(int sector);
int K_Specials_TriggerLine(int sector, int index);

// The key a line special needs (a manual door, or a switch that opens a
// door elsewhere), or -1.
int K_Specials_LockKey(int special);

const char *K_Specials_KeyName(k_key_t key);

// The player holds the keycard or the skull key of that colour.
int K_Specials_HasKey(k_key_t key);

// Keys of a colour lying in the level, cards and skulls; up to max.
// Returns how many there are.
int K_Specials_FindKeys(k_key_t key, k_keything_t *keys, int max);

// Whether the sector's floor ends the level once it has taken the player's
// health down to 10 (special 11, E1M8's: 20 damage a second, god mode
// off). The player then often dies, and the level ends all the same.
int K_Specials_ExitSector(int sector);

// Whether the sector is a secret not found yet (special 9: the engine counts
// it and clears the special once the player stands on its floor).
int K_Specials_SecretSector(int sector);

// The map's bosses, as A_BossDeath has them (Ultimate Doom's rules: each
// episode's own boss on its map 8, and E4M6; Doom II MAP07), the Commander
// Keens (Doom II MAP32) and MAP30's boss brain (k_icon.h), up to max.
// Returns how many.
int K_Specials_Bosses(k_boss_t *bosses, int max);

// Whether the level is ending with a boss's death: every one of a kind whose
// death ends it (E2M8's cyberdemons, E3M8's spider masterminds) dead, or
// Doom II MAP30's boss brain (the Icon of Sin) - their death throes run on
// a few seconds first. Not E1M8, E4M6, E4M8 nor MAP07: theirs open the way.
int K_Specials_BossEnding(void);

// Live monsters of a kind (a mobjtype_t), up to max of them by place (at
// may be NULL). Returns how many there are.
int K_Specials_FindMonsters(int type, k_vec2_t *at, int max);

// The cage a sector is in, or -1: a few sectors, not the player's, with no
// way out for a monster but through a sector shut now - a monster closet
// behind a wall that lowers, or a door only a line opens; or a room behind
// lines that block monsters (k_specials.c: CAGE_*). Live; the number is no
// more than a name for the cage, good for the tic.
int K_Specials_Cage(int sector);

// The cages a line opens, worked now (a switch, a walk-over line; not a
// manual door, the player's own way in): those on the edge of a sector it
// moves that is shut now and would no longer be. Up to max; returns how
// many. None for a line used up.
int K_Specials_LineCages(int line, int *cages, int max);

#ifdef __cplusplus
}
#endif

#endif
