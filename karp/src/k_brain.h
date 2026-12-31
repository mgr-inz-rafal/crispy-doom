//
// DESCRIPTION:
//	Karp priority system.
//
//	Plain C types only: the console (C++) includes this header.
//

#ifndef __K_BRAIN__
#define __K_BRAIN__

#ifdef __cplusplus
extern "C" {
#endif

// Which exit the bot takes (-karpexit): the nearest it can get to, secret or
// not; one kind or the other, drawn for each level; the secret one; the
// normal one. One wanted that stays out of reach gives way to any.
typedef enum
{
    K_EXIT_DEFAULT,
    K_EXIT_RANDOM,
    K_EXIT_SECRET,
    K_EXIT_NORMAL,
} k_exitchoice_t;

void K_Brain_SetExitChoice(k_exitchoice_t choice);

// -karpattitude explorer: places off the way gone to as items are - the
// areas not visited yet, the secrets not found yet - and no level ended on
// the way to something else.
void K_Brain_SetExplorer(int on);

// Back to IDLE, with GO TO EXIT on the list under -autoplay; called on
// every level load.
void K_Brain_Reset(void);

// The level just ended through an exit (secret or not).
void K_Brain_LevelCompleted(int secret);

// A click on the console's map: go to (x, y). Clicks that are not on any
// floor are ignored, with a log line.
void K_Brain_RequestGoto(double x, double y);

// Once per game tic while the bot drives.
void K_Brain_Tick(void);

// One line describing what the bot is doing now, for the console's status
// line.
const char *K_Brain_Status(void);

// What the bot is about, coarsely, as a person watching would put it (the
// overlay, k_overlay.h), in two levels (the user, 2026-11-28): the goal -
// what it is after, steady: a key, the exit, the sweep before it, a boss, a
// fall back - with an explorer's place gone to on the way to it; and on top
// of that the subgoal, quicker: an item fetched, a switch or barrels while
// worked.
typedef enum
{
    K_ACT_NONE,             // nothing
    K_ACT_EXIT,             // detail: 1 the secret exit, 0 the normal one, -1
                            // whichever
    K_ACT_LOOT,             // the sweep before the exit, while it fetches
                            // something (an item or a place on top of the
                            // exit; else K_ACT_EXIT)
    K_ACT_KEY,              // detail: the key (k_key_t)
    K_ACT_TRIGGER,          // a line that opens the way: detail k_opens_t,
                            // flag k_worked_t
    K_ACT_ITEM,             // detail: its k_itemkind_t; name: the item's
    K_ACT_ESCAPE,           // an item run for out of a fight (k_items.h:
                            // escape): detail and name as K_ACT_ITEM
    K_ACT_BARREL,           // barrels shot out of the way
    K_ACT_BOSS,             // every monster of a kind dead: detail the kind
                            // (mobjtype_t), name its name, flag 1 if chased
                            // while invulnerable
    K_ACT_TELEFRAG,         // detail and name: the kind landed on
    K_ACT_FALLBACK,         // falling back out of a fight going badly, or
                            // resting where it fell back to
    K_ACT_IDLE,             // the level ends with a boss's death, and it is
                            // dying (k_specials.h: K_Specials_BossEnding)
    K_ACT_CRUSH,            // monsters crushed with a crusher the player sets
                            // going: detail how many, name the costliest
                            // kind's, flag 1 once going, waited out
} k_actkind_t;

// An explorer's place gone to on the way to the goal.
typedef enum
{
    K_EXPLORING_NONE,
    K_EXPLORING_AREA,       // an area to visit (not one a small detour off
                            // the way: k_brain.c SHOWN_DETOUR)
    K_EXPLORING_SECRET,     // a secret to find
} k_exploring_t;

// What the goal on top stands waiting for, with no route (the user,
// 2026-11-28: E3M6's secret exit waited for 30 s, with nothing saying so -
// a line for every wait the brain decides on).
typedef enum
{
    K_WAITING_NONE,
    K_WAITING_WAY,          // no way there for now, planned again every few
                            // seconds (the exit wanted; a loop broken off
                            // with nowhere to wander to)
    K_WAITING_MOVING,       // no way yet, but sectors move that may open one
    K_WAITING_REST,         // fallen back, hurt: resting where it fell back
                            // to, fighting what comes
} k_waiting_t;

// K_ACT_TRIGGER: what the line does for the way, by its special at level
// load.
typedef enum
{
    K_OPENS_WAY,            // anything else: a ceiling, a crusher
    K_OPENS_DOOR,
    K_OPENS_LIFT,           // down, and back up after a while
    K_OPENS_FLOOR_UP,       // a floor, a bridge, stairs
    K_OPENS_FLOOR_DOWN,     // a floor that stays down
    K_OPENS_WAY_BACK,       // the way back from where a teleporter brought
                            // the player
} k_opens_t;

// K_ACT_TRIGGER: how the line is worked.
typedef enum
{
    K_WORKED_WALK,          // walked over, or a door's own line used
    K_WORKED_PRESS,         // a switch pressed
    K_WORKED_SHOOT,         // a gun switch shot
} k_worked_t;

typedef struct
{
    // The goal: the highest on the list of a key, the exit (the sweep while
    // it fetches), a boss, a crusher set going, or a fall back - an item, a place, a switch or
    // barrels in its way, a walk somewhere that is no fall back (a way out of
    // a loop, a click) and a telefrag are under it. With none of those on the
    // list, a switch or barrels alone are the goal; a level ending with a
    // boss's death, while it dies, K_ACT_IDLE.
    k_actkind_t kind;
    int detail;
    int flag;
    const char *name;       // or NULL
    k_exploring_t exploring;    // a place gone to on the way to it

    // The subgoal on top of the goal: K_ACT_ITEM or K_ACT_ESCAPE, an item
    // fetched (detail and name as for the goal); K_ACT_TRIGGER, a switch
    // pressed or shot, or a line's sector moving after it was worked (walked
    // to, it is not shown - the user: the bot ran on through corridors,
    // opening doors, under a line about a line 4400 units off); K_ACT_BARREL,
    // shot at from its spot; K_ACT_TELEFRAG; else K_ACT_NONE. The highest of
    // them on the list.
    k_actkind_t sub;
    int sub_detail;
    int sub_flag;
    const char *sub_name;   // or NULL

    // The goal on top of the list standing, waiting.
    k_waiting_t waiting;
} k_activity_t;

void K_Brain_Activity(k_activity_t *activity);

// How long GO TO EXIT has stood with no way and nothing else to do, in
// tics - every goal failed or waiting (k_demo.c: trapped for good); 0 while
// anything has a way.
int K_Brain_IdleTics(void);

// How long the player has gone about with nothing gained - no kill, no item,
// no new area, no sector moved to where it had not been - in tics, out of
// fights and waits (k_demo.c: a loop nothing gets it out of).
int K_Brain_FruitlessTics(void);

// The goal stack, for the console: index 0 is the top, the one worked on.
int K_Brain_GoalCount(void);
void K_Brain_GoalText(int index, char *buf, int buf_len);

// Goals that failed this level, oldest first, and when each may go on the
// stack again.
int K_Brain_FailedCount(void);
const char *K_Brain_FailedText(int index);

#ifdef __cplusplus
}
#endif

#endif
