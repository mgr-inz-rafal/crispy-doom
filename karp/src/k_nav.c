//
// DESCRIPTION:
//	Karp navigation: follows the route to the goal.
//
//	Think, once per game tic (K_Nav_Tick): which route cell the player is
//	in and which waypoint to drive to next, doors and lifts on the way,
//	arrival, and replanning when the player leaves the route or gets
//	stuck.
//
//	Act, once per command (K_Nav_BuildCommand): a command is built a tic
//	or two before it runs, so the controller first predicts where the
//	player will be by then, replaying the commands still waiting to run.
//	It then picks the velocity it wants (full speed, slowing down for
//	corners, doors and the goal) and thrusts the difference between that
//	and the current momentum, split into forward and strafe. Movement
//	therefore does not depend on which way the player faces, and pushing
//	against the momentum brakes.
//
//	The view: that thrust is worked out facing a heading, which turns
//	toward the velocity wanted as the facing itself once did; walking the
//	route, the player looks down it instead, and forward and strafe are
//	split from the view so that they give the very same thrust (LOOK_*).
//
//	Doors and lifts: at a crossing that needs one, the player stops at a
//	spot in front of the line, turns to face it and presses use - only
//	when the engine's use trace (64 units straight ahead) would hit it,
//	and never on a door already opening, since that closes it. Then it
//	waits for as long as the door or lift keeps moving. A door shut on a
//	timer is not pressed, but waited for until it opens. A lift that comes
//	down is boarded like any open floor; on it, the crossing off it waits
//	for the ride up.
//
//	Gun switches are worked the same way, but shot: with a hitscan weapon,
//	brought up first if need be, and only once it is ready to fire.
//
//	Crushers that run for good: the player stops K_CRUSHER_BACK short of
//	one (between two close ones, in the middle of the gap), facing it, and
//	runs under it once its ceiling will stay up from when the player's box
//	gets under it to when it is out, timed from where it stands and how
//	fast it goes (K_Graph_CrusherClear, K_Graph_RunTics); at speed, it goes
//	on without stopping if the timing works already. Only with nothing in
//	the run's way: a monster there is waited out at the spot, and one come
//	into it during the run is backed out from, to the spot. Nothing pauses
//	the route under one.
//
//	Teleporters: the player runs across the line, and the route goes on
//	from the destination. No slowing down: a teleport stops the player
//	anyway, and freezes it for a moment, which the prediction knows.
//
//	Jumps (k_jump.h): from the run-up's start the player runs straight at
//	full speed along the line to the touchdown, held on the line while on
//	the ground; in the air nothing steers. The cells it crosses on the way
//	are off the route; down in the gap, it missed, and replans.
//

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "SDL.h"

#include "d_loop.h"
#include "doomdef.h"
#include "doomstat.h"
#include "m_misc.h"
#include "r_state.h"

#include "k_combat.h"
#include "k_items.h"
#include "k_jump.h"
#include "k_log.h"
#include "k_nav.h"
#include "k_salt.h"
#include "k_sight.h"
#include "k_specials.h"

#define K_PI 3.14159265358979323846

// Player physics (p_user.c, p_mobj.c): a move of 1 thrusts 2048/65536
// map units per tic; friction applies on the ground.
#define THRUST_SCALE (2048.0 / 65536.0)
#define FRICTION (0xe800 / 65536.0)
#define STOPSPEED (0x1000 / 65536.0)
#define MAXMOVE 30.0

// The largest moves a running human makes; crispy reports faster forward
// moves as turbo.
#define MAX_FORWARD 50
#define MAX_SIDE 40

#define ANGLETURN_PER_RADIAN (65536.0 / (2.0 * K_PI))

#define ARRIVE_RADIUS 16.0
#define ARRIVE_SPEED 1.0

// Stuck: moved less than STUCK_DISTANCE in STUCK_TICS tics. After
// MAX_STUCK replans in a row the goal fails; the count starts over once
// the player gets UNSTUCK_DISTANCE further along the way than where it
// last got stuck. Not just away from there: stepping aside goes up to 72
// units, and the count started over at every step (E2M9: two minutes
// pushing against a shut door at "1/3", the goal never failing).
#define STUCK_TICS 35
#define STUCK_DISTANCE 8.0
#define MAX_STUCK 3
#define UNSTUCK_DISTANCE 64.0

// Stuck, the player first steps aside or back for UNSTICK_TICS at
// UNSTICK_SPEED, a way clear for UNSTICK_LOOK, chosen by a hash of the time
// (Karp may not draw the game's random numbers): steering round a
// solid thing can cancel out with sliding along a wall beside it, and the
// route stays good while the player stands still (Doom II MAP02: a barrel
// close to a wall held the bot 8 s, until its goals gave up). Half aside too
// (45 degrees off the way): in a passage less than three players wide
// (STAND_CLEARANCE off both walls is a strip of 14 in one 48 wide) a step
// square to the way or back runs into a wall, and the box's corner held on
// a wall's end - the engine slides a square, the steering a disc - leaves
// along the wall (E4M1: by the blue key, the corner of the corridor to its
// alcove taken from the strip before it, 48 wide; stuck there for minutes,
// "stepping aside" never once, every goal planned the same way again).
#define UNSTICK_TICS 12
#define UNSTICK_SPEED 6.0
#define UNSTICK_LOOK 32.0

// Stuck at the same spot again - within STUCK_SPOT of where it last got
// stuck, within STUCK_MEMORY, on the way to this goal or another - the
// player does more each time (the user, E1M1: on the edge of the box the
// tall techno column stands on, its middle over the floor below, every way
// aside judged unsafe on the map - another floor, an edge, the column - so
// none was stepped; the route planned the same again and again, four goals
// failed there, and the bot stood there for good: "we need a better
// solution than a targeted fix"). In turn:
// - a step aside or back judged clear on the map (ChooseUnstick); with none
//   judged clear, at once:
// - a wiggle: each of WIGGLE_WAYS ways, in an order a hash picks, run at
//   full speed for WIGGLE_TICS and judged by what the engine does, not the
//   map, which can be wrong where the player stands (hanging over an edge, a
//   box's corner on a wall's end, a thing beside it). The first that takes
//   it WIGGLE_MOVED off is kept on WIGGLE_ON more, and the route planned
//   again from there. Ways onto a floor that hurts are tried last, if the
//   player is not on one already (the user: "if nukage is the only way out,
//   accept some floor damage"); at health CRITICAL (below CRITICAL_HEALTH,
//   as k_condition.c has it) only once it has been stuck there WET_WAIT (a
//   door, a lift or a monster may change things).
//   None taking it off:
// - a spot ESCAPE_NEAR to ESCAPE_FAR off is gone to first, then the route
//   planned again from there (or after ESCAPE_TICS and its way's running
//   time): the cheapest by its way, the health its floors take and the
//   monsters about it (each as HEALTH_WAY units of way), and up to
//   ESCAPE_JITTER more the hash adds, so another is picked each time. And the
//   crossing the route was making is avoided for AVOID_TICS (K_Path_Avoid).
// Then a wiggle again, and so on. The goal still fails after MAX_STUCK, so
// the brain can go for another. The stuck line logs a floor stood on that
// is not the one under the player's middle (hanging over an edge).
#define STUCK_SPOT 64.0
#define STUCK_MEMORY (60 * TICRATE)
#define WIGGLE_WAYS 8
#define WIGGLE_TICS 6
#define WIGGLE_MOVED 16.0
#define WIGGLE_ON 6
#define WET_WAIT (3 * TICRATE)
#define CRITICAL_HEALTH 25.0
#define ESCAPE_NEAR 128.0
#define ESCAPE_FAR 384.0
#define ESCAPE_RING 128.0
#define ESCAPE_WAYS 12
#define ESCAPE_TICS (4 * TICRATE)
#define ESCAPE_ARRIVE 32.0
#define ESCAPE_JITTER 96.0
#define HEALTH_WAY 100.0
#define AVOID_TICS (30 * TICRATE)

// Corners slow the player down: full speed through a straight line, down
// to this fraction of it through a right angle or sharper.
#define MIN_CORNER_SPEED 0.2

// How far along the route the speed profile looks for corners.
#define LOOKAHEAD 400.0

// Near an edge the player could fall over but not climb back (a bridge
// over a pit, a ledge), within CAREFUL_REACH of it, a waypoint where the
// route turns by more than CAREFUL_TURN degrees, or steps down, is taken
// at no more than CAREFUL_SPEED, less for a sharp corner. Turning at speed
// swings the player wide, and stepping down leaves it airborne for a few
// tics, with no friction and no control: at full speed it would still be
// turning as it left a step, and fly on straight off the edge (Doom II
// MAP17: a zig-zag bridge over a pit, 46 wide, each zig a step of 16 down
// from the last). Straight on, past an edge, there is no need to slow.
#define CAREFUL_REACH 40.0
#define CAREFUL_SPEED 6.0
#define CAREFUL_TURN 20.0
#define CAREFUL_ADVANCE 8.0

// A jump's run-up start the route turns into by more than CAREFUL_TURN is
// careful wherever it is, and stopped at: the run goes on once slower than
// JUMP_START_SPEED. A jump is found from a standing start (k_jump.c); come
// to at a corner's speed, the run kept the momentum across its way, slower
// along it, and fell short (E4M2: off the cross's south arm onto the sill
// of door 9, a run-up of 8, come to from the north at 8 units a tic - off
// the edge at 4.6, 10 units off the line, and down into the nukage). The
// corners within JUMP_APPROACH before a run-up start are careful too, near
// an edge or not: the start is by one, and a corner's swing carries on past
// a short leg into it (E4M5: a run-up of 8 off block 111 onto the window
// ledge to the exit, the leg into the start 8 long and straight on, the
// corner 59 back turning 52 degrees - taken at 10 units a tic, the player
// swung 30 units wide and off the edge, 95 times). Not the start itself for
// such a corner: a jump found from a standing start can still have next to
// no margin, landing by a tic's move (E4M9: down a corridor onto the end of
// walkway 179, from 8 short of the edge at 7.4 units a tic; stopped there,
// the bot was 0.3 further back, left at 7.2, and was 27 below the walkway
// at its end - come to at a run, it left at 9.4).
#define JUMP_START_SPEED 1.0
#define JUMP_APPROACH 96.0

// Within the advance radius of a waypoint, the target moves on to the next
// one only if the player can go straight there: its box off walls by more
// than CUT_CLEARANCE (K_Graph_Clearance) over the first CUT_LOOK units of
// the way, sampled every CUT_STEP. Otherwise the waypoint is driven up to,
// within CAREFUL_ADVANCE (E3M3: 16 units short of the portal off a stair,
// the next waypoint lay round the corner of the wall beside it; the bot
// pushed into that wall, shaking left and right, until stuck). Not the
// last CUT_CLEARANCE units before the next waypoint: a portal's, where a
// shut door or a lift up is a wall until worked (E3M3: the door at line
// 650, 8 past the waypoint before it, never reached, never opened).
#define CUT_LOOK 96.0
#define CUT_STEP 8.0
#define CUT_CLEARANCE 15.0

// A fall carries on at the speed the player left the edge at, with no
// friction in the air, for as long as it falls: about sqrt(2h) tics for h
// units. Off a careful step down, where the fall could carry the player
// off the floor the route lands on (at CAREFUL_SPEED, toward the next
// waypoint, over a cell neither further along the route nor of the sector
// it lands in, before a wall stops it), it goes no faster than drifts
// DROP_DRIFT in that time, from the waypoint until it is off the ledge (its
// box clears the edge 16 units past the waypoint). Doom II MAP29: off a
// ledge into a rising blood channel 100 deep and 476 below, left at 8 units
// a tic, the player flew 240 units, out of the channel into the blood pit
// beside it, level with it then, and had to go the long way round. In the
// open, where it lands anyway, drops are not slowed (slowing every drop
// over 48 cost the regression maps 25 s).
#define DROP_DRIFT 64.0
#define DRIFT_STEP 8.0

// Slowing down for a careful waypoint, only this fraction of the usual
// braking is counted on: the controller lags a tic or more behind, and on
// an 8-unit ledge (Doom II MAP24) the full figure got the player to a right
// angle at 7 units a tic instead of 1.
#define CAREFUL_BRAKING 0.5

// The view while walking the route (the user, 2026-11-28: on a zig-zag
// route the screen swung round at every waypoint - "keep facing in the
// general direction", strafing round corners and whatever is in the way,
// as human players do). The player looks at the point tuning.look_ahead on
// along the route (RouteLook), turning to it by LOOK_GAIN of the way a tic,
// at most LOOK_TURN degrees, and never more than LOOK_WINDOW off the
// heading - the facing the controller steers by, which turns as the facing
// itself did before (Steer). The way the player moves stays the heading's:
// it only ever faces where forward and strafe within their limits give
// LOOK_SHARE of the heading's thrust (View) - strictly all of it at 1, at
// full speed within 53 degrees of the way it runs - else at once the
// nearest facing that does, no more than LOOK_WINDOW off the heading. Within
// LOOK_NEAR of that point the view is held. Near an edge (careful), on a
// jump, under a crusher, at a door, lift or switch, and while combat aims,
// the player faces as before. Begun strict (the user's first choice), 0.8
// since the user watched it (2026-11-29).
// Strict leaves the view less free than hoped: running, the controller
// mostly drives forward and strafe both at their limits to keep on course,
// a thrust only the heading's facing (or one 77 degrees off it) gives, so
// the view is pulled back to the heading in 14-21% of the tics walked, up
// to 60 degrees at once (2026-11-28, Doom II no monsters, 28 maps: the
// view turned 3.51 degrees a tic against the old facing's 3.97, 8 degrees
// or more in a tic 2992 times against 11093; times as before). LOOK_SHARE
// 0.8 lets the view cost up to a fifth of the thrust where it must: pulled
// back in 2% of the tics, 2.68 degrees a tic, 866 fast turns, the thrust
// 1.3% short on average, 0.5% slower over those maps, no stuck more; 0.6
// was stuck at two new spots (MAP06, MAP13).
#define LOOK_NEAR 32.0
#define LOOK_GAIN 0.3
#define LOOK_TURN 6.0
#define LOOK_WINDOW 60.0
#define LOOK_SHARE 0.8

// Commands sent, by tic, for prediction.
#define SENT_SIZE 16

// Doors and lifts. The player stands ACTION_DISTANCE in front of the line
// (its radius is 16) and presses use when the trace would hit the line
// within USE_REACH (the engine's USERANGE is 64). It turns to face it at
// up to ACTION_TURN degrees a tic, and holds the spot while waiting.
#define ACTION_DISTANCE 24.0
#define USE_REACH 60.0
// Up against a line (HeldAtLine): the corner of the player's box, 22.6 off its
// middle, and a little.
#define HELD_REACH 26.0

// How far a hitscan attack reaches (p_local.h): MELEERANGE for the fist and
// the chainsaw, MISSILERANGE for bullets; a little less, to be sure.
#define MELEE_REACH 60.0
#define SHOT_REACH 2000.0

// A bullet leaves the gun 36 over the player's feet: P_LineAttack fires
// from 8 over its middle (the player is PLAYER_HEIGHT tall), and with
// nothing to aim at, level.
#define PLAYER_HEIGHT 56.0
#define SHOT_HEIGHT 36.0
#define ATTACK_HOLD 5
#define ACTION_TURN 45.0
#define SPOT_RADIUS 6.0
#define SPOT_STEP 4.0
#define HOLD_GAIN 0.3
#define HOLD_SPEED 3.0

// Giving up: not at the spot after APPROACH_TICS (but within reach of the
// line, good enough), never got to press within AIM_TICS, a press that
// moved nothing within PRESS_TICS, MAX_PRESSES presses that did nothing,
// nothing moving for STALL_TICS while waiting (a lift waits 3 seconds at
// the bottom, so more than that).
#define APPROACH_TICS 70
#define AIM_TICS 105
#define PRESS_TICS 15
#define MAX_PRESSES 3
#define STALL_TICS 175

// A switch whose sector is still on its way (a door closing by itself) is
// waited at, for up to BUSY_TICS, and pressed once the sector stops.
#define BUSY_TICS (15 * TICRATE)

// A crusher is timed CRUSHER_LATENCY tics late (the commands already sent
// run first), and given up on after CRUSHER_TICS waiting: its round never
// leaves time to run under it from here. Where the route stops under one
// (an item, a key), the way there, stopping, and back out from standing,
// CRUSHER_STOP tics more for slowing down to it and setting off again. A
// line that sets one going is stepped over to CRUSHER_STEP past it, given
// up on after CRUSHER_TICS.
#define CRUSHER_LATENCY 2
#define CRUSHER_TICS (10 * TICRATE)
#define CRUSHER_STOP 10.0
#define CRUSHER_STEP 8.0

// The spot to wait at for a crusher is judged by the sector under the way
// back from it, every CRUSHER_PROBE (CrusherBack).
#define CRUSHER_PROBE 4.0

// A run under a crusher is begun only with its way clear (CrusherInWay):
// nothing within CRUSHER_CLEAR of the player's box from the player to where
// it comes out, and CRUSHER_BEYOND on - or, with another crusher close
// past, to the spot to wait for that one at; monsters after someone
// CRUSHER_AWAKE further off, as they move meanwhile. Up to
// CRUSHER_WAY_POINTS points of the route. Something in the way is waited
// out at the spot (fought from there, as at any crusher) for up to
// CRUSHER_BLOCKED_TICS. Something come into the way during the run while
// there is still time to get out from under the ceiling backwards
// (BackFits; else on), or stuck under the crusher, the player backs out to
// the spot it set off from (or would have), and goes on from there once
// within CRUSHER_BACK_ARRIVE of it and stopped, or after CRUSHER_BACK_TICS.
// With the thing in the way within CRUSHER_BACK_CLEAR of that spot, to the
// one before the crusher behind.
#define CRUSHER_CLEAR 8.0
#define CRUSHER_BEYOND 32.0
#define CRUSHER_AWAKE 64.0
#define CRUSHER_WAY_POINTS 32
#define CRUSHER_BLOCKED_TICS (30 * TICRATE)
#define CRUSHER_BACK_ARRIVE 8.0
#define CRUSHER_BACK_TICS (3 * TICRATE)
#define CRUSHER_BACK_CLEAR 64.0

// Further than the player can move in a tic (MAXMOVE on each axis): it
// teleported.
#define TELEPORT_JUMP 64.0

// Teleported where the route did not lead - off it, or back onto a stretch
// walked already - STRAY_TELEPORTS times on the way to one goal: the way
// does not work, and nav fails, for the goal to give way (k_brain.c) rather
// than the route going round again (E1M5: past the tip of the star-shaped
// pad by the secret room, one of its lines crossed, back near the start;
// planned again from there, up the lift and past the pad again, 42 times in
// 9 minutes, for a health bonus).
#define STRAY_TELEPORTS 2

// The highest step the player climbs (P_TryMove).
#define MAX_CLIMB 24.0

// Waiting dry: a crossing that opens by itself, in front of which the
// player would stand on a floor that hurts, is waited for where the route
// steps onto that floor, DRY_BACK short of it. The player goes on once the
// wait is down to the way there and DRY_MARGIN tics more, the way timed at
// DRY_SPEED (slower than running, from a standstill) with each fall's time
// on top, so that it gets there early rather than late. It waits dry only
// to save DRY_SAVING tics or more on that floor (a hit comes every 32).
#define DRY_BACK 24.0
#define DRY_MARGIN 35.0
#define DRY_SPEED 10.0
#define DRY_SAVING 32.0

// A jump with a monster in its way (K_Jump_InTheWay) is waited for at its
// run-up's start, coming up to it within JUMP_HOLD_REACH: run into it, the
// player stops in the air and falls (E4M2: a cacodemon over the inner pit,
// the bot down in the nukage at 6 health). A fight may begin meanwhile.
// Hurt while waiting, or with it still there after JUMP_HOLD_MOST, the
// jump is run all the same (never stuck, nor shot standing: the user, E4M2,
// "looking at a baron and shaking like crazy, waiting to be shot" - one on
// the ledge beyond the landing, left alone as it could not come at the
// player, its balls took the bot from 71 to 7 in the 7 s, each sidestep
// pulled back to the start), and not waited for again on this route.
// Running up, the way is judged on, from where the player is: a monster come
// into it more than JUMP_BRAKE_ROOM short of the edge - room to stop, at full
// speed, with a tic or two to spare - breaks the run off, back to the start
// to wait (E4M2: a cacodemon over the pit 88 units ahead, half way up the
// run-up off the start's platform; run on into, and down into the nukage),
// at most JUMP_BRAKES_MOST times on a route.
#define JUMP_HOLD_REACH 256.0
#define JUMP_HOLD_MOST (10 * TICRATE)
#define JUMP_BRAKE_ROOM 96.0
#define JUMP_BRAKES_MOST 3

// Sliding along walls: within AVOID_DISTANCE of anything that stops the
// player (its radius is 16), the part of the velocity toward it is
// dropped; touching it, the player eases away at AVOID_PUSH.
#define AVOID_DISTANCE 20.0
#define AVOID_TOUCH 17.0
#define AVOID_PUSH 1.0
#define MAX_AVOID 16

// A goal spot is clear of solid things when the player's box (radius 16)
// is a unit off every one; past a walk-over line, also of walls.
#define STAND_CLEARANCE 17.0

// Running a jump, the player is eased back onto its line at JUMP_LINE_GAIN
// of how far off it is, a tic, up to JUMP_LINE_SPEED.
#define JUMP_LINE_GAIN 0.5
#define JUMP_LINE_SPEED 4.0

// Going round solid things: the engine stops a move that would overlap
// one, a whole step before the boxes touch, so this starts further out
// than for walls.
#define AVOID_BLOCK_DISTANCE 32.0

// Run up against the side of one (SlideRound): along it till clear of it by
// SLIDE_CLEAR. The boxes are square: with the nearest corner kept off as if
// round, two barrels 12 units further apart than the player is wide turned
// it to and fro between them, half a unit short of the gap, for 35 tics,
// till they blew up (Doom II MAP23).
// Where that end is within SLIDE_DROP of a drop, no faster than SLIDE_SLOW,
// and by a thing with a drop that near the drift sideways is stopped before
// any speeding up (past a torch on MAP23's walkway, the box half over the
// side, the player slid on over it, 28 times in 9 minutes).
#define SLIDE_CLEAR 2.0
#define SLIDE_DROP 24.0
#define SLIDE_SLOW 3.0
#define PLAYER_RADIUS 16.0
#define MAX_AVOID_BLOCKS 16

// Going round an item left lying for later (k_items.h: spare - a radiation
// suit while the one worn has long to go; the user, 2026-11-28: avoid it,
// but "do not block our way if the item is impossible to go around"): one
// the way on would touch - its square, SPARE_TOUCH, the item's radius and
// the player's (PIT_CheckThing) - within SPARE_LOOK along the route is
// passed by points SPARE_PASS out from that square, if there is room and
// SPARE_ROOM to turn before it, every run walkable at each SPARE_STEP
// (PassSpare); else looked at again after SPARE_RETRY, and walked over once
// too near. The route's waypoints by it are often in its square (the
// items lie in corridors and doorways, by the portals): those are walked
// past. A point is passed once the player is within SPARE_LEVEL of level
// with it.
#define SPARE_LOOK 256.0
#define SPARE_TOUCH 36.0
#define SPARE_PASS 12.0
#define SPARE_ROOM 64.0
#define SPARE_STEP 16.0
#define SPARE_RETRY 4
#define SPARE_LEVEL 8.0

typedef struct
{
    double x, y;
    double momx, momy;
    double angle;
    double heading;         // the facing the controller steers by (LOOK_*)
    boolean onground;
    int frozen;
    double floor;           // the floor it stands on (now, not predicted)
} body_t;

typedef struct
{
    int tic;                // -1 when empty
    k_command_t command;
    k_vec2_t predicted;     // where the player should be after the tic
    double angle;           // its facing then
    double heading;         // and the heading
} sent_t;

typedef enum
{
    PHASE_APPROACH,         // going to the spot in front of the line
    PHASE_AIM,              // standing there, facing the line, pressing use
    PHASE_WAIT,             // waiting for the door or lift
} phase_t;

static const char *phase_names[] = { "walking up", "pressing", "waiting" };

typedef struct
{
    k_navaction_t kind;
    phase_t phase;
    int route_cell;         // the crossing is the route's portals[route_cell]
    int sector;             // the door or lift
    int line;               // the line to use, -1 if none
    k_vec2_t a, b;          // the portal
    k_vec2_t spot;          // where to stand
    double face;            // the angle that looks at the portal
    int tics;               // in this phase
    int start_tics;         // status.tics when it started
    int still;              // tics the door or lift has not moved
    double height;          // of its moving plane, last tic
    k_mover_t mover;        // what moved it, last tic
    int presses;
    int press_tic;          // the tic of the last press
    boolean jump_ride;      // a ride that ends in a jump: facing its way
    boolean set_off;        // a line that sets a crusher going, stepped over
    boolean in_way;         // a crusher: something in the way of the run
    int blocked;            // a crusher: tics waited for that, in PHASE_WAIT
    int in_way_since;       // status.tics when it came into the way
} action_t;

static k_path_t path;
static unsigned char *careful;  // per route point: near an edge (CAREFUL_REACH)
static int careful_capacity;
static boolean have_goal;
static k_vec2_t goal;
static k_navstatus_t status;

// K_GOAL_CROSS_LINE, when the route to the point past the line went round
// its end: first to the point before it, then across to cross_to.
static boolean cross_first;
static k_vec2_t cross_to;
static k_navtuning_t tuning = { 16.7, 1.5, 24.0, 11.25, 160.0 };
static action_t action;

// Waiting dry (DRY_BACK): the waypoint where the route steps onto the floor
// that hurts, which the target stops at, -1 when not; how far short of it
// the player stands, and since when (status.tics).
static int dry_point = -1;
static double dry_back;
static int dry_since;

// Waiting for a jump's way to clear (JUMP_HOLD_MOST): the waypoint its
// run-up starts at, which the target stops at, -1 when not; since when
// (status.tics), and the player's health then; the jump run all the same on
// this route, -1 if none; the run-ups broken off on it (JUMP_BRAKES_MOST).
static int jump_hold = -1;
static int jump_hold_since;
static double jump_hold_health;
static int jump_run_anyway = -1;
static int jump_brakes;

// Running under a crusher: the route crossing into it, which reads open
// meanwhile, -1 when not; the crusher, the route cell past it, where the
// route comes out from under it, and since when (status.tics).
static int crusher_run = -1;
static int crusher_sector;
static int crusher_past;
static k_vec2_t crusher_exit;
static int crusher_since;

// The way of a run under a crusher, judged for things in it (CrusherWay).
static k_vec2_t crusher_way[CRUSHER_WAY_POINTS];

// Backing out from under a crusher (CRUSHER_BACK_*): whether, to where,
// since when (status.tics); or too late for that on this run (BackFits).
static boolean crusher_backing;
static k_vec2_t crusher_back_to;
static int crusher_back_since;
static boolean crusher_pushing;

// Going round a spare item (PassSpare): the item, -1 when none; the
// waypoint past it the route goes on from; the way the player came at it,
// the two points beside it and the next to pass (2: past it); the last one
// looked at with no way round, and when it is looked at again; the last
// ones walked over, logged once (a ring).
#define SPARE_WALKED 8
static int spare_item = -1;
static int spare_end;
static k_vec2_t spare_dir;
static k_vec2_t spare_points[2];
static int spare_stage;
static int spare_tried = -1;
static int spare_retry;
static int spare_walked[SPARE_WALKED];
static int spare_walked_next;

// Whether the player stands under a crusher that runs (a route planned
// again under it runs on out: k_graph.h).
static boolean UnderCrusher(void)
{
    const k_map_t *map = K_Map_Get();
    k_pose_t pose;

    return K_Map_GetPlayer(&pose) && pose.cell >= 0
        && K_Graph_IsCrusher(map->subsectors[map->cells[pose.cell].subsector].sector);
}

static sent_t sent[SENT_SIZE];

// The way combat wants the player to face, for the command being built, or
// NULL (K_Nav_BuildCommand).
static const double *aim;

// The heading after the command being built (LOOK_*): Steer's, else the
// one before it, kept.
static double steer_heading;

// A fight holds the route (K_Nav_Pause).
static boolean paused;

// Walking the route no faster than this, 0 for no cap (K_Nav_Creep).
static double creep_speed;

// Positions over the last STUCK_TICS tics.
static k_vec2_t history[STUCK_TICS];
static int history_count;
static int history_next;
static double stuck_remaining;     // the way left where it last got stuck
static int unstick_tics;    // stepping aside, UNSTICK_TICS
static k_vec2_t unstick_dir;

// Getting stuck at one spot again (STUCK_SPOT): where, when last and when
// first (leveltime), and what was done there last: 1 a step aside, 2 a
// wiggle, 3 a spot gone to first; 0 none yet this level.
static k_vec2_t stuck_spot;
static int stuck_last;
static int stuck_first;
static int stuck_level;

// Wiggling (WIGGLE_WAYS): whether; the way ahead it began from (radians),
// the hash's first way; the pass (0 off floors that hurt, 1 onto them), the
// way tried and its direction, tics into it, from where; tics left keeping
// on the way that worked, and how far it took the player; standing still
// until (leveltime, WET_WAIT); whether it began on a floor that hurts.
static boolean wiggling;
static double wiggle_ahead;
static unsigned int wiggle_first;
static int wiggle_pass;
static int wiggle_index;
static k_vec2_t wiggle_dir;
static int wiggle_tics;
static k_vec2_t wiggle_from;
static int wiggle_on;
static double wiggle_moved;
static int wiggle_hold;
static boolean wiggle_on_wet;

// Going to a spot first (ESCAPE_NEAR): whether, where, since when and for
// how long at most (status.tics).
static boolean escaping;
static k_vec2_t escape_to;
static int escape_since;
static int escape_tics;
static int stray_teleports; // on the way to this goal (STRAY_TELEPORTS)
static k_vec2_t last_at;    // after the previous tic
static double last_floor;   // the floor stood on then

// How far into a jump the player is. Landed, it brakes to below
// SETTLE_SPEED (for at most SETTLE_TICS) before going on, as the jump was
// checked to stop on its landing (k_jump.c): it can be a narrow ledge.
typedef enum
{
    JUMP_NONE,
    JUMP_RUNUP,
    JUMP_AIR,
    JUMP_SETTLE,
} jumpphase_t;

#define SETTLE_SPEED 2.0
#define SETTLE_TICS 35

// Touching down within LANDING_REACH of a jump's touchdown, on its floor,
// is the landing; anywhere else the run goes on (a pillar's top on the
// way, Doom II MAP06).
#define LANDING_REACH 96.0

static jumpphase_t jump_phase;
static int settle_tics;
static double runup_floor;  // the floor the run-up was last on the ground on

static double Distance(k_vec2_t a, k_vec2_t b)
{
    return sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
}

static int Round(double value)
{
    return (int) floor(value + 0.5);
}

// An angle brought into -pi..pi.
static double Wrap(double angle)
{
    return atan2(sin(angle), cos(angle));
}

//
// Prediction
//

// One tic of player movement, as P_PlayerThink, P_MovePlayer and
// P_XYMovement do it, without walls. Just after a teleport, the player
// neither turns nor thrusts.
static void Step(body_t *body, const k_command_t *command)
{
    if (body->frozen > 0)
    {
        --body->frozen;
    }
    else
    {
        body->angle += command->turn / ANGLETURN_PER_RADIAN;

        if (body->onground)
        {
            double forward = command->forward * THRUST_SCALE;
            double side = command->side * THRUST_SCALE;

            body->momx += forward * cos(body->angle) + side * sin(body->angle);
            body->momy += forward * sin(body->angle) - side * cos(body->angle);
        }
    }

    body->momx = SDL_max(-MAXMOVE, SDL_min(body->momx, MAXMOVE));
    body->momy = SDL_max(-MAXMOVE, SDL_min(body->momy, MAXMOVE));
    body->x += body->momx;
    body->y += body->momy;

    if (body->onground)
    {
        if (fabs(body->momx) < STOPSPEED && fabs(body->momy) < STOPSPEED
         && command->forward == 0 && command->side == 0)
        {
            body->momx = body->momy = 0.0;
        }
        else
        {
            body->momx *= FRICTION;
            body->momy *= FRICTION;
        }
    }
}

// The player as it will be when tic `tic` starts: the current state, with
// the commands already sent for the tics before it replayed.
static boolean Predict(int tic, body_t *body)
{
    static const k_command_t idle;
    k_pose_t pose;
    int t;

    if (!K_Map_GetPlayer(&pose))
    {
        return false;
    }

    body->x = pose.x;
    body->y = pose.y;
    body->momx = pose.momx;
    body->momy = pose.momy;
    body->angle = pose.angle;
    body->onground = pose.onground != 0;
    body->frozen = pose.frozen;
    body->floor = pose.floor;

    for (t = SDL_max(gametic, tic - SENT_SIZE); t < tic; ++t)
    {
        const sent_t *entry = &sent[t % SENT_SIZE];

        Step(body, entry->tic == t ? &entry->command : &idle);
    }

    // The heading, as far off the facing as the last command left it -
    // unless the facing was turned otherwise since (a teleport): then
    // facing it (LOOK_*).
    body->heading = body->angle;

    if (tic > 0)
    {
        const sent_t *last = &sent[(tic - 1) % SENT_SIZE];
        double off = Wrap(last->heading - last->angle);

        if (last->tic == tic - 1 && fabs(Wrap(last->angle - body->angle)) < 1e-6
         && fabs(off) > 1e-9)
        {
            body->heading = body->angle + off;
        }
    }

    return true;
}

static void Record(int tic, const k_command_t *command, const body_t *before)
{
    sent_t *entry = &sent[tic % SENT_SIZE];
    body_t after = *before;

    Step(&after, command);
    entry->tic = tic;
    entry->command = *command;
    entry->predicted.x = after.x;
    entry->predicted.y = after.y;
    entry->angle = after.angle;
    entry->heading = steer_heading;
}

// Called right after tic `gametic` ran.
static void CheckPrediction(k_vec2_t at)
{
    const sent_t *entry = &sent[gametic % SENT_SIZE];

    if (entry->tic == gametic)
    {
        status.prediction_error += (Distance(at, entry->predicted)
                                  - status.prediction_error) / TICRATE;
    }
}

//
// The route
//

// The position of a cell in the route, or -1. A teleporter can bring the
// route back to a cell it went through before: the visit from the
// player's route cell on wins.
static int RouteIndex(int cell)
{
    int from = SDL_max(status.route_cell, 0);
    int i;

    for (i = from; i < path.num_cells; ++i)
    {
        if (path.cells[i] == cell)
        {
            return i;
        }
    }

    for (i = 0; i < SDL_min(from, path.num_cells); ++i)
    {
        if (path.cells[i] == cell)
        {
            return i;
        }
    }

    return -1;
}

// The first waypoint reached by a leg inside route cell r.
static int FirstPointIn(int r)
{
    int j;

    for (j = 1; j < path.num_points - 1; ++j)
    {
        if (path.leg_cells[j - 1] >= r)
        {
            return j;
        }
    }

    return path.num_points - 1;
}

// The waypoint at the way out of route cell r: the middle of portals[r].
static int ExitPoint(int r)
{
    return FirstPointIn(r + 1) - 1;
}

// The crossing out of route cell r - open into the crusher being run under.
static k_crossing_t CrossingOut(int r)
{
    k_crossing_t crossing = K_Graph_CanCross(path.portals[r], path.cells[r]);

    return crossing == K_CROSS_CRUSHER && r == crusher_run ? K_CROSS_OPEN : crossing;
}

// Whether the route leaves cell r by teleporter, as planned: the leg
// after the point past its line is the teleport.
static boolean TeleportOut(int r)
{
    return path.legs[ExitPoint(r)] == K_LEG_TELEPORT;
}

// The teleporter the route goes by next, from the route cell on, or -1.
static int RouteTeleporter(void)
{
    int r;

    for (r = SDL_max(status.route_cell, 0); path.num_points > 0 && r < path.num_cells - 1; ++r)
    {
        if (TeleportOut(r))
        {
            return K_Graph_Teleport(path.portals[r], path.cells[r]);
        }
    }

    return -1;
}

// Whether the target is the end of a jump's leg: the player is running it.
static boolean OnJump(int target)
{
    return target > 0 && target < path.num_points && path.legs[target - 1] == K_LEG_JUMP;
}

// The first crossing from the player's route cell on that is not open yet
// (a door, a lift, a teleporter...), or -1. Not just the next one: the
// player can stand just off the route, in a cell beside it, while the
// route cell it last was in leads on openly. A jump that works is run like
// an open crossing.
static int NextClosedCrossing(void)
{
    int r;

    for (r = SDL_max(status.route_cell, 0); r < path.num_cells - 1; ++r)
    {
        k_crossing_t crossing = CrossingOut(r);

        if ((crossing != K_CROSS_OPEN && crossing != K_CROSS_JUMP) || TeleportOut(r))
        {
            return r;
        }
    }

    return -1;
}

// The furthest waypoint the target may move to: not past a crossing that
// is not open yet, nor where the player waits dry or for a jump's way to
// clear.
static int TargetLimit(void)
{
    int r = NextClosedCrossing();
    int limit = r >= 0 ? ExitPoint(r) : path.num_points - 1;

    limit = dry_point >= 0 ? SDL_min(limit, dry_point) : limit;
    return jump_hold >= 0 ? SDL_min(limit, jump_hold) : limit;
}

// Where the player waits dry: dry_back short of dry_point, back along the
// leg into it.
static k_vec2_t DrySpot(void)
{
    k_vec2_t from = path.points[dry_point - 1], to = path.points[dry_point];
    double length = Distance(from, to);
    k_vec2_t spot = to;

    if (length > 1e-6)
    {
        spot.x -= (to.x - from.x) / length * dry_back;
        spot.y -= (to.y - from.y) / length * dry_back;
    }

    return spot;
}

//
// Controller
//

static double CellFloor(int cell);

// Whether a fall of `tics` off route point k, left at CAREFUL_SPEED toward
// the next point, could carry the player off the floor the route lands on
// (DROP_DRIFT).
static boolean DriftsOff(int k, double tics)
{
    const k_map_t *map = K_Map_Get();
    k_vec2_t from = path.points[k], to = path.points[k + 1];
    double length = Distance(from, to);
    double reach = CAREFUL_SPEED * tics + 16.0;     // off the ledge 16 on
    int first = path.leg_cells[k];
    int sector = map->subsectors[map->cells[path.cells[first]].subsector].sector;
    double t;
    int i;

    for (t = 16.0; length > 1e-6 && t <= reach; t += DRIFT_STEP)
    {
        int cell = K_Map_CellAt(from.x + (to.x - from.x) / length * t,
                                from.y + (to.y - from.y) / length * t);

        // A wall stops it.
        if (cell < 0)
        {
            return false;
        }

        if (map->subsectors[map->cells[cell].subsector].sector == sector)
        {
            continue;
        }

        for (i = first; i < path.num_cells && path.cells[i] != cell; ++i)
        {
        }

        if (i == path.num_cells)
        {
            return true;
        }
    }

    return false;
}

// The top speed at a careful waypoint: CAREFUL_SPEED, or less where the
// route drops there and the fall could carry the player off the floor the
// route lands on, so that it drifts no more than DROP_DRIFT.
static double CarefulSpeed(int k)
{
    double fall = CellFloor(path.cells[path.leg_cells[k - 1]])
                - CellFloor(path.cells[path.leg_cells[k]]);
    double tics = sqrt(2.0 * SDL_max(fall, 0.0)) + 1.0;

    if (fall <= MAX_CLIMB || DROP_DRIFT / tics >= CAREFUL_SPEED || k + 1 >= path.num_points
     || !DriftsOff(k, tics))
    {
        return CAREFUL_SPEED;
    }

    return DROP_DRIFT / tics;
}

// Whether the player stops at waypoint k, a jump's run-up start, before the
// run (JUMP_START_SPEED): the route turns into it, and it is no floor that
// sinks (Doom II MAP08's pillars: stopped on one, the next jump is too
// high).
static boolean StopsForJump(int k)
{
    const k_map_t *map = K_Map_Get();
    int cell = K_Map_CellAt(path.points[k].x, path.points[k].y);

    return path.legs[k] == K_LEG_JUMP && careful[k]
        && (cell < 0
            || !K_Graph_FloorSinking(map->subsectors[map->cells[cell].subsector].sector));
}

// The jump the leg from waypoint k runs, or NULL.
static int LegJumpIndex(int k)
{
    if (k < 0 || k >= path.num_points - 1 || path.legs[k] != K_LEG_JUMP || path.leg_cells[k] < 1)
    {
        return -1;
    }

    return K_Graph_Get()->portals[path.portals[path.leg_cells[k] - 1]].jump;
}

static const k_jump_t *LegJump(int k)
{
    int jump = LegJumpIndex(k);

    return jump >= 0 ? K_Jump_Get(jump) : NULL;
}

// The speed a jump is run at: full, or a walk's for a step up crates
// narrower than the player (k_jump.h: thrust) - at a run the box goes over
// two at once, a step too high.
static double JumpSpeed(int k)
{
    const k_jump_t *jump = LegJump(k);

    return tuning.max_speed * (jump != NULL ? SDL_min(jump->thrust, 1.0) : 1.0);
}

// The speed to take a waypoint at, from how sharply the route turns there,
// out of the top speed there (careful near an edge). 0 in front of a door
// or lift; full speed into a teleporter, which stops the player anyway,
// and out of one, where there is no corner, and at a jump's touchdown,
// reached in the air. A jump's run-up start is a corner like any other,
// but one the route turns into, stopped at (JUMP_START_SPEED).
static double CornerSpeed(int k)
{
    k_vec2_t a = path.points[k - 1], b = path.points[k], c = path.points[k + 1];
    double in = Distance(a, b), out = Distance(b, c);
    double top = careful[k] ? SDL_min(CarefulSpeed(k), tuning.max_speed) : tuning.max_speed;
    double turn_cos = 1.0;
    int r = path.leg_cells[k - 1];
    k_crossing_t crossing;

    if (path.legs[k] == K_LEG_TELEPORT || path.legs[k - 1] != K_LEG_WALK)
    {
        return tuning.max_speed;
    }

    if (StopsForJump(k))
    {
        return 0.0;
    }

    // A step at a walk: come up to it no faster.
    if (path.legs[k] == K_LEG_JUMP)
    {
        top = SDL_min(top, JumpSpeed(k));
    }

    crossing = path.leg_cells[k] != r ? CrossingOut(r) : K_CROSS_OPEN;

    if (crossing != K_CROSS_OPEN && crossing != K_CROSS_JUMP)
    {
        return 0.0;
    }

    if (in > 1e-6 && out > 1e-6)
    {
        turn_cos = ((b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y))
                 / (in * out);
    }

    return top * SDL_max(MIN_CORNER_SPEED, SDL_min(turn_cos, 1.0));
}

// How near a waypoint the target moves on to the next: a careful one is
// driven right up to, at its corner speed, before turning; cutting it
// short would turn at the speed of the approach, and swing wide.
static double AdvanceRadius(int k)
{
    return careful[k] ? CAREFUL_ADVANCE : tuning.advance_radius;
}

// Whether the player can go straight from a point to a waypoint (CUT_LOOK).
static boolean StraightClear(k_vec2_t at, k_vec2_t to)
{
    double length = Distance(at, to);
    double along;

    for (along = CUT_STEP; along < SDL_min(length - CUT_CLEARANCE, CUT_LOOK); along += CUT_STEP)
    {
        k_vec2_t point = { at.x + (to.x - at.x) * along / length,
                           at.y + (to.y - at.y) * along / length };

        if (K_Graph_Clearance(point, CUT_CLEARANCE) < CUT_CLEARANCE)
        {
            return false;
        }
    }

    return true;
}

// Whether the target can move on from waypoint k, the player at a point
// within its advance radius: straight on to the next one is clear, or the
// player is right at it. Into or out of a jump or a teleport it goes on as
// planned: a step across a gap narrower than the player ends as the target
// moves past its touchdown, and held there, the run goes on at full speed
// (E1M3: across the ring of sector 47 and off its far edge, 120 down into
// the pit that hurts). So it does onto a waypoint the player stops at, a
// crossing to work or where it waits dry: what is in the way there is that
// crossing (Doom II MAP14: lift 341 down, the slats 88 over it beside the
// way off it, the ride never begun until stuck).
static boolean CanAdvance(k_vec2_t at, int k)
{
    int r = NextClosedCrossing();

    if (StopsForJump(k))
    {
        return status.speed < JUMP_START_SPEED;
    }

    return Distance(at, path.points[k]) < CAREFUL_ADVANCE || path.legs[k] != K_LEG_WALK
        || (k > 0 && path.legs[k - 1] != K_LEG_WALK)
        || (r >= 0 && k + 1 == ExitPoint(r)) || k + 1 == dry_point || k + 1 == jump_hold
        || StraightClear(at, path.points[k + 1]);
}

// The fastest the player may go now and still slow down in time for the
// corners ahead and stop at the goal.
static double SpeedLimit(const body_t *body, int target)
{
    k_vec2_t at = { body->x, body->y };
    double limit = tuning.max_speed;
    double along = Distance(at, path.points[target]);
    int last = path.num_points - 1;
    int k;

    // Running a jump: full speed, whatever lies beyond.
    if (OnJump(target))
    {
        return tuning.max_speed;
    }

    for (k = target; k <= last && along < LOOKAHEAD; ++k)
    {
        // Waiting dry, the stop is short of the waypoint.
        double corner = k == last || k == dry_point || k == jump_hold ? 0.0 : CornerSpeed(k);
        double ahead = k == dry_point ? SDL_max(along - dry_back, 0.0) : along;
        double braking = careful[k] ? tuning.braking * CAREFUL_BRAKING : tuning.braking;

        limit = SDL_min(limit, sqrt(corner * corner + 2.0 * braking * ahead));

        // Past a stop, a teleporter or a jump's run-up start, nothing ahead
        // needs slowing for now.
        if (corner == 0.0 || path.legs[k] != K_LEG_WALK)
        {
            break;
        }

        if (k < last)
        {
            along += Distance(path.points[k], path.points[k + 1]);
        }
    }

    return limit;
}

// How far a thrust is beyond what the controls give (1 at the limit),
// facing `angle`.
static double ControlScale(double angle, double thrust_x, double thrust_y)
{
    double forward = (thrust_x * cos(angle) + thrust_y * sin(angle)) / THRUST_SCALE;
    double side = (thrust_x * sin(angle) - thrust_y * cos(angle)) / THRUST_SCALE;

    return SDL_max(fabs(forward) / MAX_FORWARD, fabs(side) / MAX_SIDE);
}


// A turn in angleturn units. Demos recorded without -longtics store turns
// in steps of 256.
static int TurnCommand(double turn)
{
    int command = Round(turn * ANGLETURN_PER_RADIAN);

    if (lowres_turn)
    {
        command = (int) floor((command + 128) / 256.0) * 256;
    }

    return command;
}

// Whether facing `angle`, forward and strafe within their limits (once
// rounded) give LOOK_SHARE of the thrust (move_x, move_y), in moves.
static boolean Delivers(double angle, double move_x, double move_y)
{
    return fabs(move_x * cos(angle) + move_y * sin(angle)) * LOOK_SHARE < MAX_FORWARD + 0.5
        && fabs(move_x * sin(angle) - move_y * cos(angle)) * LOOK_SHARE < MAX_SIDE + 0.5;
}

// The facing nearest `view` from which LOOK_SHARE of the thrust (move_x,
// move_y), in moves, is delivered, no more than `window` off the heading.
// Those that deliver it make arcs round the thrust's way and its
// opposite: out to where the strafe it takes reaches its limit, and for a
// thrust beyond the forward limit, in from where forward reaches it. Off
// them all, the nearest is one of their ends, or the heading, from which
// the thrust was worked out.
static double NearestDelivering(double view, double heading, double window, double move_x,
                                double move_y)
{
    double size = sqrt(move_x * move_x + move_y * move_y) * LOOK_SHARE;
    double way = atan2(move_y, move_x);
    double ends[8];
    double best = heading;
    int count = 0;
    int i;

    if (size > MAX_SIDE)
    {
        double alpha = asin(MAX_SIDE / size);

        ends[count++] = alpha;
        ends[count++] = -alpha;
        ends[count++] = K_PI - alpha;
        ends[count++] = K_PI + alpha;
    }

    if (size > MAX_FORWARD)
    {
        double beta = acos(SDL_min(MAX_FORWARD / size, 1.0));

        ends[count++] = beta;
        ends[count++] = -beta;
        ends[count++] = K_PI - beta;
        ends[count++] = K_PI + beta;
    }

    for (i = 0; i < count; ++i)
    {
        double angle = way - ends[i];

        if (Delivers(angle, move_x, move_y) && fabs(Wrap(angle - heading)) <= window
         && fabs(Wrap(angle - view)) < fabs(Wrap(best - view)))
        {
            best = angle;
        }
    }

    return best;
}

// Faces the player toward `look` - the heading, after this tic's turn, if
// NULL - and splits the command's thrust, worked out facing the heading,
// into forward and strafe from there, giving the same thrust (LOOK_*), or
// with LOOK_SHARE below 1, at least that share of it, the way kept. In
// step with the heading and with nothing to look at, the command stands
// as it is.
static void View(const body_t *body, double heading, const double *look, k_command_t *command)
{
    double want = look != NULL ? *look : heading;
    double gain = look != NULL ? LOOK_GAIN : 1.0;
    double rate = (look != NULL ? LOOK_TURN : tuning.max_turn) * K_PI / 180.0;
    double window = LOOK_WINDOW * K_PI / 180.0;
    double move_x = command->forward * cos(heading) + command->side * sin(heading);
    double move_y = command->forward * sin(heading) - command->side * cos(heading);
    double view, off, angle, forward, side, scale;

    if (look == NULL && body->angle == body->heading)
    {
        return;
    }

    view = body->angle + SDL_max(-rate, SDL_min(gain * Wrap(want - body->angle), rate));
    off = Wrap(view - heading);

    if (fabs(off) > window)
    {
        view = heading + (off > 0.0 ? window : -window);
    }

    if (!Delivers(view, move_x, move_y))
    {
        view = NearestDelivering(view, heading, window, move_x, move_y);
    }

    // The turn applies before the thrust in the same tic.
    command->turn = TurnCommand(Wrap(view - body->angle));
    angle = body->angle + command->turn / ANGLETURN_PER_RADIAN;

    // Facing the heading: its own forward and strafe.
    if (fabs(Wrap(angle - heading)) < 1e-9)
    {
        return;
    }

    forward = move_x * cos(angle) + move_y * sin(angle);
    side = move_x * sin(angle) - move_y * cos(angle);

    // Beyond the controls (LOOK_SHARE, or the turn rounded): scaled down,
    // the way kept.
    scale = SDL_max(1.0, SDL_max(fabs(forward) / (MAX_FORWARD + 0.49),
                                 fabs(side) / (MAX_SIDE + 0.49)));
    command->forward = Round(forward / scale);
    command->side = Round(side / scale);
}

// Thrusts whatever turns the momentum into the desired velocity
// (desired_x, desired_y), and turns toward it - or toward the angle face,
// if given. With drift_first, when that is more than the controls give,
// the momentum across the desired way is cancelled first, and only what
// is left speeds the player up along it; else both are scaled alike.
// With no face, it is the heading that turns toward the velocity, and the
// thrust is worked out facing it; the player faces toward `look` (NULL:
// the heading) as far as that thrust allows (View).
static void Steer(const body_t *body, double desired_x, double desired_y,
                  const double *face, boolean drift_first, const double *look,
                  k_command_t *command)
{
    double max_turn = (face != NULL ? ACTION_TURN : tuning.max_turn) * K_PI / 180.0;
    double desired = sqrt(desired_x * desired_x + desired_y * desired_y);
    double from = face != NULL ? body->angle : body->heading;
    double turn = 0.0;
    double angle, thrust_x, thrust_y, forward, side, scale;

    // Just teleported: the command would do nothing.
    if (body->frozen > 0)
    {
        return;
    }

    // Facing is cosmetic while driving: strafing moves the player just as
    // well.
    if (face != NULL || desired_x * desired_x + desired_y * desired_y > 0.25)
    {
        turn = (face != NULL ? *face : atan2(desired_y, desired_x)) - from;
        turn = Wrap(turn);
        turn = SDL_max(-max_turn, SDL_min(turn, max_turn));
    }

    command->turn = TurnCommand(turn);

    // The turn applies before the thrust in the same tic.
    angle = from + command->turn / ANGLETURN_PER_RADIAN;
    steer_heading = angle;

    if (body->onground)
    {
        thrust_x = desired_x - body->momx;
        thrust_y = desired_y - body->momy;

        // Speeding up along the way waits for the drift across it; slowing
        // down along it does not.
        if (drift_first && desired > 1e-6 && ControlScale(angle, thrust_x, thrust_y) > 1.0)
        {
            double ux = desired_x / desired, uy = desired_y / desired;
            double along = thrust_x * ux + thrust_y * uy;
            double across_x = thrust_x - along * ux, across_y = thrust_y - along * uy;
            double low = 0.0, high = 1.0;
            int i;

            if (along > 0.0)
            {
                for (i = 0; i < 12; ++i)
                {
                    double f = (low + high) * 0.5;

                    if (ControlScale(angle, across_x + along * f * ux, across_y + along * f * uy)
                        > 1.0)
                    {
                        high = f;
                    }
                    else
                    {
                        low = f;
                    }
                }

                thrust_x = across_x + along * low * ux;
                thrust_y = across_y + along * low * uy;
            }
        }

        forward = (thrust_x * cos(angle) + thrust_y * sin(angle)) / THRUST_SCALE;
        side = (thrust_x * sin(angle) - thrust_y * cos(angle)) / THRUST_SCALE;

        // More thrust than the controls give: scale both down, keeping the
        // direction.
        scale = SDL_max(1.0, SDL_max(fabs(forward) / MAX_FORWARD, fabs(side) / MAX_SIDE));
        command->forward = Round(forward / scale);
        command->side = Round(side / scale);
    }

    if (face == NULL)
    {
        View(body, angle, look, command);
    }
}

// Drives to `to` and stops there.
static void SteerToStop(const body_t *body, k_vec2_t to, const double *face,
                        k_command_t *command)
{
    k_vec2_t at = { body->x, body->y };
    double distance = Distance(at, to);
    double speed = SDL_min(tuning.max_speed,
                           SDL_min(sqrt(2.0 * tuning.braking * distance), distance));

    if (distance < 1e-6)
    {
        Steer(body, 0.0, 0.0, face, false, NULL, command);
        return;
    }

    Steer(body, (to.x - at.x) / distance * speed, (to.y - at.y) / distance * speed,
          face, false, NULL, command);
}

// Stays near `to`, without hurrying.
static void SteerToHold(const body_t *body, k_vec2_t to, const double *face,
                        k_command_t *command)
{
    double x = (to.x - body->x) * HOLD_GAIN;
    double y = (to.y - body->y) * HOLD_GAIN;
    double length = sqrt(x * x + y * y);

    if (length > HOLD_SPEED)
    {
        x *= HOLD_SPEED / length;
        y *= HOLD_SPEED / length;
    }

    Steer(body, x, y, face, false, NULL, command);
}

// The route keeps its legs inside cells, but not clear of the corners
// along them: a leg can pass so close to one that the player's box catches
// on it, pushing straight in, with nothing for the engine to slide it
// along (Doom II MAP03, leaving a switch alcove past a pillar). So near
// any line that stops the player, the part of the velocity toward it is
// dropped: the player slides along instead, and eases away when touching.
// Solid things are gone round instead (AvoidBlocks).
// Near is measured with the player's square box, and away is from the
// nearest point: a wall end caught by the side of the box turns the player
// round it (MAP16, a wall stub at the top of a staircase).
// Walk-over teleport lines are kept off as walls are, but for those of the
// teleporter the route goes by (RouteTeleporter): the box touching one sets
// it off at any height (k_graph.h: K_Graph_Clearance).
static void AvoidWalls(const body_t *body, double *vx, double *vy)
{
    k_nearline_t walls[MAX_AVOID];
    k_vec2_t at = { body->x, body->y };
    int count = K_Graph_ObstaclesNear(at, body->floor, AVOID_DISTANCE, walls, MAX_AVOID,
                                      RouteTeleporter());
    int i;

    for (i = 0; i < count; ++i)
    {
        double into = *vx * walls[i].away.x + *vy * walls[i].away.y;

        if (into < 0.0)
        {
            *vx -= into * walls[i].away.x;
            *vy -= into * walls[i].away.y;
        }

        if (walls[i].distance < AVOID_TOUCH)
        {
            *vx += walls[i].away.x * AVOID_PUSH;
            *vy += walls[i].away.y * AVOID_PUSH;
        }
    }
}

// Whether the player's box at a point overlaps one of the solid things.
static boolean Overlaps(const k_block_t *blocks, int count, double x, double y)
{
    int i;

    for (i = 0; i < count; ++i)
    {
        double reach = blocks[i].radius + PLAYER_RADIUS;

        if (fabs(x - blocks[i].at.x) < reach && fabs(y - blocks[i].at.y) < reach)
        {
            return true;
        }
    }

    return false;
}

// Stopped by the side of a solid thing in its next step: straight along that
// side, all the thrust for it, to where the target is clear of it, or else
// to the nearer end with room (SLIDE_CLEAR). Judged from where the player
// is: the body foreseen runs on through the thing.
static boolean SlideRound(const body_t *body, const k_block_t *blocks, int count,
                          k_vec2_t target, double *vx, double *vy)
{
    k_pose_t pose;
    int i, axis, k;

    if (!K_Map_GetPlayer(&pose) || !pose.onground)
    {
        return false;
    }

    for (i = 0; i < count; ++i)
    {
        double reach = blocks[i].radius + PLAYER_RADIUS;
        double off[2] = { pose.x - blocks[i].at.x, pose.y - blocks[i].at.y };
        double step[2] = { pose.momx, pose.momy }, wish[2] = { *vx, *vy };
        double to[2] = { target.x - blocks[i].at.x, target.y - blocks[i].at.y };
        double now[2] = { body->x - blocks[i].at.x, body->y - blocks[i].at.y };

        // Across one axis against the side, along the other past it.
        for (axis = 0; axis < 2; ++axis)
        {
            int along = 1 - axis;
            double into = SDL_max(fabs(step[axis]), fabs(wish[axis]));
            double ends[2];

            if (fabs(off[axis]) < reach || fabs(off[axis]) - into >= reach
             || wish[axis] * off[axis] >= 0.0
             || (to[axis] * off[axis] > 0.0 && fabs(to[axis]) >= reach)
             || fabs(off[along]) >= reach || fabs(off[along] + step[along]) >= reach)
            {
                continue;
            }

            ends[0] = (off[along] >= 0.0 ? 1.0 : -1.0) * (reach + SLIDE_CLEAR);
            ends[1] = -ends[0];

            if (fabs(to[along]) >= reach)
            {
                ends[0] = to[along] >= 0.0 ? SDL_min(to[along], reach + SLIDE_CLEAR)
                        : SDL_max(to[along], -reach - SLIDE_CLEAR);
                ends[1] = ends[0];
            }

            for (k = 0; k < 2; ++k)
            {
                double x = along == 0 ? blocks[i].at.x + ends[k] : pose.x;
                double y = along == 1 ? blocks[i].at.y + ends[k] : pose.y;

                if (!Overlaps(blocks, count, x, y))
                {
                    double left = ends[k] - now[along];
                    k_vec2_t end = { x, y };
                    double most = K_Graph_DropDistance(end, pose.floor, SLIDE_DROP) < SLIDE_DROP
                                ? SLIDE_SLOW : tuning.max_speed;
                    double speed = SDL_min(fabs(left), SDL_min(most,
                                           sqrt(2.0 * tuning.braking * fabs(left))));

                    *(along == 0 ? vx : vy) = left >= 0.0 ? speed : -speed;
                    *(axis == 0 ? vx : vy) = axis == 0 ? body->momx : body->momy;
                    return true;
                }
            }
        }
    }

    return false;
}

// The engine slides the player along walls but not along solid things
// (P_SlideMove only traces lines): against one it stops dead. So the
// player goes round them as round a pillar: near one, the part of the
// velocity toward it is turned along its side, the way the target lies, or
// round the side the player is on if the target is straight past it (Doom
// II MAP27: a leg grazing a skull pile's square stopped the player head
// on, with nothing left to slide along). Up against one, along its side
// (SlideRound). Returns whether one is near with a drop beside (SLIDE_DROP).
static boolean AvoidBlocks(const body_t *body, k_vec2_t target, double *vx, double *vy)
{
    k_vec2_t at = { body->x, body->y };
    k_vec2_t min = { at.x - AVOID_BLOCK_DISTANCE, at.y - AVOID_BLOCK_DISTANCE };
    k_vec2_t max = { at.x + AVOID_BLOCK_DISTANCE, at.y + AVOID_BLOCK_DISTANCE };
    k_block_t blocks[MAX_AVOID_BLOCKS];
    int count = K_Map_SolidsNear(min, max, blocks, MAX_AVOID_BLOCKS);
    int i;

    boolean drop = count > 0 && body->onground
                && K_Graph_DropDistance(at, body->floor, SLIDE_DROP) < SLIDE_DROP;

    if (SlideRound(body, blocks, count, target, vx, vy))
    {
        return drop;
    }

    for (i = 0; i < count; ++i)
    {
        const k_block_t *block = &blocks[i];
        double dx = at.x - SDL_max(block->at.x - block->radius,
                                   SDL_min(block->at.x + block->radius, at.x));
        double dy = at.y - SDL_max(block->at.y - block->radius,
                                   SDL_min(block->at.y + block->radius, at.y));
        double length = sqrt(dx * dx + dy * dy);
        double ax, ay, tx, ty, into, toward;

        if (length < 1e-6)
        {
            continue;
        }

        // Away from the nearest point of its square.
        ax = dx / length;
        ay = dy / length;
        into = *vx * ax + *vy * ay;

        if (into < 0.0)
        {
            tx = -ay;
            ty = ax;
            toward = (target.x - at.x) * tx + (target.y - at.y) * ty;

            if (fabs(toward) < 1.0)
            {
                toward = (at.x - block->at.x) * tx + (at.y - block->at.y) * ty;
            }

            if (toward < 0.0)
            {
                tx = -tx;
                ty = -ty;
            }

            *vx -= into * (ax + tx);
            *vy -= into * (ay + ty);
        }

        if (SDL_max(fabs(dx), fabs(dy)) < AVOID_TOUCH)
        {
            *vx += ax * AVOID_PUSH;
            *vy += ay * AVOID_PUSH;
        }
    }

    return drop;
}

static int RouteNeighbor(int cell);
static boolean CellHurts(int cell);
static boolean Steppable(k_vec2_t at, double floor, boolean hurts);

// Whether the segment from a to b passes through the square of side 2 x
// half round c.
static boolean CutsSquare(k_vec2_t a, k_vec2_t b, k_vec2_t c, double half)
{
    double d[2] = { b.x - a.x, b.y - a.y };
    double lo[2] = { c.x - half - a.x, c.y - half - a.y };
    double hi[2] = { c.x + half - a.x, c.y + half - a.y };
    double t0 = 0.0, t1 = 1.0;
    int i;

    for (i = 0; i < 2; ++i)
    {
        double ta, tb;

        if (fabs(d[i]) < 1e-9)
        {
            if (lo[i] > 0.0 || hi[i] < 0.0)
            {
                return false;
            }

            continue;
        }

        ta = SDL_min(lo[i] / d[i], hi[i] / d[i]);
        tb = SDL_max(lo[i] / d[i], hi[i] / d[i]);
        t0 = SDL_max(t0, ta);
        t1 = SDL_min(t1, tb);

        if (t0 > t1)
        {
            return false;
        }
    }

    return true;
}

// Whether a point is one the player may go by on the route: on its floor,
// clear of walls, edges and solid things (Steppable), in a route cell or one
// beside it.
static boolean ByRoute(k_vec2_t at, double floor, boolean hurts)
{
    int cell = K_Map_CellAt(at.x, at.y);

    return cell >= 0 && Steppable(at, floor, hurts)
        && (RouteIndex(cell) >= 0 || RouteNeighbor(cell) >= 0);
}

static boolean InSquare(k_vec2_t at, k_vec2_t c, double half)
{
    return fabs(at.x - c.x) < half && fabs(at.y - c.y) < half;
}

// Whether the player can walk straight from a to b: every SPARE_STEP along
// it a point it could step to from the one before (Steppable).
static boolean RunClear(k_vec2_t a, k_vec2_t b, double floor, boolean hurts)
{
    double length = Distance(a, b), along;

    for (along = SPARE_STEP; along < length; along += SPARE_STEP)
    {
        k_vec2_t point = { a.x + (b.x - a.x) * along / length, a.y + (b.y - a.y) * along / length };
        int cell = K_Map_CellAt(point.x, point.y);

        if (cell < 0 || !Steppable(point, floor, hurts))
        {
            return false;
        }

        floor = K_Map_CellFloor(cell);
    }

    return true;
}

// Whether waypoint k may be walked past without coming to it: a plain walk
// on from it, not where the player slows for an edge, waits dry or for a
// jump, nor past where the target may go (TargetLimit).
static boolean Skippable(int k, int limit)
{
    return k < limit && path.legs[k] == K_LEG_WALK && !careful[k] && k != dry_point
        && k != jump_hold;
}

// Where the player heads on the route: a point going round a spare item
// (PassSpare), else the target.
static k_vec2_t RouteAim(void)
{
    if (spare_item >= 0 && status.target <= spare_end)
    {
        return spare_stage < 2 ? spare_points[spare_stage] : path.points[spare_end];
    }

    return path.points[status.target];
}

static void StartPass(int item, int end, k_vec2_t dir, k_vec2_t p0, k_vec2_t p1, int stage)
{
    spare_item = item;
    spare_end = end;
    spare_dir = dir;
    spare_points[0] = p0;
    spare_points[1] = p1;
    spare_stage = stage;
}

// The way round a spare item (SPARE_LOOK): where to steer for now, false
// for the target itself. The nearest the way on would touch - from the
// player to the target and on by the waypoints after it, plain walks - is
// passed on the way to the first waypoint past its square, those by it
// walked past (Skippable; Progress moves the target on): straight to it if
// that misses the square, else by two points beside the square, level with
// its near and far sides, SPARE_PASS out - the side the player is on first -
// with SPARE_ROOM to turn before it. Every run the player could walk
// (RunClear), the points by the route (ByRoute). If not, tried again each
// SPARE_RETRY as the player comes nearer; too near, walked over. A point is
// passed once the player is level with it, along the way it came.
static boolean PassSpare(const body_t *body, int target, k_vec2_t *pass)
{
    k_vec2_t at = { body->x, body->y }, from, to, dir, side, p[2];
    int last = path.num_points - 1, limit = TargetLimit();
    const k_item_t *item;
    double along, best_along = 0.0, walked, length, lateral, ahead;
    boolean hurts;
    int i, k, e, best = -1, best_k = -1, s;

    if (spare_item >= 0
     && (target > spare_end || spare_item >= K_Items_Count() || !K_Items_Get(spare_item)->spare))
    {
        spare_item = -1;
    }

    // The one being gone round: by its points, then on to the waypoint
    // past it.
    if (spare_item >= 0)
    {
        if (spare_stage < 2
         && (at.x - spare_points[spare_stage].x) * spare_dir.x
          + (at.y - spare_points[spare_stage].y) * spare_dir.y >= -SPARE_LEVEL)
        {
            ++spare_stage;
        }

        *pass = RouteAim();
        return true;
    }

    // The nearest the way on would touch, on a floor within the player's
    // reach (P_TouchSpecialThing: from 8 below to its height above).
    for (i = 0; i < K_Items_Count(); ++i)
    {
        int cell;
        double rise;

        item = K_Items_Get(i);
        cell = item->spare ? K_Map_CellAt(item->at.x, item->at.y) : -1;
        rise = cell >= 0 ? K_Map_CellFloor(cell) - body->floor : 0.0;

        if (!item->spare || rise < -8.0 || rise > 56.0
         || (i == spare_tried && leveltime < spare_retry))
        {
            continue;
        }

        from = at;
        walked = 0.0;

        for (k = target; k <= last && walked < SPARE_LOOK; ++k)
        {
            if (k > target && path.legs[k - 1] != K_LEG_WALK)
            {
                break;
            }

            to = path.points[k];
            length = Distance(from, to);

            if (CutsSquare(from, to, item->at, SPARE_TOUCH))
            {
                along = walked;

                if (length > 1e-6)
                {
                    along += SDL_max(0.0, ((item->at.x - from.x) * (to.x - from.x)
                                         + (item->at.y - from.y) * (to.y - from.y)) / length);
                }

                if (along <= SPARE_LOOK && (best < 0 || along < best_along))
                {
                    best = i;
                    best_along = along;
                    best_k = k;
                }

                break;
            }

            walked += length;
            from = to;
        }
    }

    if (best < 0)
    {
        return false;
    }

    item = K_Items_Get(best);
    spare_tried = best;
    spare_retry = leveltime + SPARE_RETRY;

    for (e = best_k; e < last && InSquare(path.points[e], item->at, SPARE_TOUCH); ++e)
    {
    }

    for (k = target; k < e && Skippable(k, limit); ++k)
    {
    }

    to = path.points[e];
    length = Distance(at, to);
    along = length > 1e-6 ? ((item->at.x - at.x) * (to.x - at.x)
                           + (item->at.y - at.y) * (to.y - at.y)) / length : 0.0;
    dir.x = length > 1e-6 ? (to.x - at.x) / length : 1.0;
    dir.y = length > 1e-6 ? (to.y - at.y) / length : 0.0;
    ahead = SPARE_TOUCH * (fabs(dir.x) + fabs(dir.y));
    lateral = ahead + SPARE_PASS;
    hurts = body->onground && K_Map_CellAt(at.x, at.y) >= 0
         && CellHurts(K_Map_CellAt(at.x, at.y));

    if (k == e && e <= limit && !InSquare(to, item->at, SPARE_TOUCH) && length > 1e-6)
    {
        // Straight on to it misses the square: across, if that can be
        // walked.
        if (!CutsSquare(at, to, item->at, SPARE_TOUCH))
        {
            if (RunClear(at, to, body->floor, hurts))
            {
                StartPass(best, e, dir, to, to, 2);
                K_Log(K_LOG_NAV, K_LOG_INFO, "going round the %s at (%.0f,%.0f), left for "
                      "later - straight on to (%.0f,%.0f)", item->name, item->at.x, item->at.y,
                      to.x, to.y);
                *pass = to;
                return true;
            }
        }
        else
        {
            s = (at.x - item->at.x) * -dir.y + (at.y - item->at.y) * dir.x >= 0.0 ? 1 : -1;

            for (i = 0; i < 2 && along - ahead >= SPARE_ROOM; ++i, s = -s)
            {
                side.x = -dir.y * s;
                side.y = dir.x * s;
                p[0].x = item->at.x + side.x * lateral - dir.x * ahead;
                p[0].y = item->at.y + side.y * lateral - dir.y * ahead;
                p[1].x = item->at.x + side.x * lateral + dir.x * ahead;
                p[1].y = item->at.y + side.y * lateral + dir.y * ahead;

                if (ByRoute(p[0], body->floor, hurts) && ByRoute(p[1], body->floor, hurts)
                 && !CutsSquare(p[1], to, item->at, SPARE_TOUCH)
                 && RunClear(at, p[0], body->floor, hurts)
                 && RunClear(p[0], p[1], body->floor, hurts)
                 && RunClear(p[1], to, body->floor, hurts))
                {
                    StartPass(best, e, dir, p[0], p[1], 0);
                    K_Log(K_LOG_NAV, K_LOG_INFO, "going round the %s at (%.0f,%.0f), left for "
                          "later - by (%.0f,%.0f)", item->name, item->at.x, item->at.y,
                          (p[0].x + p[1].x) / 2.0, (p[0].y + p[1].y) / 2.0);
                    *pass = p[0];
                    return true;
                }
            }
        }
    }

    if (along - ahead < SPARE_ROOM)
    {
        for (i = 0; i < SPARE_WALKED && spare_walked[i] != best; ++i)
        {
        }

        if (i == SPARE_WALKED)
        {
            spare_walked[spare_walked_next] = best;
            spare_walked_next = (spare_walked_next + 1) % SPARE_WALKED;
            K_Log(K_LOG_NAV, K_LOG_INFO, "no room round the %s at (%.0f,%.0f), left for later - "
                  "walking over it", item->name, item->at.x, item->at.y);
        }
    }

    return false;
}

// Running a jump: straight along its line at full speed - a step up crates
// at a walk (JumpSpeed) - eased back onto the line when off it. The run was
// checked clear, so nothing is steered round; in the air the command does
// nothing anyway.
static void SteerJump(const body_t *body, int target, k_command_t *command)
{
    k_vec2_t from = path.points[target - 1], to = path.points[target];
    double length = SDL_max(Distance(from, to), 1e-6);
    double ux = (to.x - from.x) / length, uy = (to.y - from.y) / length;
    double off = (body->y - from.y) * ux - (body->x - from.x) * uy;    // left of it
    double back = SDL_max(-JUMP_LINE_SPEED, SDL_min(off * JUMP_LINE_GAIN, JUMP_LINE_SPEED));
    double speed = JumpSpeed(target - 1);

    Steer(body, ux * speed + uy * back, uy * speed - ux * back, NULL, true, NULL, command);
}

// Where the player looks walking the route (LOOK_*): at the point
// tuning.look_ahead on along it from the player, by the target and the
// waypoints after it - not past one it slows for near an edge, waits at,
// runs a jump or teleports from, nor where the target may not go yet
// (Skippable). The facing itself (held) when that point is within
// LOOK_NEAR; NULL when the view is off (look_ahead 0).
static const double *RouteLook(const body_t *body, int target, double *look)
{
    k_vec2_t at = { body->x, body->y }, from = at, to = at;
    double left = tuning.look_ahead;
    int limit = TargetLimit();
    int k;

    if (left <= 0.0)
    {
        return NULL;
    }

    for (k = target; k < path.num_points; ++k)
    {
        double length;

        to = path.points[k];
        length = Distance(from, to);

        if (length >= left)
        {
            to.x = from.x + (to.x - from.x) * left / length;
            to.y = from.y + (to.y - from.y) * left / length;
            break;
        }

        left -= length;
        from = to;

        if (!Skippable(k, limit))
        {
            break;
        }
    }

    if (Distance(at, to) < LOOK_NEAR)
    {
        return &body->angle;
    }

    *look = atan2(to.y - at.y, to.x - at.x);
    return look;
}

static void SteerAlongRoute(const body_t *body, k_command_t *command)
{
    int target = status.target;
    int last = path.num_points - 1;
    k_vec2_t at = { body->x, body->y };
    // Under a crusher, facing the way: full speed, as it was timed
    // (strafing alone tops out at 13.3 units a tic).
    boolean crusher = crusher_run >= 0 || UnderCrusher();
    const double *face = crusher ? NULL : aim;
    const double *view;
    double distance, speed, vx, vy, jump_face, look;
    k_vec2_t steer_to, pass;
    boolean steady;

    // The waypoint may be reached during the tics still waiting to run.
    if (target < TargetLimit()
     && Distance(at, path.points[target]) < AdvanceRadius(target)
     && CanAdvance(at, target))
    {
        ++target;
    }

    // Just landed from a jump: stop first.
    if (jump_phase == JUMP_SETTLE)
    {
        Steer(body, 0.0, 0.0, aim, false, NULL, command);
        return;
    }

    // Wiggling: the way tried at full speed, walls and all - it is the
    // engine's answer that counts (WIGGLE_WAYS); still while held.
    if (wiggling)
    {
        double wiggle_speed = leveltime < wiggle_hold ? 0.0 : tuning.max_speed;

        Steer(body, wiggle_dir.x * wiggle_speed, wiggle_dir.y * wiggle_speed, aim, false,
              NULL, command);
        return;
    }

    // Straight along the jump's line, facing it, never where combat aims:
    // full speed needs a facing within about 53 degrees of the way it runs
    // (strafing alone tops out at 13.3 units a tic).
    if (OnJump(target))
    {
        SteerJump(body, target, command);
        return;
    }

    if (target == dry_point)
    {
        SteerToStop(body, DrySpot(), aim, command);
        return;
    }

    // Stepping aside after getting stuck; the way was checked clear.
    if (unstick_tics > 0)
    {
        vx = unstick_dir.x * UNSTICK_SPEED;
        vy = unstick_dir.y * UNSTICK_SPEED;
        AvoidWalls(body, &vx, &vy);
        Steer(body, vx, vy, aim, false, NULL, command);
        return;
    }

    distance = Distance(at, path.points[target]);
    speed = SpeedLimit(body, target);

    // Never past the goal within one tic.
    if (target == last)
    {
        speed = SDL_min(speed, distance);
    }

    // Walking warily (K_Nav_Creep): not under or into a crusher, timed at
    // full speed.
    if (creep_speed > 0.0 && !crusher)
    {
        speed = SDL_min(speed, creep_speed);
    }

    // Past a careful drop that must be left slowly, still up on the ledge:
    // no faster than that.
    if (target > 0 && careful[target - 1] && body->onground
     && body->floor > CellFloor(path.cells[path.leg_cells[target - 1]]) + MAX_CLIMB
     && CarefulSpeed(target - 1) < CAREFUL_SPEED)
    {
        speed = SDL_min(speed, CarefulSpeed(target - 1));
    }

    // Into and out of a careful corner: off a ledge's turn, the momentum
    // of the leg before must not carry the player over the side while it
    // speeds up along the next (Doom II MAP24, 8-unit ledges at right
    // angles over a pit).
    steady = careful[target] || (target > 0 && careful[target - 1]);

    // Coming up to a jump's run-up while combat aims elsewhere: facing the
    // jump already, so the run starts at full speed (Doom II MAP02: turned
    // round at the start, the player left the edge at 13.2 units a tic and
    // fell short).
    if (aim != NULL && target < last && path.legs[target] == K_LEG_JUMP)
    {
        jump_face = atan2(path.points[target + 1].y - path.points[target].y,
                          path.points[target + 1].x - path.points[target].x);
        face = &jump_face;
    }

    // Round an item left for later, on a plain walk, not near an edge nor
    // timed under a crusher.
    steer_to = path.points[target];

    if (target > 0 && path.legs[target - 1] == K_LEG_WALK && !steady && crusher_run < 0
     && PassSpare(body, target, &pass))
    {
        steer_to = pass;
        distance = SDL_max(Distance(at, pass), distance);
    }

    // Looking down the route, strafing where it bends and round what is in
    // the way; near an edge and under a crusher, facing the way (LOOK_*).
    view = steady || crusher ? NULL : RouteLook(body, target, &look);

    if (distance > 1e-6)
    {
        double toward = SDL_max(Distance(at, steer_to), 1e-6);

        vx = (steer_to.x - at.x) / toward * speed;
        vy = (steer_to.y - at.y) / toward * speed;
        AvoidWalls(body, &vx, &vy);
        steady |= AvoidBlocks(body, steer_to, &vx, &vy);
        Steer(body, vx, vy, face, steady, view, command);
    }
    else
    {
        Steer(body, 0.0, 0.0, face, steady, view, command);
    }
}

// Whether use or an attack, pressed in the command about to be sent, would
// reach the action's line: the engine traces straight ahead from where the
// player is when the tic starts, after the tic's turn (64 units for use).
static boolean LineReaches(const body_t *body, const k_command_t *command, double reach)
{
    double angle = body->angle + command->turn / ANGLETURN_PER_RADIAN;
    double dx = cos(angle), dy = sin(angle);
    double ex = action.b.x - action.a.x, ey = action.b.y - action.a.y;
    double denominator = dx * ey - dy * ex;
    double t, u;

    if (fabs(denominator) < 1e-9)
    {
        return false;
    }

    // Ray: body + t * (dx, dy); portal: a + u * (b - a).
    t = ((action.a.x - body->x) * ey - (action.a.y - body->y) * ex) / denominator;
    u = ((action.a.x - body->x) * dy - (action.a.y - body->y) * dx) / denominator;

    return t > 0.0 && t <= reach && u > 0.02 && u < 0.98;
}

// How far a point is from the nearest point of a line.
static double LineDistance(k_vec2_t at, const k_line_t *line)
{
    double dx = line->v2.x - line->v1.x, dy = line->v2.y - line->v1.y;
    double length2 = dx * dx + dy * dy;
    double t = length2 > 0.0 ? ((at.x - line->v1.x) * dx + (at.y - line->v1.y) * dy) / length2
                             : 0.0;
    k_vec2_t nearest;

    t = SDL_max(0.0, SDL_min(1.0, t));
    nearest.x = line->v1.x + dx * t;
    nearest.y = line->v1.y + dy * t;
    return Distance(at, nearest);
}

// Only a hitscan attack sets off a gun switch: P_LineAttack calls
// P_ShootSpecialLine for each line its trace crosses. That is the fist, the
// chainsaw and the bullet and shell weapons; the rockets, plasma and BFG
// balls are projectiles, which never do.
static boolean Hitscan(weapontype_t weapon)
{
    return weapon == wp_fist || weapon == wp_chainsaw || weapon == wp_pistol
        || weapon == wp_shotgun || weapon == wp_supershotgun || weapon == wp_chaingun;
}

static boolean CanFire(const player_t *player, weapontype_t weapon)
{
    ammotype_t ammo = weaponinfo[weapon].ammo;

    // The shotgun's slot brings up the super shotgun when the player has
    // it, which fires two shells.
    int need = weapon == wp_supershotgun
            || (weapon == wp_shotgun && player->weaponowned[wp_supershotgun]) ? 2 : 1;

    return player->weaponowned[weapon] && (ammo == am_noammo || player->ammo[ammo] >= need);
}

// The weapon to shoot a gun switch with: the one in hand if it will do,
// else a bullet or shell weapon with ammo, else the fist (its slot brings
// up the chainsaw when the player has it). Melee reaches 64 units, enough
// from the spot in front of the line, but not from one further off (far:
// K_Nav_ShotSpot). Each is picked by the slot of its own number.
static weapontype_t ShootingWeapon(const player_t *player, boolean far)
{
    static const weapontype_t choices[] = { wp_pistol, wp_chaingun, wp_shotgun };
    int i;

    if (Hitscan(player->readyweapon) && CanFire(player, player->readyweapon)
     && !(far && (player->readyweapon == wp_fist || player->readyweapon == wp_chainsaw)))
    {
        return player->readyweapon;
    }

    for (i = 0; i < arrlen(choices); ++i)
    {
        if (CanFire(player, choices[i]))
        {
            return choices[i];
        }
    }

    return wp_fist;
}

// Up, and in its ready state, where pressing fire fires (A_WeaponReady).
static boolean WeaponReady(const player_t *player)
{
    return player->pendingweapon == wp_nochange
        && player->psprites[ps_weapon].state
           == &states[weaponinfo[player->readyweapon].readystate];
}

// Whether a sector a switch moves by its tag is held by a mover that has yet
// to let go of it (K_Graph_SectorBusy): pressing now would do nothing (Doom
// II MAP02: switch 102 pressed as door 30 closed by itself, the press lost
// and counted as one of the switch's uses). Not a manual door's own line,
// which moves the sector behind it, and reverses a closing door.
static boolean LineBusy(int line)
{
    int special = K_Specials_LineSpecial(line);
    int s;

    if (K_Specials_MoverTrigger(special) == K_TRIGGER_NONE || K_Specials_ManualDoor(special))
    {
        return false;
    }

    for (s = 0; s < numsectors; ++s)
    {
        if (sectors[s].tag == lines[line].tag && K_Graph_SectorBusy(s))
        {
            return true;
        }
    }

    return false;
}

// Pressing use on a door that is opening (or open) closes it, and on a
// busy lift does nothing; a switch does nothing while its sector is busy.
// A door shut on a timer opens by itself (K_Graph_TimerDoor), its line
// most often one that does nothing.
static boolean WorthPressing(void)
{
    k_mover_t mover;

    if (action.kind == K_ACTION_USE || action.kind == K_ACTION_SHOOT)
    {
        return !LineBusy(action.line);
    }

    mover = K_Graph_SectorMover(action.sector);

    if (action.kind == K_ACTION_DOOR)
    {
        return (mover == K_MOVER_NONE || mover == K_MOVER_DOWN)
            && K_Graph_TimerDoor(action.sector) < 0.0;
    }

    return mover == K_MOVER_NONE;
}

static void SteerAction(int tic, const body_t *body, k_command_t *command)
{
    k_vec2_t at = { body->x, body->y };
    double speed = sqrt(body->momx * body->momx + body->momy * body->momy);

    if (action.phase == PHASE_APPROACH)
    {
        // Face the line on the way, if it is close; a crusher all the way.
        SteerToStop(body, action.spot,
                    Distance(at, action.spot) < 96.0 || action.kind == K_ACTION_CRUSHER
                    ? &action.face : aim, command);
        return;
    }

    // Waiting for a door or lift, or riding one, the facing is free until
    // the next press; not on a ride that ends in a jump, nor at a gun switch
    // (fire is held facing it), nor in front of a crusher (the run under it
    // starts at full speed).
    SteerToHold(body, action.spot, aim != NULL && action.phase == PHASE_WAIT
                                   && !action.jump_ride && action.kind != K_ACTION_SHOOT
                                   && action.kind != K_ACTION_CRUSHER ? aim : &action.face,
                command);

    // Fire is held long enough for any weapon to see it: the chainsaw reads
    // it only as each frame of its idle animation starts, every 4 tics
    // (Doom II MAP28: three 1-tic presses at a gun switch all fell between).
    if (action.kind == K_ACTION_SHOOT && action.phase == PHASE_WAIT
     && tic - action.press_tic < ATTACK_HOLD)
    {
        command->attack = 1;
        return;
    }

    // A hitscan weapon first, and fire only once it is up: never a rocket
    // fired while switching.
    if (action.phase == PHASE_AIM && action.kind == K_ACTION_SHOOT)
    {
        const player_t *player = &players[consoleplayer];
        const k_line_t *line = &K_Map_Get()->lines[action.line];
        weapontype_t weapon = ShootingWeapon(player, LineDistance(at, line) > MELEE_REACH);

        if (player->readyweapon != weapon)
        {
            command->change = 1;
            command->weapon = weapon;
            return;
        }

        if (tic - action.press_tic > 1 && speed < 4.0 && WeaponReady(player) && WorthPressing()
         && LineReaches(body, command, weapon == wp_fist || weapon == wp_chainsaw
                                       ? MELEE_REACH : SHOT_REACH))
        {
            command->attack = 1;
            action.phase = PHASE_WAIT;
            action.tics = 0;
            action.press_tic = tic;
            ++action.presses;
        }

        return;
    }

    // Use is released for a tic between presses, or the engine ignores it.
    if (action.phase == PHASE_AIM && action.kind != K_ACTION_RIDE
     && tic - action.press_tic > 1 && speed < 4.0
     && WorthPressing() && LineReaches(body, command, USE_REACH))
    {
        command->use = 1;
        action.phase = PHASE_WAIT;
        action.tics = 0;
        action.press_tic = tic;
        ++action.presses;
    }
}

int K_Nav_Predict(int tic, k_pose_t *pose)
{
    body_t body;

    if (!Predict(tic, &body))
    {
        return 0;
    }

    pose->x = body.x;
    pose->y = body.y;
    pose->angle = body.angle;
    pose->momx = body.momx;
    pose->momy = body.momy;
    pose->onground = body.onground;
    pose->frozen = body.frozen;
    pose->floor = body.floor;
    pose->cell = -1;
    return 1;
}

int K_Nav_Simulate(double vx, double vy, const double *face, int tics, k_vec2_t *at)
{
    body_t body;
    k_pose_t pose;
    int t;

    if (!K_Map_GetPlayer(&pose))
    {
        return 0;
    }

    body.x = pose.x;
    body.y = pose.y;
    body.momx = pose.momx;
    body.momy = pose.momy;
    body.angle = pose.angle;
    body.heading = pose.angle;
    body.onground = pose.onground != 0;
    body.frozen = pose.frozen;
    body.floor = pose.floor;

    // The tic that ran is gametic: the next is the first to simulate.
    for (t = 0; t < tics; ++t)
    {
        int tic = gametic + 1 + t;
        const sent_t *entry = &sent[tic % SENT_SIZE];
        k_command_t command;

        if (entry->tic == tic)
        {
            double off = Wrap(entry->heading - entry->angle);

            command = entry->command;
            Step(&body, &command);
            body.heading = fabs(off) > 1e-9 ? body.angle + off : body.angle;
        }
        else
        {
            memset(&command, 0, sizeof(command));
            steer_heading = body.heading;
            Steer(&body, vx, vy, face, false, NULL, &command);
            Step(&body, &command);
            body.heading = steer_heading;
        }

        at[t].x = body.x;
        at[t].y = body.y;
    }

    return tics;
}

void K_Nav_BuildCommand(int tic, const double *aim_angle, k_command_t *command)
{
    body_t body;

    memset(command, 0, sizeof(*command));
    aim = aim_angle;

    if (!Predict(tic, &body))
    {
        return;
    }

    steer_heading = body.heading;

    if (status.state == K_NAV_DRIVING)
    {
        if (action.kind != K_ACTION_NONE)
        {
            SteerAction(tic, &body, command);
        }
        else
        {
            SteerAlongRoute(&body, command);
        }
    }
    else if (aim != NULL)
    {
        // Standing still, it can still face where combat wants.
        Steer(&body, 0.0, 0.0, aim, false, NULL, command);
    }

    Record(tic, command, &body);

}

void K_Nav_BuildMoveCommand(int tic, double vx, double vy, const double *aim_angle,
                            k_command_t *command)
{
    body_t body;
    k_vec2_t ahead;

    memset(command, 0, sizeof(*command));
    aim = aim_angle;

    if (!Predict(tic, &body))
    {
        return;
    }

    steer_heading = body.heading;
    ahead.x = body.x + vx * 8.0;
    ahead.y = body.y + vy * 8.0;
    AvoidWalls(&body, &vx, &vy);
    AvoidBlocks(&body, ahead, &vx, &vy);
    Steer(&body, vx, vy, aim, false, NULL, command);
    Record(tic, command, &body);
}

void K_Nav_BuildPlainCommand(int tic, double vx, double vy, const double *aim_angle,
                             k_command_t *command)
{
    body_t body;

    memset(command, 0, sizeof(*command));
    aim = aim_angle;

    if (!Predict(tic, &body))
    {
        return;
    }

    steer_heading = body.heading;
    Steer(&body, vx, vy, aim, false, NULL, command);
    Record(tic, command, &body);
}

//
// Doors and lifts
//

static void Fail(const char *problem)
{
    status.state = K_NAV_FAILED;
    status.blocked = false;
    M_StringCopy(status.problem, problem, sizeof(status.problem));
}

static void ActionText(void)
{
    static const char *kinds[] = { "", "door", "lift", "lift ride", "switch", "gun switch",
                                   "crusher" };

    if (action.line >= 0)
    {
        M_snprintf(status.action_text, sizeof(status.action_text), "%s at line %d: %s",
                   kinds[action.kind], action.line, phase_names[action.phase]);
    }
    else
    {
        M_snprintf(status.action_text, sizeof(status.action_text), "%s: %s",
                   kinds[action.kind], phase_names[action.phase]);
    }
}

static void SetPhase(phase_t phase)
{
    action.phase = phase;
    action.tics = 0;
    ActionText();
}

static double PlaneHeight(void)
{
    double floor, ceiling;

    K_Map_SectorHeights(action.sector, &floor, &ceiling);
    return action.kind == K_ACTION_DOOR ? ceiling : floor;
}

static void EndAction(void)
{
    action.kind = K_ACTION_NONE;
    status.action = K_ACTION_NONE;
    status.action_text[0] = '\0';
}

// A jump off a lift that is down (K_CROSS_RIDE): stand at the run-up's
// start, facing the way of the jump, and ride the lift until the jump
// works again.
static void StartJumpRide(int r)
{
    const k_map_t *map = K_Map_Get();
    const k_portal_t *portal = &K_Graph_Get()->portals[path.portals[r]];
    const k_jump_t *jump = K_Jump_Get(portal->jump);

    memset(&action, 0, sizeof(action));
    action.kind = K_ACTION_RIDE;
    action.route_cell = r;
    action.line = -1;
    action.a = action.b = portal->a;
    action.spot = portal->a;
    action.face = atan2(jump->dir.y, jump->dir.x);
    action.jump_ride = true;
    action.start_tics = status.tics;
    action.press_tic = -2;
    action.sector = map->subsectors[map->cells[path.cells[r]].subsector].sector;
    action.height = PlaneHeight();
    action.mover = K_Graph_SectorMover(action.sector);

    status.action = action.kind;
    status.action_line = -1;
    SetPhase(PHASE_APPROACH);
    K_Log(K_LOG_NAV, K_LOG_INFO, "riding the lift (sector %d) back up for the jump",
          action.sector);

    // The run-up may have begun as the lift went down (stepping on it set it
    // going): back to its start; the lift sinking under the player is no
    // takeoff.
    status.target = SDL_min(status.target, ExitPoint(r));
    jump_phase = JUMP_NONE;
}

// A spot in front of the line from a to b, moved along it to the nearest
// place the player can stand, clear of walls and solid things, while it
// stays in front of the line: a solid thing can stand in front of a door's
// middle (Doom II MAP23: a burning barrel before door 5, and the bot stood
// beside it, trying to get to the spot, until its goals gave up). If none
// is clear, the spot as it was.
static k_vec2_t ClearSpotAlong(k_vec2_t spot, k_vec2_t a, k_vec2_t b)
{
    double length = Distance(a, b);
    double ux, uy, room, along;
    int k;

    if (length < 1e-6 || K_Graph_Clearance(spot, STAND_CLEARANCE) >= STAND_CLEARANCE)
    {
        return spot;
    }

    ux = (b.x - a.x) / length;
    uy = (b.y - a.y) / length;
    along = (spot.x - a.x) * ux + (spot.y - a.y) * uy;

    for (k = 1; k * SPOT_STEP < length; ++k)
    {
        int side;

        for (side = -1; side <= 1; side += 2)
        {
            double t = along + side * k * SPOT_STEP;
            k_vec2_t moved = { spot.x + ux * side * k * SPOT_STEP,
                               spot.y + uy * side * k * SPOT_STEP };

            room = SDL_min(t, length - t);

            if (room >= STAND_CLEARANCE
             && K_Graph_Clearance(moved, STAND_CLEARANCE) >= STAND_CLEARANCE)
            {
                return moved;
            }
        }
    }

    return spot;
}

// The sector of route cell r.
static int RouteSector(int r)
{
    const k_map_t *map = K_Map_Get();

    return map->subsectors[map->cells[path.cells[r]].subsector].sector;
}

// The way straight back across the route's crossing out of route cell r: the
// unit normal of its portal, pointing into cell r.
static k_vec2_t CrossingBack(int r)
{
    const k_portal_t *portal = &K_Graph_Get()->portals[path.portals[r]];
    k_vec2_t inside = K_Map_Get()->cells[path.cells[r]].centroid;
    double length = SDL_max(Distance(portal->a, portal->b), 1e-6);
    k_vec2_t back = { -(portal->b.y - portal->a.y) / length,
                      (portal->b.x - portal->a.x) / length };

    if ((inside.x - (portal->a.x + portal->b.x) * 0.5) * back.x
        + (inside.y - (portal->a.y + portal->b.y) * 0.5) * back.y < 0.0)
    {
        back.x = -back.x;
        back.y = -back.y;
    }

    return back;
}

// Where to wait for the crusher at the crossing out of route cell r, and how
// far back along the route from where it goes under it, about. With another
// crusher behind, straight back across the crossing nearer than
// K_CRUSHER_BACK + K_CRUSHER_BOX (judged by the sector under the way back,
// every CRUSHER_PROBE, as far as the player could step), in the middle of the
// gap between the two (*between), the box clear of both (MADDOOM's E3M6:
// four crushers 128 long and 64 apart; stopped at the edge of the one
// behind, the box was 16 under it - a hit for 10 before every run, 80 health
// in one wait). Else K_CRUSHER_BACK back along the route, walked, not back
// under another crusher (E2M2's are 160 to 224 apart).
static double CrusherBack(int r, boolean *between, k_vec2_t *spot)
{
    const k_map_t *map = K_Map_Get();
    int k = ExitPoint(r);
    k_vec2_t from = path.points[k], back = CrossingBack(r);
    double floor = CellFloor(path.cells[r]), left = K_CRUSHER_BACK, d;
    boolean hurts = CellHurts(path.cells[r]);

    *between = false;

    for (d = CRUSHER_PROBE; d <= K_CRUSHER_BACK + K_CRUSHER_BOX; d += CRUSHER_PROBE)
    {
        k_vec2_t at = { from.x + back.x * d, from.y + back.y * d };
        int cell = K_Map_CellAt(at.x, at.y);

        if (cell >= 0
         && K_Graph_IsCrusher(map->subsectors[map->cells[cell].subsector].sector))
        {
            d = (d - CRUSHER_PROBE * 0.5) * 0.5;
            spot->x = from.x + back.x * d;
            spot->y = from.y + back.y * d;
            *between = true;
            return d;
        }

        if (cell < 0 || !Steppable(at, floor, hurts))
        {
            break;
        }

        floor = K_Map_CellFloor(cell);
    }

    *spot = from;

    while (k > 0 && left > 0.0 && path.legs[k - 1] == K_LEG_WALK
        && !K_Graph_IsCrusher(RouteSector(path.leg_cells[k - 1])))
    {
        k_vec2_t before = path.points[k - 1];
        double length = Distance(*spot, before);

        if (length >= left)
        {
            spot->x += (before.x - spot->x) * left / length;
            spot->y += (before.y - spot->y) * left / length;
            left = 0.0;
            break;
        }

        left -= length;
        *spot = before;
        --k;
    }

    return K_CRUSHER_BACK - left;
}

// Where to wait for the crusher at the crossing out of route cell r
// (CrusherBack).
static k_vec2_t CrusherSpot(int r)
{
    boolean between;
    k_vec2_t spot;

    CrusherBack(r, &between, &spot);
    return spot;
}

// Where to step to over a line that sets a crusher going, crossing out of
// route cell r: CRUSHER_STEP past it along the route, so that the player
// gets there slowly and does not run on under the crusher (E2M4: the
// yellow key's platform 16 past the line).
static k_vec2_t SetOffSpot(int r)
{
    int k = ExitPoint(r);
    k_vec2_t spot = path.points[k];

    if (k + 1 < path.num_points)
    {
        k_vec2_t next = path.points[k + 1];
        double length = Distance(spot, next);

        if (length > 1e-6)
        {
            spot.x += (next.x - spot.x) / length * SDL_min(CRUSHER_STEP, length);
            spot.y += (next.y - spot.y) / length * SDL_min(CRUSHER_STEP, length);
        }
    }

    return spot;
}

// The first route cell past the crusher the crossing out of route cell r
// goes under (the route's end if it stops under it).
static int CrusherPast(int r)
{
    int sector = RouteSector(r + 1);
    int past = r + 1;

    while (past < path.num_cells && RouteSector(past) == sector)
    {
        ++past;
    }

    return past;
}

// Where the route comes out from under the crusher it goes under from route
// cell r up to route cell past.
static int CrusherExitPoint(int past)
{
    return past < path.num_cells ? ExitPoint(past - 1) : path.num_points - 1;
}

// The crossing out of route cell r needs a door or lift.
static void StartAction(k_crossing_t crossing, int r)
{
    const k_map_t *map = K_Map_Get();
    const k_portal_t *portal = &K_Graph_Get()->portals[path.portals[r]];
    int from = path.cells[r], to = path.cells[r + 1];

    if (portal->jump >= 0)
    {
        StartJumpRide(r);
        return;
    }
    k_vec2_t middle = { (portal->a.x + portal->b.x) * 0.5,
                        (portal->a.y + portal->b.y) * 0.5 };
    k_vec2_t inside = map->cells[from].centroid;
    double length = Distance(portal->a, portal->b);
    double nx = -(portal->b.y - portal->a.y) / length;
    double ny = (portal->b.x - portal->a.x) / length;

    // The normal that points back into the cell the player is in.
    if ((inside.x - middle.x) * nx + (inside.y - middle.y) * ny < 0.0)
    {
        nx = -nx;
        ny = -ny;
    }

    // A sliver along the line has its middle on it: the side its sector is on.
    if (portal->line >= 0
     && fabs((inside.x - middle.x) * nx + (inside.y - middle.y) * ny) < 1.0
     && map->lines[portal->line].front_sector != map->lines[portal->line].back_sector)
    {
        const k_line_t *line = &map->lines[portal->line];
        double side = line->front_sector == map->subsectors[map->cells[from].subsector].sector
                    ? 1.0 : -1.0;
        double dx = line->v2.x - line->v1.x, dy = line->v2.y - line->v1.y;

        if ((nx * dy - ny * dx) * side < 0.0)
        {
            nx = -nx;
            ny = -ny;
        }
    }

    memset(&action, 0, sizeof(action));
    action.kind = crossing == K_CROSS_DOOR ? K_ACTION_DOOR
                : crossing == K_CROSS_LIFT ? K_ACTION_LIFT
                : crossing == K_CROSS_CRUSHER ? K_ACTION_CRUSHER : K_ACTION_RIDE;
    action.route_cell = r;
    action.line = portal->line;
    action.a = portal->a;
    action.b = portal->b;

    // The whole line, not just the portal: a doorway can be split into
    // several portals, and standing in front of one at its edge can put
    // the spot closer to the side wall than the player's radius. Doors and
    // lifts sit centred, so in front of the line's middle is clear.
    if (portal->line >= 0)
    {
        const k_line_t *line = &map->lines[portal->line];
        k_vec2_t centre = { (line->v1.x + line->v2.x) * 0.5,
                            (line->v1.y + line->v2.y) * 0.5 };

        if (K_Map_CellAt(centre.x + nx * ACTION_DISTANCE,
                         centre.y + ny * ACTION_DISTANCE) >= 0)
        {
            action.a = line->v1;
            action.b = line->v2;
            middle = centre;
        }
    }

    action.spot.x = middle.x + nx * ACTION_DISTANCE;
    action.spot.y = middle.y + ny * ACTION_DISTANCE;
    action.set_off = action.kind == K_ACTION_CRUSHER && !K_Graph_IsCrusher(RouteSector(r + 1));
    action.spot = action.set_off ? SetOffSpot(r)
                : action.kind == K_ACTION_CRUSHER ? CrusherSpot(r)
                : ClearSpotAlong(action.spot, action.a, action.b);
    action.face = atan2(-ny, -nx);
    action.start_tics = status.tics;
    action.press_tic = -2;

    // A ride watches the lift the player is on; the others what is ahead.
    action.sector = map->subsectors[map->cells[action.kind == K_ACTION_RIDE
                                               ? from : to].subsector].sector;
    action.height = PlaneHeight();
    action.mover = K_Graph_SectorMover(action.sector);

    status.action = action.kind;
    status.action_line = action.line;
    SetPhase(PHASE_APPROACH);

    switch (action.kind)
    {
        case K_ACTION_DOOR:
            if (K_Graph_TimerDoor(action.sector) >= 0.0)
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "waiting for the door at line %d (%.0f,%.0f) to "
                      "open by itself, in %.1f s", action.line, middle.x, middle.y,
                      K_Graph_TimerDoor(action.sector) / TICRATE);
            }
            else
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "opening the door at line %d (%.0f,%.0f)",
                      action.line, middle.x, middle.y);
            }
            break;

        case K_ACTION_LIFT:
            if (K_Graph_SectorMover(action.sector) != K_MOVER_NONE)
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "waiting for the lift (sector %d) to come "
                      "down at line %d", action.sector, action.line);
            }
            else
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "calling the lift at line %d (%.0f,%.0f)",
                      action.line, middle.x, middle.y);
            }
            break;

        // Logged when it waits, or runs.
        case K_ACTION_CRUSHER:
            break;

        default:
            K_Log(K_LOG_NAV, K_LOG_INFO, "riding the lift (sector %d) to the way off",
                  action.sector);
            break;
    }
}

static void FinishAction(void)
{
    double seconds = (double) (status.tics - action.start_tics) / TICRATE;

    switch (action.kind)
    {
        case K_ACTION_DOOR:
            K_Log(K_LOG_NAV, K_LOG_INFO, "door at line %d open after %.1f s",
                  action.line, seconds);
            break;

        case K_ACTION_LIFT:
            K_Log(K_LOG_NAV, K_LOG_INFO, "lift at line %d down after %.1f s",
                  action.line, seconds);
            break;

        case K_ACTION_CRUSHER:
            if (action.set_off)
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "stepped over line %d, setting its crushers "
                      "going, after %.1f s", action.line, seconds);
            }
            else
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "the crusher (sector %d) at line %d stopped after "
                      "%.1f s", action.sector, action.line, seconds);
            }
            break;

        default:
            K_Log(K_LOG_NAV, K_LOG_INFO, "lift ride over after %.1f s", seconds);
            K_Graph_LiftRidden(action.sector);
            break;
    }

    EndAction();
}

static void FailAction(const char *what)
{
    char problem[sizeof(status.problem)];

    if (action.line >= 0)
    {
        M_snprintf(problem, sizeof(problem), "%s at line %d", what, action.line);
    }
    else
    {
        M_snprintf(problem, sizeof(problem), "%s (sector %d)", what, action.sector);
    }

    K_Log(K_LOG_NAV, K_LOG_WARN, "%s", problem);
    EndAction();
    Fail(problem);
}

// How far the player has to go along the route to route point k.
static double RouteAlong(k_vec2_t at, int k)
{
    double along;
    int j;

    if (k < status.target)
    {
        return Distance(at, path.points[k]);
    }

    along = Distance(at, path.points[status.target]);

    for (j = status.target; j < k; ++j)
    {
        along += Distance(path.points[j], path.points[j + 1]);
    }

    return along;
}

// Another crusher close past the one the route comes out from under into
// route cell past - near enough that the spot to wait for it at is in the
// gap between them (CrusherBack): how far along the route from the player
// that spot is; -1 if none.
static double NextCrusherStop(k_vec2_t at, int past)
{
    double out = RouteAlong(at, ExitPoint(past - 1));
    int r;

    for (r = past; r < path.num_cells - 1; ++r)
    {
        int k = ExitPoint(r);
        boolean between;
        double back;
        k_vec2_t spot;

        if (RouteAlong(at, k) - out > K_CRUSHER_BACK + K_CRUSHER_BOX
         || path.legs[k - 1] != K_LEG_WALK)
        {
            return -1.0;
        }

        if (K_Graph_IsCrusher(RouteSector(r + 1)))
        {
            back = CrusherBack(r, &between, &spot);
            return between ? RouteAlong(at, k) - back : -1.0;
        }
    }

    return -1.0;
}

// The way from the player `length` along the route, walked, into
// crusher_way; the count of its points.
static int WayAlong(k_vec2_t at, double length)
{
    k_vec2_t from = at;
    int count = 0, k;

    crusher_way[count++] = at;

    for (k = SDL_max(status.target, 1); k < path.num_points && count < CRUSHER_WAY_POINTS
                                        && length > 0.0 && path.legs[k - 1] == K_LEG_WALK; ++k)
    {
        double leg = Distance(from, path.points[k]);

        if (leg >= length)
        {
            crusher_way[count].x = from.x + (path.points[k].x - from.x) * length / leg;
            crusher_way[count].y = from.y + (path.points[k].y - from.y) * length / leg;
            ++count;
            break;
        }

        crusher_way[count++] = path.points[k];
        length -= leg;
        from = path.points[k];
    }

    return count;
}

// Something in the way of a run under the crusher crossed out of route
// cell r (CRUSHER_CLEAR, CRUSHER_BEYOND, NextCrusherStop): run into under
// it, the player stops there (MADDOOM's E3M6: demons in the corridor of
// four crushers, in a gap and under the next, the bot held up under the
// third and crushed, twice). Monsters after someone `awake` further off.
static boolean CrusherInWay(k_vec2_t at, int r, double awake, k_inway_t *found)
{
    int past = CrusherPast(r);
    double stop = past < path.num_cells ? NextCrusherStop(at, past) : -1.0;
    double length = stop >= 0.0 ? stop
                  : RouteAlong(at, CrusherExitPoint(past)) + CRUSHER_BEYOND;
    double floor, ceiling;

    K_Map_SectorHeights(RouteSector(r + 1), &floor, &ceiling);
    return K_Map_ThingInWay(crusher_way, WayAlong(at, length), floor, CRUSHER_CLEAR, awake,
                            found);
}

// What a thing in the way is, for the log.
static const char *InWayName(const k_inway_t *found)
{
    return found->type == MT_BARREL ? "barrel" : K_Combat_KindName(found->type);
}

// Whether a run under the crusher at the crossing out of route cell r,
// begun now at the player's speed along the way, is out before its ceiling
// comes down (K_CRUSHER_BOX, K_CRUSHER_SPARE), CRUSHER_LATENCY tics late.
// With another crusher close past it, the player may stop in the gap
// between them (NextCrusherStop): out from under this one by the time it
// gets there, slowing down to it (CRUSHER_STOP).
static boolean CrusherFits(k_vec2_t at, int r)
{
    int in = ExitPoint(r), out = CrusherExitPoint(CrusherPast(r));
    k_vec2_t ahead = path.points[SDL_min(status.target, in)];
    double length = Distance(at, ahead), speed = 0.0, enter, leave;
    k_pose_t pose;

    if (K_Map_GetPlayer(&pose) && length > 1e-6)
    {
        speed = SDL_max(0.0, (pose.momx * (ahead.x - at.x) + pose.momy * (ahead.y - at.y))
                             / length);
    }

    enter = K_Graph_RunTics(speed, SDL_max(0.0, RouteAlong(at, in) - K_CRUSHER_BOX));

    // Where the route stops under it: there, stopping, and back out the
    // way in from standing (E2M4: the yellow key in the middle of the
    // platform, 160 from its edges).
    if (CrusherPast(r) >= path.num_cells)
    {
        double there = RouteAlong(at, out);

        leave = K_Graph_RunTics(speed, there) + CRUSHER_STOP
              + K_Graph_RunTics(0.0, there - RouteAlong(at, in) + K_CRUSHER_BOX);
    }
    else
    {
        double stop = NextCrusherStop(at, CrusherPast(r));

        leave = K_Graph_RunTics(speed, RouteAlong(at, out) + K_CRUSHER_BOX);

        if (stop >= 0.0)
        {
            leave = SDL_max(leave, K_Graph_RunTics(speed, stop) + CRUSHER_STOP);
        }
    }

    return K_Graph_CrusherClear(action.sector, (int) enter + CRUSHER_LATENCY - 1,
                                (int) ceil(leave) + CRUSHER_LATENCY + K_CRUSHER_SPARE);
}

// In front of a crusher: once a run under it fits, the crossing reads open
// for the run (crusher_run) and the action is over; till then, to the spot
// and waiting there. Over a line that sets one going: to the spot past it;
// crossed, the action is over (UpdateAction), and the crusher, running,
// timed.
static boolean UpdateCrusher(k_vec2_t at, double speed, int r)
{
    k_inway_t found;
    boolean in_way;

    if (action.set_off)
    {
        if (action.tics > CRUSHER_TICS)
        {
            FailAction("could not step over the line");
            return false;
        }

        return true;
    }

    // Something in the way of the run: waited out at the spot.
    in_way = CrusherInWay(at, r, CRUSHER_AWAKE, &found);
    status.crusher_blocked = in_way;

    if (in_way && !action.in_way)
    {
        action.in_way_since = status.tics;
        K_Log(K_LOG_NAV, K_LOG_INFO, "the %s at (%.0f,%.0f) is in the way under the crusher "
              "(sector %d) at line %d - waiting at (%.0f,%.0f) till it is clear",
              InWayName(&found), found.at.x, found.at.y, action.sector, action.line,
              action.spot.x, action.spot.y);
    }
    else if (!in_way && action.in_way)
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "the way under the crusher (sector %d) clear after %.1f s",
              action.sector, (double) (status.tics - action.in_way_since) / TICRATE);
    }

    action.in_way = in_way;

    if (in_way && action.phase == PHASE_WAIT && ++action.blocked > CRUSHER_BLOCKED_TICS)
    {
        FailAction("something stays in the way under the crusher");
        return false;
    }

    if (!in_way && CrusherFits(at, r))
    {
        crusher_run = r;
        crusher_pushing = false;
        crusher_sector = action.sector;
        crusher_past = CrusherPast(r);
        crusher_exit = path.points[CrusherExitPoint(crusher_past)];
        crusher_since = status.tics;
        K_Log(K_LOG_NAV, K_LOG_INFO, "running under the crusher (sector %d) at line %d%s",
              action.sector, action.line, action.phase == PHASE_WAIT ? ", after waiting" : "");
        EndAction();
        return true;
    }

    if (action.phase == PHASE_APPROACH
     && ((Distance(at, action.spot) < SPOT_RADIUS && speed < 1.5)
         || action.tics > APPROACH_TICS))
    {
        SetPhase(PHASE_WAIT);
        K_Log(K_LOG_NAV, K_LOG_INFO, "waiting at (%.0f,%.0f) for the crusher (sector %d) at "
              "line %d to rise", action.spot.x, action.spot.y, action.sector, action.line);
    }
    else if (action.phase == PHASE_WAIT && action.tics - action.blocked > CRUSHER_TICS)
    {
        FailAction("the crusher never leaves time to run under it");
        return false;
    }

    return true;
}

static void StartRoute(void);
static boolean Replan(k_vec2_t at, const char *why);

// Whether backing out from under the crusher being run under still gets the
// player's box out before its ceiling comes down: stopping, at the braking
// tuning counts on, then back past where the run went in (K_CRUSHER_BOX),
// CRUSHER_LATENCY tics late. Not under it yet, it does.
static boolean BackFits(k_vec2_t at, double speed)
{
    double stop = speed * speed / (2.0 * tuning.braking), tics;

    if (!K_Graph_BoxUnderCrusher(at))
    {
        return true;
    }

    tics = speed / tuning.braking
         + K_Graph_RunTics(0.0, Distance(at, path.points[ExitPoint(crusher_run)]) + stop
                                + K_CRUSHER_BOX);
    return K_Graph_CrusherClear(crusher_sector, 0,
                                (int) ceil(tics) + CRUSHER_LATENCY + K_CRUSHER_SPARE);
}

// Something come into the way of the run under the crusher (CrusherInWay;
// found, or NULL for stuck under it): back to the spot it was waited for at,
// or would have been (CrusherSpot), and on from there once there
// (CRUSHER_BACK_*) - waiting for the way to clear. With the thing by that
// spot, the one before the crusher behind (run on into this one at speed).
static boolean StartCrusherBack(k_vec2_t at, const k_pose_t *pose, const k_inway_t *found)
{
    char text[K_LOG_LINE_LEN], why[96];
    int sector = crusher_sector, r = crusher_run;
    k_vec2_t spot = CrusherSpot(r);

    if (found != NULL && Distance(found->at, spot) < CRUSHER_BACK_CLEAR)
    {
        while (--r >= 0 && !(K_Graph_IsCrusher(RouteSector(r + 1))
                             && !K_Graph_IsCrusher(RouteSector(r))))
        {
        }

        spot = r >= 0 ? CrusherSpot(r) : spot;
    }

    if (found != NULL)
    {
        M_snprintf(why, sizeof(why), "the %s at (%.0f,%.0f) came into the way",
                   InWayName(found), found->at.x, found->at.y);
    }
    else
    {
        M_snprintf(why, sizeof(why), "stuck at (%.0f,%.0f)", at.x, at.y);
    }

    K_Path_Find(&path, at, pose->cell, spot);
    K_Path_Describe(&path, text, sizeof(text));

    if (path.result != K_PATH_FOUND)
    {
        K_Log(K_LOG_NAV, K_LOG_WARN, "under the crusher (sector %d), %s - no way back to "
              "(%.0f,%.0f): %s", sector, why, spot.x, spot.y, text);
        return Replan(at, why);
    }

    K_Log(K_LOG_NAV, K_LOG_INFO, "backing out from under the crusher (sector %d) to (%.0f,%.0f), "
          "%.0f units: %s - %s", sector, spot.x, spot.y, Distance(at, spot), why, text);
    ++status.replans;
    StartRoute();
    crusher_backing = true;
    crusher_back_to = spot;
    crusher_back_since = status.tics;
    status.crusher_blocked = true;
    return true;
}

// At the goal, or held off it within reach (spot): press, or shoot, the
// switch the player was sent to.
static void StartUseAction(k_vec2_t spot)
{
    const k_line_t *line = &K_Map_Get()->lines[status.goal_line];
    k_vec2_t middle = { (line->v1.x + line->v2.x) * 0.5, (line->v1.y + line->v2.y) * 0.5 };

    memset(&action, 0, sizeof(action));
    action.kind = status.goal_kind == K_GOAL_SHOOT_LINE ? K_ACTION_SHOOT : K_ACTION_USE;
    action.route_cell = -1;
    action.sector = -1;
    action.line = status.goal_line;
    action.a = line->v1;
    action.b = line->v2;
    action.spot = spot;
    action.face = atan2(middle.y - spot.y, middle.x - spot.x);
    action.start_tics = status.tics;
    action.press_tic = -2;

    status.action = action.kind;
    status.action_line = action.line;
    SetPhase(PHASE_AIM);

    K_Log(K_LOG_NAV, K_LOG_INFO, "%s the switch at line %d (%.0f,%.0f)",
          action.kind == K_ACTION_SHOOT ? "shooting" : "pressing", action.line,
          middle.x, middle.y);
}

// What a switch does is up to whoever sent the player (an exit ends the
// level); here, only a press that changed nothing is repeated.
static boolean UpdateUseAction(void)
{
    ++action.tics;

    // Its sector still on its way: wait at the switch, then press.
    if (action.phase == PHASE_AIM && LineBusy(action.line))
    {
        if (status.tics - action.start_tics > BUSY_TICS)
        {
            FailAction("what the switch moves stays busy");
            return false;
        }

        action.tics = 0;
        return true;
    }

    if (action.phase == PHASE_AIM && action.tics > AIM_TICS)
    {
        FailAction(action.kind == K_ACTION_SHOOT ? "could not shoot the line"
                                                 : "could not use the line");
        return false;
    }

    if (action.phase == PHASE_WAIT && gametic - action.press_tic > PRESS_TICS)
    {
        if (action.presses >= MAX_PRESSES)
        {
            FailAction(action.kind == K_ACTION_SHOOT ? "shooting the line does nothing"
                                                     : "using the line does nothing");
            return false;
        }

        SetPhase(PHASE_AIM);
    }

    return true;
}

static boolean Replan(k_vec2_t at, const char *why);
static boolean ShortOfLine(k_vec2_t at);

// Whether the lift the crossing out of route cell r leads onto, called
// down, has a way off at the bottom besides back where the player comes
// from: an open crossing out of its cell into a sector neither its own nor
// that one's - a lift set in a gap between two floors, walked through.
static boolean WayOffBelow(int r)
{
    const k_graph_t *graph = K_Graph_Get();
    int lift, from_sector, lift_sector, i, end;

    if (r < 0 || r + 1 >= path.num_cells)
    {
        return false;
    }

    lift = path.cells[r + 1];
    from_sector = RouteSector(r);
    lift_sector = RouteSector(r + 1);
    end = graph->first_link[lift] + graph->link_count[lift];

    for (i = graph->first_link[lift]; i < end; ++i)
    {
        const k_map_t *map = K_Map_Get();
        int sector = map->subsectors[map->cells[graph->links[i].neighbor].subsector].sector;

        if (sector != from_sector && sector != lift_sector
         && graph->portals[graph->links[i].portal].jump < 0
         && K_Graph_CanCross(graph->links[i].portal, lift) == K_CROSS_OPEN)
        {
            return true;
        }
    }

    return false;
}

// Whether the player is up against the line of a shut door or a raised lift
// that the route gets to further on, with its own sector's floor alone
// between: worked from here. The waypoint before it can lie on that very line,
// where the player's box cannot go while it is shut (Doom II MAP16: a sliver
// of floor along line 599, the way out of the BFG's closet, its waypoint 25
// units off - driven at for good, the lift never called).
static boolean HeldAtLine(k_vec2_t at, int r, k_crossing_t crossing)
{
    const k_portal_t *portal = &K_Graph_Get()->portals[path.portals[r]];
    int i;

    if (action.kind != K_ACTION_NONE)
    {
        return action.route_cell == r;
    }

    if ((crossing != K_CROSS_DOOR && crossing != K_CROSS_LIFT) || portal->line < 0
     || portal->jump >= 0
     || LineDistance(at, &K_Map_Get()->lines[portal->line]) > HELD_REACH)
    {
        return false;
    }

    for (i = SDL_max(status.route_cell, 0); i < r; ++i)
    {
        if (RouteSector(i) != RouteSector(r))
        {
            return false;
        }
    }

    return true;
}

// Works the door or lift at the next crossing that is not open, if the
// player has got to it. Returns false if the route was replaced or failed.
static boolean UpdateAction(k_vec2_t at, double speed)
{
    int r;
    k_crossing_t crossing;
    k_mover_t mover;
    double height;
    char why[96];

    if (action.kind == K_ACTION_USE || action.kind == K_ACTION_SHOOT)
    {
        return UpdateUseAction();
    }

    r = NextClosedCrossing();

    if (action.kind != K_ACTION_NONE && action.route_cell != r)
    {
        // The crossing it worked on is open now: done. (Or the player was
        // pushed back to an earlier one: start over there.) A lift called
        // down that has a way off at the bottom too (WayOffBelow) is boarded
        // with the route planned again as things are now: planned with it
        // up, the route could ride it back up onto the floors beside it,
        // where walking through at the bottom is the way (MUJDOOM MAP02: the
        // start's pit shut by a lift 16 thick; the bot rode it 3.3 s back up
        // onto the block tops round the pit, 72 high and narrow, and fought
        // the pack that came from there). Not any lift: planned again at the
        // bottom of Doom II MAP20's lift 33, the route took a jump off its
        // top instead of the way off it, 7 s slower.
        if (r < 0 || r > action.route_cell)
        {
            boolean lift = action.kind == K_ACTION_LIFT && WayOffBelow(action.route_cell);
            int sector = action.sector;

            FinishAction();

            if (lift)
            {
                M_snprintf(why, sizeof(why), "the lift (sector %d) is down", sector);
                return Replan(at, why);
            }
        }
        else
        {
            EndAction();
        }
    }

    if (r < 0)
    {
        return true;
    }

    crossing = CrossingOut(r);

    // A teleporter needs nothing but running over its line, once anything
    // it waits for is over (a ride up to it, Doom II MAP03), as long as it
    // still works: a one-shot one is used up once crossed.
    if (TeleportOut(r) && crossing == K_CROSS_TELEPORT)
    {
        if (action.kind != K_ACTION_NONE)
        {
            FinishAction();
        }

        return true;
    }

    if (TeleportOut(r) && (crossing == K_CROSS_OPEN || !K_Graph_Passable(crossing)))
    {
        EndAction();
        M_snprintf(why, sizeof(why), "the teleporter at line %d is %s%s",
                   K_Graph_Get()->portals[path.portals[r]].line,
                   crossing == K_CROSS_OPEN ? "used up" : "blocked: ",
                   crossing == K_CROSS_OPEN ? "" : K_Graph_CrossingName(crossing));
        return Replan(at, why);
    }

    if (status.target < ExitPoint(r) && !HeldAtLine(at, r, crossing))
    {
        return true;
    }

    // The way ahead closed since the route was planned, e.g. a door that
    // no longer opens high enough.
    if (!K_Graph_Passable(crossing))
    {
        EndAction();
        M_snprintf(why, sizeof(why), "%s ahead at (%.0f,%.0f)",
                   K_Graph_CrossingName(crossing), path.points[status.target].x,
                   path.points[status.target].y);
        return Replan(at, why);
    }

    // A ride up to a shut door (K_Graph_Passable takes it open at the top):
    // up there, the ride is over and the door is worked (E2M5: lift 199 up
    // to door 1115 at its far end, waited on 9 s until "the lift does not
    // rise").
    if (action.kind == K_ACTION_RIDE && crossing == K_CROSS_DOOR)
    {
        FinishAction();
    }

    if (action.kind == K_ACTION_NONE)
    {
        StartAction(crossing, r);
    }

    ++action.tics;
    height = PlaneHeight();
    action.still = height != action.height ? 0 : action.still + 1;
    action.height = height;
    mover = K_Graph_SectorMover(action.sector);

    // A lift that turns straight back down while the player rides it,
    // before it can get off (at the top, a lift stops or waits first):
    // something the map does not show is in its way, a monster at its edge
    // or a barrel. Never given up on: the route is planned again with that
    // lift dearer, so it goes another way if one is worth it, and else
    // rides again, however often the lift turns.
    if (action.kind == K_ACTION_RIDE && action.mover == K_MOVER_UP
     && mover == K_MOVER_DOWN)
    {
        M_snprintf(why, sizeof(why), "the lift (sector %d) turned back at %.0f, short of "
                   "the way off (%d so far)", action.sector, height,
                   K_Graph_LiftTurnedBack(action.sector));
        EndAction();
        return Replan(at, why);
    }

    action.mover = mover;

    if (action.kind == K_ACTION_CRUSHER)
    {
        return UpdateCrusher(at, speed, r);
    }

    switch (action.phase)
    {
        case PHASE_APPROACH:
            if (Distance(at, action.spot) < SPOT_RADIUS && speed < 1.5)
            {
                SetPhase(action.kind == K_ACTION_RIDE ? PHASE_WAIT : PHASE_AIM);
            }
            else if (action.tics > APPROACH_TICS)
            {
                // Somewhere near is good enough: the spot may be in a wall.
                SetPhase(action.kind == K_ACTION_RIDE ? PHASE_WAIT : PHASE_AIM);
            }
            break;

        case PHASE_AIM:
            // Already moving the right way: no press needed (Act presses
            // only when it is worth it).
            if ((action.kind == K_ACTION_DOOR
              && (mover == K_MOVER_UP || mover == K_MOVER_WAITING
                  || K_Graph_TimerDoor(action.sector) >= 0.0))
             || (action.kind == K_ACTION_LIFT && mover != K_MOVER_NONE))
            {
                SetPhase(PHASE_WAIT);
            }
            else if (action.tics > AIM_TICS)
            {
                FailAction("could not use the line");
                return false;
            }
            break;

        case PHASE_WAIT:
            // A door shut on a timer: waited for, however long it stands -
            // and that is no stall once it moves (E1M6: 6 s stood still,
            // the door "stopped short" the tic it began to open).
            if (action.kind == K_ACTION_DOOR && K_Graph_TimerDoor(action.sector) >= 0.0)
            {
                action.still = 0;
                break;
            }

            if (action.kind == K_ACTION_DOOR && mover == K_MOVER_DOWN)
            {
                // Closing before the player got through: pressing again
                // reopens it.
                SetPhase(PHASE_AIM);
            }
            else if (action.kind != K_ACTION_RIDE && mover == K_MOVER_NONE
                  && gametic - action.press_tic > PRESS_TICS)
            {
                // Nothing moves: the press missed, or a lift went back up
                // before the player stepped on.
                if (action.presses >= MAX_PRESSES)
                {
                    FailAction("using the line does nothing");
                    return false;
                }

                SetPhase(PHASE_AIM);
            }
            else if (action.still > STALL_TICS)
            {
                FailAction(action.kind == K_ACTION_DOOR ? "the door stopped short"
                         : action.kind == K_ACTION_LIFT ? "the lift does not come down"
                         : "the lift does not rise");
                return false;
            }
            break;
    }

    return true;
}

//
// Following the route
//

// For a cell off the route but one open step from it (e.g. a corner cut
// through a neighbouring cell): the position of that route cell, or -1.
static int RouteNeighbor(int cell)
{
    const k_graph_t *graph = K_Graph_Get();
    int i, end = graph->first_link[cell] + graph->link_count[cell];

    for (i = graph->first_link[cell]; i < end; ++i)
    {
        int r = RouteIndex(graph->links[i].neighbor);

        if (r >= 0 && K_Graph_CanCross(graph->links[i].portal, cell) == K_CROSS_OPEN)
        {
            return r;
        }
    }

    return -1;
}

// Whether a crossing from one cell into a neighbouring one is open.
static boolean OpenTo(int cell, int to)
{
    const k_graph_t *graph = K_Graph_Get();
    int i, end = graph->first_link[cell] + graph->link_count[cell];

    for (i = graph->first_link[cell]; i < end; ++i)
    {
        if (graph->links[i].neighbor == to
         && K_Graph_CanCross(graph->links[i].portal, cell) == K_CROSS_OPEN)
        {
            return true;
        }
    }

    return false;
}

static double CellFloor(int cell)
{
    return K_Map_CellFloor(cell);
}

// Whether the route turns by more than CAREFUL_TURN at point k, neither the
// first nor the last.
static boolean TurnsAt(int k)
{
    k_vec2_t a = path.points[k - 1], b = path.points[k], c = path.points[k + 1];
    double in = Distance(a, b), out = Distance(b, c);

    return in > 1e-6 && out > 1e-6
        && ((b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y)) / (in * out)
           < cos(CAREFUL_TURN * K_PI / 180.0);
}

// Which route points to take carefully: near an edge, where the route
// turns or steps down, a jump's run-up start it turns into, and the corners
// within JUMP_APPROACH before one (JUMP_START_SPEED). The edge is judged
// from the floor before the point.
static void MarkCareful(void)
{
    double back;
    int k, j;

    if (path.num_points > careful_capacity)
    {
        careful_capacity = path.num_points * 2;
        careful = realloc(careful, careful_capacity);
    }

    memset(careful, 0, path.num_points);

    for (k = 1; k < path.num_points - 1; ++k)
    {
        double before = CellFloor(path.cells[path.leg_cells[k - 1]]);
        double after = CellFloor(path.cells[path.leg_cells[k]]);

        if (path.legs[k] == K_LEG_JUMP && path.legs[k - 1] == K_LEG_WALK)
        {
            careful[k] = TurnsAt(k);
            back = 0.0;

            for (j = k - 1; j >= 1 && path.legs[j] == K_LEG_WALK && path.legs[j - 1] == K_LEG_WALK;
                 --j)
            {
                back += Distance(path.points[j], path.points[j + 1]);

                if (back >= JUMP_APPROACH)
                {
                    break;
                }

                careful[j] |= TurnsAt(j);
            }

            continue;
        }

        if (path.legs[k] != K_LEG_WALK || path.legs[k - 1] != K_LEG_WALK
         || (!TurnsAt(k) && after >= before))
        {
            continue;
        }

        careful[k] = K_Graph_DropDistance(path.points[k], before, CAREFUL_REACH) < CAREFUL_REACH;
    }
}

static void StartRoute(void)
{
    MarkCareful();
    dry_point = -1;
    jump_hold = -1;
    jump_run_anyway = -1;
    jump_brakes = 0;
    crusher_run = -1;
    crusher_backing = false;
    status.crusher_blocked = false;
    spare_item = -1;
    unstick_tics = 0;
    wiggling = false;
    escaping = false;
    status.target = 1;
    status.route_cell = 0;
    status.remaining = path.length;
    history_count = 0;
    history_next = 0;
    jump_phase = JUMP_NONE;
    EndAction();
}

// A new route from where the player is. Returns false (and fails) if
// there is none.
static boolean Replan(k_vec2_t at, const char *why)
{
    char text[K_LOG_LINE_LEN];
    char problem[sizeof(status.problem)];
    k_pose_t pose;

    ++status.replans;
    K_Path_Find(&path, at, K_Map_GetPlayer(&pose) ? pose.cell : -1, goal);
    K_Path_Describe(&path, text, sizeof(text));

    if (path.result != K_PATH_FOUND)
    {
        K_Log(K_LOG_NAV, K_LOG_WARN, "%s - no path: %s", why, text);
        M_snprintf(problem, sizeof(problem), "no path: %s", text);
        Fail(problem);
        status.blocked = path.result == K_PATH_BLOCKED;
        return false;
    }

    K_Log(K_LOG_NAV, K_LOG_INFO, "%s - replanned: %s", why, text);
    StartRoute();
    return true;
}

// Off the route round a corner from the way on (Progress): whether to plan
// again, `why` the line for it. Planned so to the same waypoint more than
// CORNER_FREE times more, each within CORNER_AGAIN of the last, the leg to it
// is no way from here, and the plans from the cells beside it make it every
// time: the crossing into the cell that leg lies in is avoided (K_Path_Avoid,
// AVOID_TICS) first; after CORNER_TRIES such, no more plans for that
// waypoint - the player drives on at it, the engine sliding it along the
// wall, the stuck checks behind (MUJDOOM MAP01: from the door recess at
// (-880,496) up a strip 16 wide to line 1043, by a wall's end at (-896,576)
// the player's box cannot pass - round it through the pillar beside,
// lowered, is the way - 4 plans a second, up to 3 minutes). Two in a row
// are a slide round one corner (Doom II MAP14, by lift 392: acted on, the
// lift was called from its other line, 2.7 s later).
#define CORNER_AGAIN (2 * TICRATE)
#define CORNER_FREE 2
#define CORNER_TRIES 3

static k_vec2_t corner_aim;
static int corner_tic;
static int corner_tries;

static boolean CornerReplan(k_vec2_t at, int cell, char *why, size_t size)
{
    k_vec2_t aim = RouteAim();
    boolean again = leveltime - corner_tic < CORNER_AGAIN && Distance(aim, corner_aim) < 1.0;
    int leg = status.target > 0 ? path.leg_cells[status.target - 1] : 0;

    corner_tries = again ? corner_tries + 1 : 0;
    corner_aim = aim;
    corner_tic = leveltime;

    if (corner_tries >= CORNER_FREE + CORNER_TRIES)
    {
        if (corner_tries == CORNER_FREE + CORNER_TRIES)
        {
            K_Log(K_LOG_NAV, K_LOG_INFO, "off the route at (%.0f,%.0f), round a corner from the "
                  "way on - planned %d times to (%.0f,%.0f) to no end: on at it as it is",
                  at.x, at.y, corner_tries, aim.x, aim.y);
        }

        return false;
    }

    M_snprintf(why, size, "off the route in cell %d at (%.0f,%.0f), round a corner from the "
               "way on", cell, at.x, at.y);

    if (corner_tries >= CORNER_FREE && leg > 0 && leg < path.num_cells)
    {
        K_Path_Avoid(path.portals[leg - 1], path.cells[leg - 1], AVOID_TICS);
        M_snprintf(why + strlen(why), size - strlen(why), " again to (%.0f,%.0f) - the crossing "
                   "into cell %d avoided for %d s", aim.x, aim.y, path.cells[leg],
                   AVOID_TICS / TICRATE);
    }

    return true;
}

// Moves the target along as the player goes, by the cell it stands on.
// Returns false if the route was replaced or failed. Off the route but
// next to it, the player carries on; teleported, it goes on from that
// route cell (the route cell it was in is far away), else it replans - but
// teleported where the route did not lead a second time, it fails
// (STRAY_TELEPORTS).
// Running a jump, it crosses cells off the route, or earlier on it (the
// rest of the run-up's floor, the gap), until it lands: only getting on,
// on the ground, counts (Doom II MAP24: a run-up across an earlier route
// cell turned the player back from the edge; flying over a later one, the
// corner after the landing was cut, straight over the nukage). On the
// ground more than a step below the floor it lands on, it is down in the
// gap: it missed. A step at a walk starts lower than that, up crates one at
// a time (k_jump.h: thrust): missed once below the floor it starts on. So
// can a long run-up, over steps: short of the edge, only more than a step
// below its start is a miss (MAP21: a run-up from 48 below the landing, taken
// for a miss on its first step, 11 times a second).
static boolean Progress(k_vec2_t at, const k_pose_t *pose, boolean teleported)
{
    int cell = pose->cell;
    int r = RouteIndex(cell);
    int limit;
    char why[160];

    if ((r <= status.route_cell || !pose->onground) && OnJump(status.target))
    {
        const k_jump_t *jump = LegJump(status.target - 1);
        double landing = CellFloor(path.cells[path.leg_cells[status.target - 1]]);
        double low = jump != NULL && jump->thrust < 1.0 ? jump->from_floor - 1.0
                                                       : landing - MAX_CLIMB;

        if (jump != NULL && jump->thrust >= 1.0
         && (at.x - jump->edge.x) * jump->dir.x + (at.y - jump->edge.y) * jump->dir.y < 0.0)
        {
            low = SDL_min(low, CellFloor(jump->from_cell) - MAX_CLIMB);
        }

        if (pose->onground && pose->floor < low)
        {
            int index = LegJumpIndex(status.target - 1);
            int barred = index >= 0 ? K_Jump_Missed(index) : 0;

            if (barred > 0)
            {
                K_Log(K_LOG_NAV, K_LOG_WARN, "LOOP: the jump to (%.0f,%.0f) missed again and "
                      "again - no way for %d s", jump->land.x, jump->land.y, barred / TICRATE);
            }

            M_snprintf(why, sizeof(why), "missed the jump: down at (%.0f,%.0f), %.0f below",
                       at.x, at.y, landing - pose->floor);
            return Replan(at, why);
        }

        return true;
    }

    // The move that crosses a teleport line goes on from the destination
    // (P_XYMovement moves in steps), so at speed the player lands a few
    // units past it, possibly in the next cell.
    if (r < 0 && teleported && cell >= 0)
    {
        r = RouteNeighbor(cell);
    }

    if (teleported && cell >= 0 && (r < 0 || r <= status.route_cell)
     && ++stray_teleports >= STRAY_TELEPORTS)
    {
        M_snprintf(why, sizeof(why), "teleported off the way %d times, to (%.0f,%.0f) now",
                   stray_teleports, at.x, at.y);
        K_Log(K_LOG_NAV, K_LOG_WARN, "%s", why);
        Fail(why);
        return false;
    }

    if (r > status.route_cell)
    {
        // Further along (perhaps having cut a corner): never back.
        status.target = SDL_max(status.target, FirstPointIn(r));
        status.route_cell = r;
    }
    else if (r >= 0 && r < status.route_cell
          && !OpenTo(cell, path.cells[status.route_cell]))
    {
        // Pushed back: drive out of this cell again. Not if it only slipped
        // into an earlier route cell lying alongside, and can walk straight
        // on into the route cell it was in (Doom II MAP26: a sliver along a
        // ledge's edge beside two later route cells, where the bot turned
        // back 150 units for a drift of a unit or two).
        K_Log(K_LOG_NAV, K_LOG_INFO, "back in route cell %d of %d at (%.0f,%.0f) - "
              "going on from there", r, path.num_cells, at.x, at.y);
        status.target = FirstPointIn(r);
        status.route_cell = r;
    }
    else if (r < 0 && cell >= 0 && (teleported || RouteNeighbor(cell) < 0))
    {
        M_snprintf(why, sizeof(why), "off the route in cell %d at (%.0f,%.0f)",
                   cell, at.x, at.y);
        return Replan(at, why);
    }
    else if (r < 0 && cell >= 0 && !StraightClear(at, RouteAim())
          && CornerReplan(at, cell, why, sizeof(why)))
    {
        // Slipped into a cell beside the route, round a corner from the
        // target (E3M3: planned from just past the portal off a stair, the
        // player slid back onto the stair, and drove at the next waypoint
        // through the corner of the pillar beside the portal).
        return Replan(at, why);
    }

    // Out from under the crusher, its box too.
    if (crusher_run >= 0 && status.route_cell >= crusher_past
     && Distance(at, crusher_exit) > K_CRUSHER_BOX)
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "out from under the crusher (sector %d) after %.1f s",
              crusher_sector, (double) (status.tics - crusher_since) / TICRATE);
        crusher_run = -1;
    }

    limit = TargetLimit();

    // Past a spare item gone round (PassSpare): past the waypoints by it too.
    if (spare_item >= 0 && spare_stage >= 2 && status.target < spare_end && spare_end <= limit)
    {
        status.target = spare_end;
    }

    while (status.target < limit
        && Distance(at, path.points[status.target]) < AdvanceRadius(status.target)
        && CanAdvance(at, status.target))
    {
        ++status.target;
    }

    return true;
}

// Whether the floor the player stands on is sinking (Doom II MAP08's
// pillars).
static boolean Sinking(const k_pose_t *pose)
{
    const k_map_t *map = K_Map_Get();

    return pose->cell >= 0
        && K_Graph_FloorSinking(map->subsectors[map->cells[pose->cell].subsector].sector);
}

// Whether the floor the route goes on to next is sinking, the player not on
// it yet: over a gap narrower than its box, it still stands on the ledge
// before it (Doom II MAP08, onto the first pillar).
static boolean SinkingNext(const k_pose_t *pose)
{
    int r;

    if (Sinking(pose))
    {
        return false;
    }

    for (r = SDL_max(status.route_cell, 0); r <= status.route_cell + 1 && r < path.num_cells; ++r)
    {
        if (K_Graph_FloorSinking(RouteSector(r))
         && fabs(CellFloor(path.cells[r]) - pose->floor) <= MAX_CLIMB)
        {
            return true;
        }
    }

    return false;
}

// Landed: stop first, unless the floor is sinking, when stopping would
// leave the next jump too high to make.
static void Settle(const k_pose_t *pose)
{
    jump_phase = Sinking(pose) || SinkingNext(pose) ? JUMP_NONE : JUMP_SETTLE;
    settle_tics = 0;
}

// Whether the player is past the touchdown of the jump it is on, on the floor
// it lands on, in a cell off the route (Doom II MAP20: off the lift, round the
// corner onto the ring, 9 units of gap; run on along the jump's line into the
// outer wall, and along that, a unit a tic, in the Cyberdemon's sight).
static boolean PastTouchdown(const k_pose_t *pose, k_vec2_t at)
{
    k_vec2_t from = path.points[status.target - 1], to = path.points[status.target];
    double dx = to.x - from.x, dy = to.y - from.y;

    return pose->onground
        && fabs(pose->floor - CellFloor(path.cells[path.leg_cells[status.target - 1]])) <= 1.0
        && (at.x - to.x) * dx + (at.y - to.y) * dy > 0.0;
}

// A jump's run-up, takeoff, landing and stop, in the log. Off the ground
// over a floor more than a step below the run-up's is the takeoff; a step
// down on the way is still the run-up (Doom II MAP20: the walkway down to
// the edge). Touching down ends the flight: the target moves on, and the
// player stops first. A step across a gap narrower than the player never
// leaves the ground: it ends when the target moves past the touchdown,
// or the player is past that (PastTouchdown).
static void TrackJump(const k_pose_t *pose, k_vec2_t at)
{
    // Waiting for a lift to bring the jump back is no part of it.
    if (action.kind != K_ACTION_NONE)
    {
        return;
    }

    switch (jump_phase)
    {
        case JUMP_NONE:
            if (OnJump(status.target))
            {
                const k_jump_t *jump = LegJump(status.target - 1);

                K_Log(K_LOG_NAV, K_LOG_INFO, "running up for the %sjump to (%.0f,%.0f)",
                      jump != NULL && jump->hard ? "long " : "",
                      path.points[status.target].x, path.points[status.target].y);
                jump_phase = JUMP_RUNUP;
                runup_floor = pose->floor;
            }
            break;

        case JUMP_RUNUP:
            if (!OnJump(status.target))
            {
                Settle(pose);
            }
            else if (PastTouchdown(pose, at))
            {
                int index = LegJumpIndex(status.target - 1);

                K_Log(K_LOG_NAV, K_LOG_INFO, "over the gap at (%.0f,%.0f), past (%.0f,%.0f)",
                      at.x, at.y, path.points[status.target].x, path.points[status.target].y);

                if (index >= 0)
                {
                    K_Jump_Landed(index);
                }

                ++status.target;
                Settle(pose);
            }
            else if (pose->onground)
            {
                runup_floor = pose->floor;
            }
            else if (pose->floor < runup_floor - MAX_CLIMB)
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "off the edge at (%.0f,%.0f) at %.1f units a tic",
                      at.x, at.y, status.speed);
                jump_phase = JUMP_AIR;
            }
            break;

        case JUMP_AIR:
            if (pose->onground && OnJump(status.target)
             && (fabs(pose->floor - CellFloor(path.cells[path.leg_cells[status.target - 1]])) > 1.0
              || Distance(at, path.points[status.target]) > LANDING_REACH))
            {
                break;
            }

            if (pose->onground)
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "landed at (%.0f,%.0f), floor %.0f, at %.1f "
                      "units a tic%s", at.x, at.y, pose->floor, status.speed,
                      Sinking(pose) ? " - the floor is sinking, running on" : "");

                if (OnJump(status.target))
                {
                    int index = LegJumpIndex(status.target - 1);

                    if (index >= 0)
                    {
                        K_Jump_Landed(index);
                    }

                    ++status.target;
                }

                Settle(pose);
            }
            break;

        case JUMP_SETTLE:
            if (status.speed < SETTLE_SPEED || ++settle_tics > SETTLE_TICS)
            {
                jump_phase = JUMP_NONE;
            }
            break;
    }
}

static boolean CellHurts(int cell)
{
    const k_map_t *map = K_Map_Get();

    return K_Map_FloorDamage(map->subsectors[map->cells[cell].subsector].sector) > 0.0;
}

// A cheap hash for stepping aside: the same game gives the same steps, but
// for salt (k_salt.h).
static unsigned int Hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// Whether the player can step to a point: floor within a step of its own,
// clear of walls and solid things, not by an edge it could slip off, not a
// floor that hurts unless it stands on one already.
static boolean Steppable(k_vec2_t at, double floor, boolean hurts)
{
    k_vec2_t min = { at.x - STAND_CLEARANCE, at.y - STAND_CLEARANCE };
    k_vec2_t max = { at.x + STAND_CLEARANCE, at.y + STAND_CLEARANCE };
    int cell = K_Map_CellAt(at.x, at.y);
    int blocks[1];

    return cell >= 0 && K_Map_CellBlock(cell) < 0
        && fabs(K_Map_CellFloor(cell) - floor) <= MAX_CLIMB
        && K_Graph_Clearance(at, STAND_CLEARANCE) >= STAND_CLEARANCE
        && K_Graph_DropDistance(at, K_Map_CellFloor(cell), STAND_CLEARANCE + 8.0)
           >= STAND_CLEARANCE + 8.0
        && K_Map_BlocksNear(min, max, blocks, 1) == 0
        && (hurts || !CellHurts(cell));
}

// Stuck on the way to the route's target: a way to step aside, or back,
// that is clear; tried in an order the hash picks. Returns false if none is.
static boolean ChooseUnstick(k_vec2_t at, const k_pose_t *pose)
{
    static const double turns[] = { 90.0, -90.0, 45.0, -45.0, 135.0, -135.0, 180.0 };
    k_vec2_t to = path.points[SDL_min(status.target, path.num_points - 1)];
    double ahead = atan2(to.y - at.y, to.x - at.x);
    boolean hurts = pose->cell >= 0 && CellHurts(pose->cell);
    unsigned int first = Hash(K_Salt_Mix((unsigned int) leveltime * 31u + status.stuck));
    int i;

    for (i = 0; i < arrlen(turns); ++i)
    {
        double angle = ahead + turns[(first + i) % arrlen(turns)] * K_PI / 180.0;
        k_vec2_t dir = { cos(angle), sin(angle) };
        k_vec2_t near = { at.x + dir.x * UNSTICK_LOOK * 0.5, at.y + dir.y * UNSTICK_LOOK * 0.5 };
        k_vec2_t far = { at.x + dir.x * UNSTICK_LOOK, at.y + dir.y * UNSTICK_LOOK };

        if (Steppable(near, pose->floor, hurts) && Steppable(far, pose->floor, hurts))
        {
            unstick_dir = dir;
            return true;
        }
    }

    return false;
}

// Whether the player has hardly moved over the last STUCK_TICS tics.
static boolean Stuck(k_vec2_t at)
{
    k_vec2_t then = history[history_next];

    history[history_next] = at;
    history_next = (history_next + 1) % STUCK_TICS;

    if (history_count < STUCK_TICS)
    {
        ++history_count;
        return false;
    }

    return Distance(at, then) < STUCK_DISTANCE;
}

static double Remaining(k_vec2_t at)
{
    double remaining = Distance(at, path.points[status.target]);
    int k;

    for (k = status.target; k < path.num_points - 1; ++k)
    {
        if (path.legs[k] != K_LEG_TELEPORT)
        {
            remaining += Distance(path.points[k], path.points[k + 1]);
        }
    }

    return remaining;
}

// How long the way from route point `from` to `to` takes at the most, as
// waiting dry times it (DRY_SPEED).
static double TravelTics(int from, int to)
{
    double tics = 0.0;
    int k;

    for (k = from; k < to; ++k)
    {
        double fall = CellFloor(path.cells[path.leg_cells[k - 1]])
                    - CellFloor(path.cells[path.leg_cells[k]]);

        tics += Distance(path.points[k], path.points[k + 1]) / DRY_SPEED;

        if (fall > MAX_CLIMB)
        {
            tics += sqrt(2.0 * fall) + 1.0;
        }
    }

    return tics;
}

// Whether the player waits dry, and where (dry_point): the first crossing
// ahead that is not open opens by itself (K_Graph_OpensByItself), the cell
// in front of it hurts, and so do the route cells back to the last dry one,
// the player's or one ahead, walked from there; and the wait outlasts the
// way there by DRY_MARGIN (to start, by DRY_SAVING more). Doom II MAP20:
// after line 557 the bot dropped off the walkway into the blood in front of
// floor 26, and stood there 10 s while it came down. Judged again every
// tic: where the player has to run for it at once, through the floor that
// hurts, to get there in time, it never waits.
static void UpdateDry(void)
{
    const k_graph_t *graph = K_Graph_Get();
    int was = dry_point;
    int r = NextClosedCrossing();
    int start = SDL_max(status.route_cell, 0);
    double wait = 0.0, travel = 0.0;
    int d, k, point, exit_point;

    dry_point = -1;

    if (r >= 0 && action.kind == K_ACTION_NONE && jump_phase == JUMP_NONE
     && !TeleportOut(r) && CellHurts(path.cells[r])
     && K_Graph_OpensByItself(path.portals[r], path.cells[r]))
    {
        for (d = r - 1; d >= start && CellHurts(path.cells[d]); --d)
        {
        }

        point = d >= start ? ExitPoint(d) : 0;
        exit_point = ExitPoint(r);

        for (k = point - 1; k >= 0 && k < exit_point && path.legs[k] == K_LEG_WALK; ++k)
        {
        }

        if (point >= 1 && k == exit_point)
        {
            dry_back = SDL_min(DRY_BACK,
                               0.5 * Distance(path.points[point - 1], path.points[point]));
            wait = K_Graph_CrossingWait(path.portals[r], path.cells[r], NULL);
            travel = TravelTics(point, exit_point) + dry_back / DRY_SPEED;

            if (wait > travel + DRY_MARGIN + (was == point ? 0.0 : DRY_SAVING))
            {
                dry_point = point;
            }
        }
    }

    if (dry_point >= 0 && was != dry_point)
    {
        k_vec2_t spot = DrySpot();

        dry_since = status.tics;
        K_Log(K_LOG_NAV, K_LOG_INFO, "waiting at (%.0f,%.0f), off the floor that hurts "
              "ahead, for the %s at line %d: open in %.1f s, %.1f s away", spot.x, spot.y,
              CrossingOut(r) == K_CROSS_DOOR ? "door" : "lift",
              graph->portals[path.portals[r]].line, wait / TICRATE, travel / TICRATE);
    }
    else if (dry_point < 0 && was >= 0)
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "going on after waiting dry %.1f s",
              (double) (status.tics - dry_since) / TICRATE);
    }
}

// Whether the player waits for a jump's way to clear, and where (jump_hold):
// the first leg ahead that is not walked, short of anything else that stops
// the target, is a jump whose run-up starts within JUMP_HOLD_REACH, and a
// monster is in its way (JUMP_HOLD_MOST). Judged again every tic until the
// run-up begins, and on during it, while it can still be broken off
// (JUMP_BRAKE_ROOM): the target back to the run-up's start, waited at.
static void UpdateJumpHold(k_vec2_t at)
{
    const k_graph_t *graph = K_Graph_Get();
    int was = jump_hold;
    int jump = -1, limit, k;
    k_vec2_t monster;

    jump_hold = -1;
    limit = TargetLimit();

    if (action.kind == K_ACTION_NONE && jump_phase == JUMP_RUNUP && OnJump(status.target)
     && jump_brakes < JUMP_BRAKES_MOST)
    {
        const k_jump_t *j;

        k = status.target - 1;
        jump = graph->portals[path.portals[path.leg_cells[k] - 1]].jump;
        j = jump >= 0 ? K_Jump_Get(jump) : NULL;

        if (j != NULL && jump != jump_run_anyway
         && (j->edge.x - at.x) * j->dir.x + (j->edge.y - at.y) * j->dir.y > JUMP_BRAKE_ROOM
         && K_Jump_InTheWay(jump, at, &monster))
        {
            K_Log(K_LOG_NAV, K_LOG_INFO, "breaking off the run-up for the jump to (%.0f,%.0f): a "
                  "monster at (%.0f,%.0f) came into its way", path.points[k + 1].x,
                  path.points[k + 1].y, monster.x, monster.y);
            ++jump_brakes;
            status.target = k;
            jump_phase = JUMP_NONE;
            jump_hold = k;

            // Come back to from beyond it: stopped at, as one turned into.
            careful[k] = true;
        }
    }

    if (action.kind == K_ACTION_NONE && jump_phase == JUMP_NONE && !OnJump(status.target))
    {
        for (k = SDL_max(status.target, 0); k < limit && path.legs[k] == K_LEG_WALK; ++k)
        {
        }

        if (k < limit && path.legs[k] == K_LEG_JUMP
         && Distance(at, path.points[k]) < JUMP_HOLD_REACH)
        {
            jump = graph->portals[path.portals[path.leg_cells[k] - 1]].jump;

            if (jump >= 0 && jump != jump_run_anyway
             && K_Jump_InTheWay(jump, K_Jump_Get(jump)->start, &monster))
            {
                jump_hold = k;
            }
        }
    }

    if (jump_hold >= 0 && was != jump_hold)
    {
        jump_hold_since = status.tics;
        jump_hold_health = K_Map_PlayerHealth();
        K_Log(K_LOG_NAV, K_LOG_INFO, "waiting at (%.0f,%.0f) for the jump to (%.0f,%.0f): a "
              "monster at (%.0f,%.0f) is in its way", path.points[k].x, path.points[k].y,
              path.points[k + 1].x, path.points[k + 1].y, monster.x, monster.y);
    }
    else if (jump_hold >= 0 && (status.tics - jump_hold_since >= JUMP_HOLD_MOST
                                || K_Map_PlayerHealth() < jump_hold_health))
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "running the jump all the same - a monster at (%.0f,%.0f) "
              "still in its way %s %.1f s", monster.x, monster.y,
              K_Map_PlayerHealth() < jump_hold_health ? "and the player hurt, after" : "after",
              (double) (status.tics - jump_hold_since) / TICRATE);
        jump_run_anyway = jump;
        jump_hold = -1;
    }
    else if (jump_hold < 0 && was >= 0)
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "going on after waiting %.1f s for the jump's way to clear",
              (double) (status.tics - jump_hold_since) / TICRATE);
    }
}

// What to do for getting stuck at `at` (STUCK_SPOT): the first time there a
// step aside (1), each time after one step on from the last - a wiggle (2),
// a spot gone to first (3), a wiggle again.
static int StuckLevel(k_vec2_t at)
{
    if (stuck_level > 0 && leveltime - stuck_last <= STUCK_MEMORY
     && Distance(at, stuck_spot) < STUCK_SPOT)
    {
        stuck_level = stuck_level >= 3 ? 2 : stuck_level + 1;
    }
    else
    {
        stuck_level = 1;
        stuck_first = leveltime;
    }

    stuck_spot = at;
    stuck_last = leveltime;
    return stuck_level;
}

// The way of a wiggle's try: WIGGLE_WAYS round from the way ahead, in the
// order the hash picks.
static k_vec2_t WiggleDir(int index)
{
    double angle = wiggle_ahead
                 + ((wiggle_first + (unsigned int) index) % WIGGLE_WAYS) * 2.0 * K_PI / WIGGLE_WAYS;
    k_vec2_t dir = { cos(angle), sin(angle) };

    return dir;
}

// The next way for this pass of the wiggle, from wiggle_index on: in the
// first one off floors that hurt, in the second one onto them (all in the
// first, begun on such a floor). Returns false when the pass has none left.
static boolean NextWiggle(k_vec2_t at)
{
    for (; wiggle_index < WIGGLE_WAYS; ++wiggle_index)
    {
        k_vec2_t dir = WiggleDir(wiggle_index);
        int cell = K_Map_CellAt(at.x + dir.x * UNSTICK_LOOK, at.y + dir.y * UNSTICK_LOOK);
        boolean wet = !wiggle_on_wet && cell >= 0 && CellHurts(cell);

        if (wet == (wiggle_pass == 1))
        {
            wiggle_dir = dir;
            wiggle_from = at;
            wiggle_tics = 0;
            return true;
        }
    }

    return false;
}

static boolean ClearOfBlocks(double x, double y);

// A spot to go to first (ESCAPE_NEAR to ESCAPE_FAR off, ESCAPE_WAYS round in
// rings ESCAPE_RING apart): one the player fits at clear of solid things,
// with a route there no more than twice as long as the crow flies; the
// cheapest by that way, the health its floors take and the monsters about
// it (HEALTH_WAY each), and what the hash adds (ESCAPE_JITTER). Returns false
// if there is none.
static boolean EscapeSpot(k_vec2_t at, const k_pose_t *pose, k_vec2_t *spot)
{
    static k_path_t probe;
    unsigned int seed = Hash(K_Salt_Mix((unsigned int) leveltime * 13u + 7u));
    double best = 1e30, radius, boss;
    int i, n = 0;

    for (radius = ESCAPE_NEAR; radius <= ESCAPE_FAR; radius += ESCAPE_RING)
    {
        for (i = 0; i < ESCAPE_WAYS; ++i, ++n)
        {
            double angle = (i + (seed % 64) / 64.0) * 2.0 * K_PI / ESCAPE_WAYS;
            k_vec2_t to = { at.x + cos(angle) * radius, at.y + sin(angle) * radius };
            int cell = K_Map_CellAt(to.x, to.y);
            double cost;

            if (cell < 0 || K_Graph_Clearance(to, STAND_CLEARANCE) < STAND_CLEARANCE
             || !ClearOfBlocks(to.x, to.y))
            {
                continue;
            }

            K_Path_Find(&probe, at, pose->cell, to);

            if (probe.result != K_PATH_FOUND || probe.length > 2.0 * radius)
            {
                continue;
            }

            cost = probe.length
                 + (probe.damage + K_Combat_Danger(to.x, to.y, CellFloor(cell), &boss, NULL))
                   * HEALTH_WAY
                 + (Hash(seed + (unsigned int) n) % 1024) / 1024.0 * ESCAPE_JITTER;

            if (cost < best)
            {
                best = cost;
                *spot = to;
            }
        }
    }

    return best < 1e30;
}

// No wiggle took the player off, or it got stuck there again: the crossing
// the route was making avoided a while (AVOID_TICS), and a spot gone to
// first (EscapeSpot) - or the route planned again round that crossing, with
// none. `why` is the stuck line.
static void StartEscape(k_vec2_t at, const k_pose_t *pose, const char *why)
{
    char text[K_LOG_LINE_LEN], avoided[96] = "";
    int r = status.route_cell;
    k_vec2_t spot;

    wiggling = false;

    if (r >= 0 && r < path.num_cells - 1)
    {
        int line = K_Graph_Get()->portals[path.portals[r]].line;

        K_Path_Avoid(path.portals[r], path.cells[r], AVOID_TICS);

        if (line >= 0)
        {
            M_snprintf(avoided, sizeof(avoided), "; the crossing at line %d avoided for %d s",
                       line, AVOID_TICS / TICRATE);
        }
        else
        {
            M_snprintf(avoided, sizeof(avoided), "; the crossing out of cell %d avoided for %d s",
                       path.cells[r], AVOID_TICS / TICRATE);
        }
    }

    if (!EscapeSpot(at, pose, &spot))
    {
        M_snprintf(text, sizeof(text), "%s - no spot to go to first%s", why, avoided);

        if (Replan(at, text))
        {
            stuck_remaining = Remaining(at);
        }

        return;
    }

    K_Path_Find(&path, at, pose->cell, spot);
    K_Path_Describe(&path, text, sizeof(text));
    K_Log(K_LOG_NAV, K_LOG_INFO, "%s - off to (%.0f,%.0f), %.0f units away, first%s: %s", why,
          spot.x, spot.y, Distance(at, spot), avoided, text);
    ++status.replans;
    StartRoute();
    escaping = true;
    escape_to = spot;
    escape_since = status.tics;
    escape_tics = ESCAPE_TICS + (int) (path.length / tuning.max_speed);
    stuck_remaining = Remaining(at);
}

// Stuck, with no step aside judged clear, or stuck there again: the wiggle
// begins (WIGGLE_WAYS). `why` is the stuck line.
static void StartWiggle(k_vec2_t at, const k_pose_t *pose, const char *why)
{
    k_vec2_t to = path.points[SDL_min(status.target, path.num_points - 1)];

    EndAction();
    wiggle_ahead = atan2(to.y - at.y, to.x - at.x);
    wiggle_first = Hash(K_Salt_Mix((unsigned int) leveltime * 31u + 11u));
    wiggle_on_wet = pose->cell >= 0 && CellHurts(pose->cell);
    wiggle_pass = 0;
    wiggle_index = 0;
    wiggle_on = 0;
    wiggle_hold = 0;
    history_count = 0;
    history_next = 0;

    if (!NextWiggle(at))
    {
        wiggle_pass = 1;
        wiggle_index = 0;

        if (!NextWiggle(at))
        {
            StartEscape(at, pose, why);
            return;
        }
    }

    wiggling = true;
    K_Log(K_LOG_NAV, K_LOG_INFO, "%s - trying each way in turn to see which moves it", why);
}

// Each tic of a wiggle: the way tried for WIGGLE_TICS, then the next; one
// that took the player WIGGLE_MOVED off kept on WIGGLE_ON, then the route
// planned again. The dry ways done, those onto floors that hurt (at health
// CRITICAL once stuck there WET_WAIT); none left, a spot first.
static void UpdateWiggle(k_vec2_t at, const k_pose_t *pose)
{
    char text[K_LOG_LINE_LEN];

    if (wiggle_on > 0)
    {
        if (--wiggle_on > 0)
        {
            return;
        }

        M_snprintf(text, sizeof(text), "going %.0f degrees off the way moved it %.0f units - on "
                   "from (%.0f,%.0f)",
                   ((wiggle_first + (unsigned int) wiggle_index) % WIGGLE_WAYS) * 360.0
                   / WIGGLE_WAYS, wiggle_moved, at.x, at.y);
        wiggling = false;

        if (Replan(at, text))
        {
            stuck_remaining = Remaining(at);
        }

        return;
    }

    if (leveltime < wiggle_hold)
    {
        wiggle_from = at;
        return;
    }

    if (++wiggle_tics < WIGGLE_TICS)
    {
        return;
    }

    if (Distance(at, wiggle_from) >= WIGGLE_MOVED)
    {
        wiggle_moved = Distance(at, wiggle_from);
        wiggle_on = WIGGLE_ON;
        return;
    }

    ++wiggle_index;

    if (NextWiggle(at))
    {
        return;
    }

    if (wiggle_pass == 0)
    {
        wiggle_pass = 1;
        wiggle_index = 0;

        if (NextWiggle(at))
        {
            if (K_Map_PlayerHealth() < CRITICAL_HEALTH && leveltime < stuck_first + WET_WAIT)
            {
                wiggle_hold = stuck_first + WET_WAIT;
                K_Log(K_LOG_NAV, K_LOG_INFO, "no way off floors that hurt moved it - onto them "
                      "in %.1f s, health CRITICAL", (double) (wiggle_hold - leveltime) / TICRATE);
            }
            else
            {
                K_Log(K_LOG_NAV, K_LOG_INFO, "no way off floors that hurt moved it - trying "
                      "those onto them");
            }

            return;
        }
    }

    M_snprintf(text, sizeof(text), "no way moved it from (%.0f,%.0f)", at.x, at.y);
    StartEscape(at, pose, text);
}

// For the stuck line: the floor the player stands on, when it is not the one
// under its middle (hanging over an edge); the waypoint it drives to, and
// how fast it moves; and a solid thing - a monster, a barrel, a decoration -
// within STUCK_LOOK ahead, its box within STUCK_TOUCH of the player's (the
// user, MUJDOOM MAP02: stuck three times on open floor, nothing in the map
// there, and the log could not tell why).
#define STUCK_LOOK 48.0
#define STUCK_TOUCH 4.0

static void StandingText(k_vec2_t at, const k_pose_t *pose, char *buf, int buf_len)
{
    int cell = K_Map_CellAt(at.x, at.y);
    k_vec2_t to = status.target >= 0 && status.target < path.num_points
                ? path.points[status.target] : goal;
    double length = SDL_max(Distance(at, to), 1e-6);
    k_vec2_t way[2];
    k_inway_t found;

    buf[0] = '\0';

    if (cell >= 0 && fabs(pose->floor - CellFloor(cell)) > 1.0)
    {
        M_snprintf(buf, buf_len, ", standing at %.0f over the floor at %.0f", pose->floor,
                   CellFloor(cell));
    }

    M_snprintf(buf + strlen(buf), buf_len - strlen(buf), ", driving to (%.0f,%.0f) at %.1f",
               to.x, to.y, sqrt(pose->momx * pose->momx + pose->momy * pose->momy));
    way[0] = at;
    way[1].x = at.x + (to.x - at.x) / length * STUCK_LOOK;
    way[1].y = at.y + (to.y - at.y) / length * STUCK_LOOK;

    if (K_Map_ThingInWay(way, 2, pose->floor, STUCK_TOUCH, 0.0, &found))
    {
        M_snprintf(buf + strlen(buf), buf_len - strlen(buf), ", the %s at (%.0f,%.0f) in the way",
                   InWayName(&found), found.at.x, found.at.y);
    }
}

k_navstate_t K_Nav_Tick(void)
{
    k_pose_t pose;
    k_vec2_t at;
    k_inway_t found;
    boolean teleported;
    char text[K_LOG_LINE_LEN];

    if (status.state != K_NAV_DRIVING || !K_Map_GetPlayer(&pose))
    {
        return status.state;
    }

    // Fighting: the route waits, and the time spent is no sign of being
    // stuck.
    if (paused)
    {
        history_count = 0;
        history_next = 0;
        return status.state;
    }

    at.x = pose.x;
    at.y = pose.y;
    ++status.tics;
    status.speed = sqrt(pose.momx * pose.momx + pose.momy * pose.momy);
    teleported = Distance(at, last_at) > TELEPORT_JUMP;

    if (teleported)
    {
        // No misprediction, and no progress to measure from before.
        K_Log(K_LOG_NAV, K_LOG_INFO, "teleported from (%.0f,%.0f) to (%.0f,%.0f)",
              last_at.x, last_at.y, at.x, at.y);
        history_count = 0;
        history_next = 0;
    }
    else
    {
        CheckPrediction(at);

        // Off a ledge, on purpose or not: no way back up the same way. (Not
        // over a jump's gap, which it flies across.)
        if (last_floor - pose.floor > MAX_CLIMB && jump_phase == JUMP_NONE)
        {
            K_Log(K_LOG_NAV, K_LOG_INFO, "dropped %.0f units at (%.0f,%.0f), into cell %d",
                  last_floor - pose.floor, at.x, at.y, pose.cell);
        }
    }

    last_at = at;
    last_floor = pose.floor;
    UpdateDry();
    UpdateJumpHold(at);

    if (unstick_tics > 0)
    {
        --unstick_tics;
    }

    if (!Progress(at, &pose, teleported) || !UpdateAction(at, status.speed))
    {
        return status.state;
    }

    TrackJump(&pose, at);

    // Something come into the way of a run under a crusher: back out of it,
    // if there is still time; else on.
    if (crusher_run >= 0 && !crusher_pushing && CrusherInWay(at, crusher_run, 0.0, &found))
    {
        if (BackFits(at, status.speed))
        {
            StartCrusherBack(at, &pose, &found);
            return status.state;
        }

        K_Log(K_LOG_NAV, K_LOG_INFO, "the %s at (%.0f,%.0f) came into the way under the crusher "
              "(sector %d) - too late to back out, on", InWayName(&found), found.at.x, found.at.y,
              crusher_sector);
        crusher_pushing = true;
    }

    // Backed out from under a crusher, at the spot and stopped, or long
    // enough on the way there: the route to the goal again, the crusher
    // waited for there (UpdateCrusher).
    if (crusher_backing && ((Distance(at, crusher_back_to) < CRUSHER_BACK_ARRIVE
                             && status.speed < ARRIVE_SPEED)
                            || status.tics - crusher_back_since > CRUSHER_BACK_TICS))
    {
        M_snprintf(text, sizeof(text), "backed out from under the crusher %.1f s, %s (%.0f,%.0f)",
                   (double) (status.tics - crusher_back_since) / TICRATE,
                   Distance(at, crusher_back_to) < CRUSHER_BACK_ARRIVE ? "at" : "on the way to",
                   crusher_back_to.x, crusher_back_to.y);

        if (!Replan(at, text))
        {
            return status.state;
        }
    }

    // Wiggling off a spot it got stuck at: nothing else meanwhile.
    if (wiggling)
    {
        UpdateWiggle(at, &pose);
        status.remaining = Remaining(at);
        return status.state;
    }

    // At the spot gone to first, or long enough on the way there: the route
    // to the goal again.
    if (escaping && (Distance(at, escape_to) < ESCAPE_ARRIVE
                     || status.tics - escape_since > escape_tics))
    {
        M_snprintf(text, sizeof(text), "%s the spot gone to first, at (%.0f,%.0f)",
                   Distance(at, escape_to) < ESCAPE_ARRIVE ? "at" : "on the way to", at.x,
                   at.y);
        escaping = false;

        if (!Replan(at, text))
        {
            return status.state;
        }

        stuck_remaining = Remaining(at);
    }

    if (status.target == path.num_points - 1 && Distance(at, goal) < ARRIVE_RADIUS
     && status.speed < ARRIVE_SPEED && action.kind == K_ACTION_NONE && !ShortOfLine(at))
    {
        if (status.goal_kind == K_GOAL_USE_LINE || status.goal_kind == K_GOAL_SHOOT_LINE)
        {
            StartUseAction(goal);
        }
        else if (cross_first)
        {
            cross_first = false;
            goal = cross_to;
            M_snprintf(text, sizeof(text), "in front of line %d, walking across",
                       status.goal_line);

            if (!Replan(at, text))
            {
                return status.state;
            }
        }
        else
        {
            have_goal = false;
            status.state = K_NAV_IDLE;
            status.remaining = 0.0;
            return K_NAV_ARRIVED;
        }
    }

    // Not on the way to a spot gone to first: that is no way along the route.
    if (status.stuck > 0 && !escaping && status.remaining < stuck_remaining - UNSTUCK_DISTANCE)
    {
        status.stuck = 0;
    }

    // Standing still is the point while working a door or lift, or waiting
    // dry or for a jump's way to clear; the action has its own time limits,
    // and the wait its end.
    if ((action.kind != K_ACTION_NONE && action.phase != PHASE_APPROACH) || dry_point >= 0
     || jump_hold >= 0)
    {
        history_count = 0;
        history_next = 0;
    }
    else if (Stuck(at))
    {
        char standing[160];
        boolean step;
        int level;

        // Held up running under a crusher: back out of it, no step aside.
        if (crusher_run >= 0)
        {
            StartCrusherBack(at, &pose, NULL);
            return status.state;
        }

        // Held off the spot in front of the line, but near it: good enough,
        // as after APPROACH_TICS.
        if (action.kind != K_ACTION_NONE && Distance(at, action.spot) < USE_REACH)
        {
            K_Log(K_LOG_NAV, K_LOG_INFO, "held %.0f units off the spot at line %d - working "
                  "it from here", Distance(at, action.spot), action.line);
            SetPhase(action.kind == K_ACTION_RIDE ? PHASE_WAIT : PHASE_AIM);
            history_count = 0;
            history_next = 0;
            status.remaining = Remaining(at);
            return status.state;
        }

        // Held off the spot for a switch on the last leg, but within reach of
        // the switch: pressed from here (E2M6: the exit switch at the back of
        // an alcove as wide as the player, 24 deep, the spot in its mouth,
        // where the player fits only dead centre; stuck 20 units short and 43
        // from the switch, the goal failed and was tried again for minutes).
        if (action.kind == K_ACTION_NONE && status.target == path.num_points - 1
         && (status.goal_kind == K_GOAL_USE_LINE || status.goal_kind == K_GOAL_SHOOT_LINE)
         && LineDistance(at, &K_Map_Get()->lines[status.goal_line]) < USE_REACH)
        {
            K_Log(K_LOG_NAV, K_LOG_INFO, "held %.0f units off the spot for the switch at line %d "
                  "- pressing it from here", Distance(at, goal), status.goal_line);
            StartUseAction(at);
            history_count = 0;
            history_next = 0;
            status.remaining = Remaining(at);
            return status.state;
        }

        if (++status.stuck > MAX_STUCK)
        {
            // The next goal stuck here goes on from what was done last.
            if (stuck_level > 0 && Distance(at, stuck_spot) < STUCK_SPOT)
            {
                stuck_last = leveltime;
            }

            M_snprintf(text, sizeof(text), "stuck at (%.0f,%.0f)", at.x, at.y);
            EndAction();
            Fail(text);
            return status.state;
        }

        level = StuckLevel(at);
        step = level == 1 && ChooseUnstick(at, &pose);
        StandingText(at, &pose, standing, sizeof(standing));
        M_snprintf(text, sizeof(text), "stuck at (%.0f,%.0f) for %d tics (%d/%d)%s%s",
                   at.x, at.y, STUCK_TICS, status.stuck, MAX_STUCK, standing,
                   step ? ", stepping aside first" : "");

        if (level == 3)
        {
            StartEscape(at, &pose, text);
            return status.state;
        }

        // No step aside judged clear: a wiggle at once.
        if (!step)
        {
            stuck_level = 2;
            StartWiggle(at, &pose, text);
            return status.state;
        }

        if (!Replan(at, text))
        {
            return status.state;
        }

        unstick_tics = UNSTICK_TICS;
        stuck_remaining = Remaining(at);
    }

    status.remaining = Remaining(at);
    return status.state;
}

//
// Goals
//

// Whether the player, at a point, has yet to cross the walk-over line it is
// walking across: its goal can be nearer the line than the player stops from
// it (K_Nav_LineGoalPoint).
static boolean ShortOfLine(k_vec2_t at)
{
    const k_line_t *line;
    double dx, dy;

    if (status.goal_kind != K_GOAL_CROSS_LINE || cross_first || status.goal_line < 0)
    {
        return false;
    }

    line = &K_Map_Get()->lines[status.goal_line];
    dx = line->v2.x - line->v1.x;
    dy = line->v2.y - line->v1.y;

    return (dx * (at.y - line->v1.y) - dy * (at.x - line->v1.x))
         * (dx * (goal.y - line->v1.y) - dy * (goal.x - line->v1.x)) <= 0.0;
}

void K_Nav_Reset(void)
{
    int i;

    have_goal = false;
    cross_first = false;
    dry_point = -1;
    jump_hold = -1;
    crusher_run = -1;
    crusher_backing = false;
    spare_item = -1;
    spare_tried = -1;
    spare_walked_next = 0;

    for (i = 0; i < SPARE_WALKED; ++i)
    {
        spare_walked[i] = -1;
    }
    unstick_tics = 0;
    wiggling = false;
    escaping = false;
    stuck_level = 0;
    stray_teleports = 0;
    corner_tic = -CORNER_AGAIN;
    corner_tries = 0;
    paused = false;
    creep_speed = 0.0;
    memset(&status, 0, sizeof(status));
    status.state = K_NAV_IDLE;
    jump_phase = JUMP_NONE;
    EndAction();

    for (i = 0; i < SENT_SIZE; ++i)
    {
        sent[i].tic = -1;
    }
}

// Whether a route crosses the line.
static boolean RouteCrosses(const k_path_t *way, int line)
{
    const k_graph_t *graph = K_Graph_Get();
    int i;

    for (i = 0; i < way->num_cells - 1; ++i)
    {
        if (graph->portals[way->portals[i]].line == line)
        {
            return true;
        }
    }

    return false;
}

// The point as far on the other side of the line.
static k_vec2_t Mirror(int line_index, k_vec2_t point)
{
    const k_line_t *line = &K_Map_Get()->lines[line_index];
    double dx = line->v2.x - line->v1.x, dy = line->v2.y - line->v1.y;
    double t = ((point.x - line->v1.x) * dx + (point.y - line->v1.y) * dy)
             / SDL_max(dx * dx + dy * dy, 1e-12);
    k_vec2_t result;

    result.x = 2.0 * (line->v1.x + dx * t) - point.x;
    result.y = 2.0 * (line->v1.y + dy * t) - point.y;
    return result;
}

int K_Nav_FindWay(k_path_t *way, k_vec2_t start, int cell, k_vec2_t at, k_goalkind_t kind,
                  int line, k_vec2_t *before)
{
    k_vec2_t mirror;

    K_Path_Find(way, start, cell, at);

    // A walk-over line works only if the player crosses it, but the route
    // to the point past it can go round its end (Doom II MAP05). Then walk
    // up to the point before it first.
    if (kind != K_GOAL_CROSS_LINE || line < 0 || way->result != K_PATH_FOUND
     || RouteCrosses(way, line))
    {
        return 0;
    }

    mirror = Mirror(line, at);

    if (K_Map_CellAt(mirror.x, mirror.y) < 0)
    {
        return 0;
    }

    K_Path_Find(way, start, cell, mirror);

    if (before != NULL)
    {
        *before = mirror;
    }

    return 1;
}

static int StartGoal(double x, double y, k_goalkind_t kind, int line)
{
    char text[K_LOG_LINE_LEN];
    k_vec2_t start, before;
    k_pose_t player;

    if (!K_Map_GetPlayer(&player))
    {
        have_goal = false;
        status.state = K_NAV_IDLE;
        return 0;
    }

    start.x = player.x;
    start.y = player.y;
    goal.x = x;
    goal.y = y;
    last_at = start;
    last_floor = player.floor;
    cross_first = false;
    stray_teleports = 0;

    if (K_Nav_FindWay(&path, start, player.cell, goal, kind, line, &before))
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "the way past line %d goes round it - "
              "walking up to it first", line);
        cross_first = true;
        cross_to = goal;
        goal = before;
    }

    have_goal = true;

    memset(&status, 0, sizeof(status));
    status.state = K_NAV_DRIVING;
    status.goal_kind = kind;
    status.goal_line = line;
    StartRoute();

    K_Path_Describe(&path, text, sizeof(text));

    if (path.result == K_PATH_FOUND)
    {
        K_Log(K_LOG_NAV, K_LOG_INFO, "path found: %s, %d waypoints - %.2f ms, "
              "%d nodes searched", text, path.num_points - 1, path.search_ms,
              path.searched);
        return 1;
    }

    K_Log(K_LOG_NAV, K_LOG_WARN, "no path from (%.0f,%.0f): %s - %.2f ms, "
          "%d nodes searched", start.x, start.y, text, path.search_ms,
          path.searched);
    M_snprintf(status.problem, sizeof(status.problem), "no path: %s", text);
    status.state = K_NAV_FAILED;
    return 0;
}

int K_Nav_SetGoal(double x, double y)
{
    return StartGoal(x, y, K_GOAL_POINT, -1);
}

// Whether the player's box at a point, with a unit to spare, overlaps no
// solid thing.
static boolean ClearOfBlocks(double x, double y)
{
    k_vec2_t min = { x - STAND_CLEARANCE, y - STAND_CLEARANCE };
    k_vec2_t max = { x + STAND_CLEARANCE, y + STAND_CLEARANCE };
    int found;

    return K_Map_BlocksNear(min, max, &found, 1) == 0;
}

// The sector of the floor at a point, -1 off the floor.
static int SectorAt(double x, double y)
{
    const k_map_t *map = K_Map_Get();
    int cell = K_Map_CellAt(x, y);

    return cell >= 0 ? map->subsectors[map->cells[cell].subsector].sector : -1;
}

// Whether a sector is shut: too low for the player under its ceiling (a
// door, a pillar a switch raises).
static boolean SectorShut(int sector)
{
    double floor, ceiling;

    if (sector < 0)
    {
        return false;
    }

    K_Map_SectorHeights(sector, &floor, &ceiling);
    return ceiling - floor < PLAYER_HEIGHT;
}

int K_Nav_LineGoalPoint(int line_index, k_goalkind_t kind, double *x, double *y)
{
    // Tried in turn until one is on floor, clear of solid things: a switch
    // may sit in a shallow alcove, a walk-over line just in front of a
    // wall. A walk-over line can also be crossed off its middle, so the
    // places along it are tried too, from the middle out (Doom II MAP27: a
    // skull rock inside a diamond of walk-over lines, 11 units from each).
    // If nothing is clear of solid things, the first spot on floor.
    // A walk-over line is crossed once the player's centre is past it, so
    // first a spot the player can stand on is looked for, nearer the line
    // too (Doom II MAP04: a box in a corner, 8 units from both walls, whose
    // sides are crossed only in a square 8 across on top of it; 24 past them
    // is a wall). Past one, only floor of the sector on its far side: a spot
    // further, past another line, may lie where the way goes round (E3M2:
    // line 337, a side of a triangle 48 across shut as a pillar till a gun
    // switch opens it - a spot 40 past it lay outside the pillar again, the
    // route went round to it, and the bot pushed at the pillar to cross for
    // minutes). The far side is the one the player is not on - or, with one
    // side shut, that one: the player cannot be in it, on whichever side of
    // the line run on past its ends it stands (E3M2 again: from beyond the
    // end of line 337, the spot went outside the pillar, round its far
    // side). The route to a spot in a shut sector finds none, and what opens
    // it is gone for.
    static const double distances[] = { 24.0, 32.0, 16.0, 40.0 };
    static const double cross_distances[] = { 24.0, 32.0, 16.0, 40.0, 8.0, 4.0 };
    static const double alongs[] = { 0.5, 0.3, 0.7, 0.15, 0.85, 0.05, 0.95 };
    const k_line_t *line = &K_Map_Get()->lines[line_index];
    k_vec2_t middle = { (line->v1.x + line->v2.x) * 0.5, (line->v1.y + line->v2.y) * 0.5 };
    double length = Distance(line->v1, line->v2);
    int num_alongs = kind == K_GOAL_CROSS_LINE ? arrlen(alongs) : 1;
    int far = line->front_sector;
    boolean on_floor = false;
    double floor_x = 0.0, floor_y = 0.0;
    double nx, ny;
    k_pose_t player;
    int i, a;

    if (length < 1e-6)
    {
        return 0;
    }

    // The front side is on the right of v1 -> v2.
    nx = (line->v2.y - line->v1.y) / length;
    ny = -(line->v2.x - line->v1.x) / length;

    // Walking across: aim for the side the player is not on, or the shut
    // one.
    if (kind == K_GOAL_CROSS_LINE
     && (SectorShut(line->front_sector) != SectorShut(line->back_sector)
         ? SectorShut(line->back_sector)
         : K_Map_GetPlayer(&player)
           && (player.x - middle.x) * nx + (player.y - middle.y) * ny > 0.0))
    {
        nx = -nx;
        ny = -ny;
        far = line->back_sector;
    }

    for (a = 0; a < num_alongs && kind == K_GOAL_CROSS_LINE; ++a)
    {
        k_vec2_t at = { line->v1.x + (line->v2.x - line->v1.x) * alongs[a],
                        line->v1.y + (line->v2.y - line->v1.y) * alongs[a] };

        for (i = 0; i < arrlen(cross_distances); ++i)
        {
            k_vec2_t spot = { at.x + nx * cross_distances[i], at.y + ny * cross_distances[i] };

            if (far >= 0 && SectorAt(spot.x, spot.y) == far
             && K_Graph_Clearance(spot, STAND_CLEARANCE) >= STAND_CLEARANCE)
            {
                *x = spot.x;
                *y = spot.y;
                return 1;
            }
        }
    }

    for (a = 0; a < num_alongs; ++a)
    {
        k_vec2_t at = { line->v1.x + (line->v2.x - line->v1.x) * alongs[a],
                        line->v1.y + (line->v2.y - line->v1.y) * alongs[a] };

        for (i = 0; i < arrlen(distances); ++i)
        {
            *x = at.x + nx * distances[i];
            *y = at.y + ny * distances[i];

            if (K_Map_CellAt(*x, *y) < 0
             || (kind == K_GOAL_CROSS_LINE && (far < 0 || SectorAt(*x, *y) != far)))
            {
                continue;
            }

            if (ClearOfBlocks(*x, *y))
            {
                return 1;
            }

            if (!on_floor)
            {
                on_floor = true;
                floor_x = *x;
                floor_y = *y;
            }
        }
    }

    *x = floor_x;
    *y = floor_y;
    return on_floor;
}

int K_Nav_ShotSpot(int line_index, double *x, double *y)
{
    static const double distances[] = { 64.0, 96.0, 128.0, 192.0, 256.0, 384.0 };
    const k_line_t *line = &K_Map_Get()->lines[line_index];
    k_vec2_t middle = { (line->v1.x + line->v2.x) * 0.5, (line->v1.y + line->v2.y) * 0.5 };
    double length = Distance(line->v1, line->v2);
    double nx, ny;
    int i;

    if (length < 1e-6 || ShootingWeapon(&players[consoleplayer], true) == wp_fist)
    {
        return 0;
    }

    nx = (line->v2.y - line->v1.y) / length;
    ny = -(line->v2.x - line->v1.x) / length;

    for (i = 0; i < arrlen(distances); ++i)
    {
        k_vec2_t spot = { middle.x + nx * distances[i], middle.y + ny * distances[i] };
        int cell = K_Map_CellAt(spot.x, spot.y);
        double gun;

        if (cell < 0 || SectorAt(spot.x, spot.y) == line->front_sector
         || K_Graph_Clearance(spot, STAND_CLEARANCE) < STAND_CLEARANCE
         || !ClearOfBlocks(spot.x, spot.y))
        {
            continue;
        }

        gun = K_Map_CellFloor(cell) + SHOT_HEIGHT;

        if (K_Sight_Check(spot.x, spot.y, gun, middle.x + nx, middle.y + ny, gun - 1.0, gun + 1.0))
        {
            *x = spot.x;
            *y = spot.y;
            return 1;
        }
    }

    return 0;
}

int K_Nav_SetLineGoal(int line, k_goalkind_t kind, double x, double y)
{
    return StartGoal(x, y, kind, line);
}

void K_Nav_Clear(void)
{
    have_goal = false;
    cross_first = false;
    dry_point = -1;
    jump_hold = -1;
    crusher_run = -1;
    crusher_backing = false;
    unstick_tics = 0;
    wiggling = false;
    escaping = false;
    stray_teleports = 0;
    memset(&status, 0, sizeof(status));
    status.state = K_NAV_IDLE;
    status.goal_line = -1;
    EndAction();
}

const k_path_t *K_Nav_GetPath(void)
{
    return have_goal ? &path : NULL;
}

// As SteerAlongRoute: the leg into a careful point brakes for it, the leg
// out of it is steady.
int K_Nav_CarefulLeg(int leg)
{
    return have_goal && leg >= 0 && leg < path.num_points - 1
        && (careful[leg] || careful[leg + 1]);
}

int K_Nav_CanPause(void)
{
    // At a door shut on a timer, or one pressed already, there is nothing
    // to lose: it opens all the same, and the wait is begun again after (a
    // hold backs off a door as it rises: k_combat.c). Nor in front of a
    // crusher: it is timed again after. Under one, the run goes on.
    return status.state != K_NAV_DRIVING
        || ((action.kind == K_ACTION_NONE || action.phase == PHASE_APPROACH
             || action.kind == K_ACTION_CRUSHER
             || (action.kind == K_ACTION_DOOR
                 && (K_Graph_TimerDoor(action.sector) >= 0.0 || action.phase == PHASE_WAIT)))
            && jump_phase == JUMP_NONE && !OnJump(status.target)
            && crusher_run < 0 && !UnderCrusher());
}

int K_Nav_Waiting(void)
{
    return status.state == K_NAV_DRIVING && action.kind != K_ACTION_NONE
        && action.phase != PHASE_APPROACH && jump_phase == JUMP_NONE;
}

int K_Nav_Jumping(void)
{
    k_pose_t pose;

    return status.state == K_NAV_DRIVING && !paused && action.kind == K_ACTION_NONE
        && jump_hold < 0
        && (jump_phase == JUMP_RUNUP || jump_phase == JUMP_AIR
            || (K_Map_GetPlayer(&pose) && SinkingNext(&pose)));
}

int K_Nav_Unsticking(void)
{
    return wiggling || escaping;
}

void K_Nav_Pause(int pause)
{
    k_pose_t pose;
    k_vec2_t at;

    if (paused == (pause != 0))
    {
        return;
    }

    paused = pause != 0;

    if (!paused && status.state == K_NAV_DRIVING && K_Map_GetPlayer(&pose))
    {
        at.x = pose.x;
        at.y = pose.y;
        last_at = at;
        last_floor = pose.floor;
        Replan(at, "back on the way after the fight");
    }
}

void K_Nav_Creep(double speed)
{
    creep_speed = SDL_max(speed, 0.0);
}

const k_navstatus_t *K_Nav_GetStatus(void)
{
    return &status;
}

k_navtuning_t *K_Nav_Tuning(void)
{
    return &tuning;
}
