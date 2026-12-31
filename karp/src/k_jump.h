//
// DESCRIPTION:
//	Karp jumps: straight runs across a gap to a floor the player could not
//	otherwise get to from the floors in between.
//	Gaps narrower than the player need no speed, since its box always
//	stands on a floor high enough; wider ones need a running jump. Both are
//	one thing here: the player's box is moved along a straight line, a tic
//	at a time, by the engine's rules (thrust and friction on the ground,
//	gravity in the air, the highest floor under the box, steps of 24,
//	headroom of 56, walls and solid things), and a jump is a run that ends
//	standing on such a floor.
//
//	Plain C types only: the console (C++) includes this header.
//

#ifndef __K_JUMP__
#define __K_JUMP__

#include "k_map.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    int from_cell;          // the cell the run-up starts in
    int to_cell;            // the cell the player lands in
    k_vec2_t start;         // the run-up's start: the player stands here
    k_vec2_t edge;          // the last point on the takeoff floor
    k_vec2_t land;          // where the player touches down
    k_vec2_t dir;           // unit vector, the way of the run
    double speed;           // at the edge, from a standing start (units a tic)
    double flight;          // from the edge to the touchdown
    double from_floor;      // the floor it runs on, when it was found
    double land_floor;      // the floor it lands on, then
    int land_sector;        // the sector landed in
    int as_if_sector;       // found as if this sector were where a line
                            // sends it, -1 if as things were
    double as_if_floor;     // its floor and ceiling then
    double as_if_ceiling;
    int door;               // a door it was found with open that was closed,
                            // -1 if none
    double margin;          // the share of the thrust it must still land with
    double thrust;          // the share of full thrust it is run with: 1, or
                            // less for a step at a walk, up crates narrower
                            // than the player (nav walks it no faster)
    int hard;               // a long jump: lands at full thrust only, no
                            // margin; a last resort (K_Jump_AllowHard)
    int misses;             // missed in a row (K_Jump_Missed)
    int bars;               // times left out for that, and until when
    int barred_until;
} k_jump_t;

// Called by the graph build, once the line grid and the portals are there,
// and the specials: looks for jumps off every edge the floor drops more than
// 24 from, across whatever lies beyond - and off those it drops less from to
// a strip narrower than the player, a floor a step up beyond it (E2M7's
// crates, stepped across with the box on both; where no run makes it, a
// walk, the box gaining one crate at a time: MADDOOM E3M4's). A jump is kept
// only if it works with a margin: with 85% of the thrust, and from starts 6
// units to either side.
// Where no run-up of up to 128 units gives one, a long one of up to 320,
// down and up steps too, is tried, kept with 90% of the thrust. Where
// neither works, a long jump: one that lands at full thrust from the longer
// run-up, with no margin of thrust (hard) - a miss now and then, so a path
// takes it only as a last resort (K_Jump_AllowHard).
// Then again around each sector a line moves, as if it were where the line
// sends it, with every door open: those jumps work only once it gets there
// (Doom II MAP09: one onto a floor a switch raises, one out of a door a
// switch opens).
void K_Jump_Find(void);

// The same, again, off the edges with an end in the box (min, max), once a
// sector there has moved: a door that opened, a floor that rose can make
// jumps that the heights at level load did not. Jumps already found stay as
// they are; new ones go after them. Returns how many are new.
int K_Jump_FindNear(k_vec2_t min, k_vec2_t max);

int K_Jump_Count(void);
const k_jump_t *K_Jump_Get(int jump);

// Long jumps (k_jump_t.hard) are left out of every path until the brain
// allows them, when a goal has no other way (MUJDOOM MAP01 and MAP02: the
// only way on, each a straight run at full speed with little to spare);
// then for the rest of the level. A new level's search shuts them again.
void K_Jump_AllowHard(int allow);
int K_Jump_HardAllowed(void);
int K_Jump_HardCount(void);

// Whether a path may take the jump: any but a long one, and those once
// allowed; none missed again and again lately (K_Jump_Missed).
int K_Jump_Usable(int jump);

// The jump was run and missed, or landed. Missed JUMP_MISSES times in a row,
// no path takes it for a while, longer each time: another jump or way does,
// or something else is done first. Returns how long, in tics, 0 if not yet.
int K_Jump_Missed(int jump);
void K_Jump_Landed(int jump);

// Whether the jump works now, with its margin of thrust: heights move
// (lifts, floors), and a solid thing can stand in the way. Judged once a
// tic.
int K_Jump_Possible(int jump);

// Whether a monster is in the jump's way now, and where (at): alive and
// solid, its box within reach of the player's along the run from `from` -
// the run-up's start, or where the player is on it - to the touchdown, at
// any height - 32 further for one awake, which can come into the way as the
// player runs, and 512 for a long jump if it sees the run or the touchdown:
// a shot can spoil it. A monster in the air stops the player there, and it
// falls
// (E4M2: a cacodemon over the inner pit as the bot ran the jump from the
// cross's NW arm to its south arm; down into the nukage at 6 health). Its
// height is no matter: in vanilla only missiles pass over or under things
// (PIT_CheckThing), so one down in the pit, or floating under the flight,
// stops it as well (E4M2: the jump from the start's platform onto the cross
// run with a cacodemon over the pit; the bot hit it 33 units out, and
// fell).
int K_Jump_InTheWay(int jump, k_vec2_t from, k_vec2_t *at);

#ifdef __cplusplus
}
#endif

#endif
