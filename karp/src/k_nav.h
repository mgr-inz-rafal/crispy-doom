//
// DESCRIPTION:
//	Karp navigation: plans the route to the current goal and follows it.
//
//	Plain C types only: the console (C++) includes this header.
//

#ifndef __K_NAV__
#define __K_NAV__

#include "k_path.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    K_NAV_IDLE,             // no goal
    K_NAV_DRIVING,          // following the route to the goal
    K_NAV_ARRIVED,          // reached the goal; reported once, then IDLE
    K_NAV_FAILED,           // no route, or stuck; the route stays to show why
} k_navstate_t;

// What the bot is doing at a door or lift on the route, or at a switch it
// was sent to.
typedef enum
{
    K_ACTION_NONE,
    K_ACTION_DOOR,          // opening a door
    K_ACTION_LIFT,          // calling a lift down
    K_ACTION_RIDE,          // on a lift, waiting for it to rise
    K_ACTION_USE,           // pressing the switch at the goal
    K_ACTION_SHOOT,         // shooting the gun switch at the goal
    K_ACTION_CRUSHER,       // in front of a crusher, waiting to run under it
} k_navaction_t;

// What to do at the goal.
typedef enum
{
    K_GOAL_POINT,           // just get there
    K_GOAL_USE_LINE,        // press use on a line (a switch)
    K_GOAL_CROSS_LINE,      // walk across a line (a walk-over trigger)
    K_GOAL_SHOOT_LINE,      // shoot a line (a gun switch), with a hitscan
                            // weapon
} k_goalkind_t;

// Controller settings, adjustable in the console's Bot tab.
typedef struct
{
    double max_speed;       // map units per tic; 16.7 is running speed
    double braking;         // deceleration assumed when slowing down for
                            // corners and the goal, units per tic per tic
    double advance_radius;  // a waypoint on the way counts as reached this
                            // close
    double max_turn;        // degrees per tic
    double look_ahead;      // walking the route, the player looks at the
                            // point this far on along it, strafing where
                            // it bends; 0: it faces the way it steers
} k_navtuning_t;

typedef struct
{
    k_navstate_t state;
    k_goalkind_t goal_kind;
    int goal_line;          // the line to work at the goal, -1 if none
    int target;             // index into the route's points: the waypoint
                            // being driven to
    int route_cell;         // index into the route's cells: the last one
                            // the player was in
    double remaining;       // distance left along the route
    double speed;           // units per tic
    int tics;               // since the goal was set
    int replans;            // since the goal was set
    int stuck;              // times stuck in a row
    double prediction_error;    // average distance between where the
                                // controller expected the player after a
                                // tic and where it was, over ~1 second
    k_navaction_t action;
    int action_line;        // the line it uses, -1 if none
    int crusher_blocked;    // waiting at a crusher for something in the way
                            // of the run under it to go, or backing out
                            // from under one for that
    char action_text[96];   // e.g. "door at line 151: waiting"
    char problem[200];      // K_NAV_FAILED: why
    int blocked;            // K_NAV_FAILED: the way shut on the way, e.g. a
                            // door closed; a route is there, but blocked
} k_navstatus_t;

// The bot's input for one tic, in ticcmd units.
typedef struct
{
    int forward;
    int side;
    int turn;               // angleturn: 65536 is a full circle
    int use;                // press use (BT_USE)
    int attack;             // fire (BT_ATTACK)
    int change;             // switch to `weapon` (BT_CHANGE)
    int weapon;             // a weapon slot, as the number keys pick it
} k_command_t;

// Drops the goal and its route; called on every level load.
void K_Nav_Reset(void);

// Plans a route from the player to (x, y) and logs the outcome. Returns
// non-zero if one was found; K_Nav_GetPath has the route, or why there is
// none, either way.
int K_Nav_SetGoal(double x, double y);

// Where to stand to work a line: in front of a switch or gun switch (its
// front side, where use works), or just past a line to walk across, on the
// side away from the player - or the side shut, a door or pillar - in the
// sector there. Returns 0 if there is no floor there.
int K_Nav_LineGoalPoint(int line, k_goalkind_t kind, double *x, double *y);

// A gun switch is also shot from further off: straight out in front of its
// middle, the nearest spot from 64 to 384 off, out of the sector in front
// of it (where K_Nav_LineGoalPoint stands), where the player stands clear
// and a level shot from its gun finds the line - over a step into an
// alcove the player cannot climb (E3M2: gun switches at the back of
// alcoves 32 up, the spot in front of each in the alcove). Returns 0 if
// none, or with no gun to shoot it with but the fist.
int K_Nav_ShotSpot(int line, double *x, double *y);

// Like K_Nav_SetGoal, to a spot to work the line from (K_Nav_LineGoalPoint,
// K_Nav_ShotSpot); on arrival a switch is pressed, or a gun switch shot.
// Walking across needs nothing more: the route takes the player over the
// line.
int K_Nav_SetLineGoal(int line, k_goalkind_t kind, double x, double y);

// The route K_Nav_SetLineGoal would take from start in cell to `at`, for a
// goal of that kind: to the point past a walk-over line, or, where the way
// there goes round it, up to the point before it first (*before, and
// non-zero returned). So planned, a line that cannot be got to is not taken
// for one that can (Doom II MAP09: a drop beside line 164 leads to its far
// side, 48 below; the near side was out of reach, "2 of 2 reachable", and the
// goal failed as it was set off for, 51 times).
int K_Nav_FindWay(k_path_t *way, k_vec2_t start, int cell, k_vec2_t at, k_goalkind_t kind,
                  int line, k_vec2_t *before);

// Drops the goal: the player stands still (e.g. while a door it opened
// with a switch rises).
void K_Nav_Clear(void);

// The route to the current goal, or NULL when there is no goal.
const k_path_t *K_Nav_GetPath(void);

// Whether the route's leg from point `leg` to the next is taken carefully,
// near an edge the player could fall over: into a careful waypoint (a
// slower corner, braked for early) or out of it (drift cancelled before
// speeding up). Marked when the route is planned.
int K_Nav_CarefulLeg(int leg);

const k_navstatus_t *K_Nav_GetStatus(void);

k_navtuning_t *K_Nav_Tuning(void);

// Once per game tic while the bot drives: follows the player along the
// route, replans when it leaves the route or gets stuck, and notices
// arrival.
k_navstate_t K_Nav_Tick(void);

// The player as it will be when game tic `tic` starts: now, with the
// commands already sent for the tics before it replayed (walls ignored).
// cell is left -1. Returns 0 when there is no player.
int K_Nav_Predict(int tic, k_pose_t *pose);

// Once a tic, after it ran: where the player would be at the end of each of
// the next `tics` tics (walls ignored), at[0] the first, steered for the
// velocity (vx, vy) as K_Nav_BuildMoveCommand steers, facing face if not
// NULL - after the commands already sent, replayed. Returns how many
// points it gave: 0 when there is no player.
int K_Nav_Simulate(double vx, double vy, const double *face, int tics, k_vec2_t *at);

// The bot's input for the command that will run as game tic `tic`. aim, if
// not NULL, is the way combat wants the player to face (radians): taken
// wherever nav does not need the facing itself - not while running a jump,
// nor at a switch, door or lift it is working; while it stands still, the
// player turns to it all the same.
void K_Nav_BuildCommand(int tic, const double *aim, k_command_t *command);

// Fights (k_combat.h, battle mode): whether nav can leave its route now -
// not while working a door, lift or switch past walking up to it (but for
// a door pressed already, or shut on a timer, or a crusher waited for),
// nor while running a jump or under a crusher.
int K_Nav_CanPause(void);

// The command for tic: move at (vx, vy), units a tic, and face aim, kept off
// nothing - no wall, no ledge.
void K_Nav_BuildPlainCommand(int tic, double vx, double vy, const double *aim,
                             k_command_t *command);

// Waiting at a door, lift or switch, walked up to it (not running a jump):
// pausing there gives the action up, to be begun again when resumed.
int K_Nav_Waiting(void);

// Running up for a jump, in the air, or stepping onto a floor that sinks: a
// route given up now ends beside the landing, or over the gap.
int K_Nav_Jumping(void);

// Stuck at the same spot again, trying each way in turn or going to a spot
// nearby first (the stuck ladder's wiggle and escape).
int K_Nav_Unsticking(void);

// While paused, nav follows no route and notices nothing (stuck, arrival);
// the goal stays. Resumed, it plans the route again from where the player
// is: a fight can take it well off the route.
void K_Nav_Pause(int pause);

// Walking the route no faster than `speed` (map units per tic), 0 for no
// cap: k_combat.c's wary walk. Jumps, crushers and getting unstuck go on at
// their own speed.
void K_Nav_Creep(double speed);

// The command while paused: the velocity combat wants (map units per tic),
// sliding along walls and round solid things, facing aim if not NULL.
void K_Nav_BuildMoveCommand(int tic, double vx, double vy, const double *aim,
                            k_command_t *command);

#ifdef __cplusplus
}
#endif

#endif
