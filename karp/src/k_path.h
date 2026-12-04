//
// DESCRIPTION:
//	Karp pathfinder: A* across the navigation graph, from a start point to
//	a goal point.
//
//	Plain C types only: the console (C++) includes this header.
//

#ifndef __K_PATH__
#define __K_PATH__

#include "k_graph.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    K_PATH_FOUND,
    K_PATH_NO_START,        // the start is not on any floor
    K_PATH_NO_GOAL,         // the goal is not on any floor
    K_PATH_BLOCKED,         // every route crosses something the player
                            // cannot cross now, e.g. a step too high
    K_PATH_UNCONNECTED,     // no route at all, e.g. the goal is in a closed
                            // off area, or one reached only by a teleporter
                            // that is used up
} k_pathresult_t;

// How a leg of the route is taken.
typedef enum
{
    K_LEG_WALK,
    K_LEG_TELEPORT,         // not walked: the teleporter takes the player
    K_LEG_JUMP,             // run straight at full speed and fly
} k_leg_t;

typedef struct
{
    k_pathresult_t result;
    k_vec2_t start, goal;

    // The route from the start's cell to the goal's cell; portals[i] joins
    // cells[i] and cells[i + 1], or is a teleport line crossed out of
    // cells[i] that lands the player in cells[i + 1], or a jump from
    // cells[i] to cells[i + 1]. When blocked, this is the route with the
    // fewest blocked crossings, to show why.
    int num_cells;
    int *cells;
    int *portals;

    // The line to follow: the start, a point on each portal (its middle,
    // moved clear of walls if need be: K_Graph_PortalPoint), the goal.
    // Each leg runs between two points on the border of one convex cell,
    // so it stays inside that cell and cannot cut through a wall corner.
    // leg_cells[i] is the cell (index into cells) of the leg from
    // points[i] to points[i + 1].
    //
    // At a teleporter the route goes on from a point just past its line
    // (to be sure to cross it) to its destination: legs[i] is
    // K_LEG_TELEPORT for that leg, which is not walked. A jump's leg runs
    // from the run-up's start to the touchdown, K_LEG_JUMP. Either belongs
    // to the cell after.
    int num_points;
    k_vec2_t *points;
    int *leg_cells;
    unsigned char *legs;    // k_leg_t
    double length;          // walked or run, without the teleports
    double damage;          // the health its floors take on the way, about
    double wait;            // tics spent at its doors, lifts and teleporters,
                            // as K_Graph_CrossingWait expects them; of a
                            // sector already on its way, what is left by the
                            // time the player gets there
    int hard_jumps;         // long jumps on it (k_jump.h), a last resort

    // K_PATH_BLOCKED: the first crossing on the route that is blocked (the
    // portal, and the cell it is crossed from), why, and by how much (the
    // height of the step, or the headroom left); and how many there are.
    int blocked_portal;
    int blocked_from;
    k_crossing_t blocked_by;
    double blocked_height;
    int blocked_count;

    // Or a gap inside blocked_from, narrower than the player, on the way
    // through it (K_Graph_Pinched): blocked_by is K_CROSS_NARROW, the gap is
    // at blocked_at, and blocked_portal is the way out of the cell (-1 if
    // the route ends there and began there too). Nothing fixes it.
    int blocked_pinch;
    k_vec2_t blocked_at;

    int searched;           // search nodes expanded
    double search_ms;

    int capacity;           // internal: room in cells, portals and points
} k_path_t;

// Plans a route from start to goal over the crossings that are open now.
// start_cell is the cell the start is on, when that is known better than
// from the point (the player's standing cell: K_Map_GetPlayer), or -1 to
// look it up. The arrays in path are reused from call to call.
void K_Path_Find(k_path_t *path, k_vec2_t start, int start_cell, k_vec2_t goal);

// The least length any route from `from` to `to` can have: the straight
// line, or less by teleporter (the search's own heuristic). A search whose
// route could not beat one already found need not be run.
double K_Path_LeastWay(k_vec2_t from, k_vec2_t to);

// What a blocked crossing adds to the cost of a route. More than any route
// on a map could cost, so open routes always win; set by the brain, which
// knows which blocked crossings it could get past (a key, a switch).
// Without one, every blocked crossing costs the same.
typedef double (*k_blockcost_t)(int portal, int from_cell, k_crossing_t crossing);

void K_Path_SetBlockCost(k_blockcost_t cost);

// The same for a gap inside a cell (K_Graph_Pinched), by the cell and where
// the gap is. Without one, it costs as any blocked crossing.
typedef double (*k_pinchcost_t)(int cell, k_vec2_t at);

void K_Path_SetPinchCost(k_pinchcost_t cost);

// What walking from one cell into the next adds to a route's cost, besides
// the way (the brain: the danger of the area entered); never to its length.
// Without one, nothing.
typedef double (*k_entercost_t)(int cell, int from_cell);

void K_Path_SetEnterCost(k_entercost_t cost);

// Lines no route crosses (the brain: an exit not wanted), but one whose goal
// lies right by it - the route going over it on purpose. Without one, none.
typedef int (*k_keepoff_t)(int line);

void K_Path_SetKeepOff(k_keepoff_t lines);

// A crossing the player got stuck at (k_nav.c): crossing the portal out of
// from_cell costs more for the next `tics` tics of this level, so routes go
// another way if there is one - and through it still if there is not.
void K_Path_Avoid(int portal, int from_cell, int tics);

// The radiation suit the searches assume: one worn from the start for that
// many tics (k_brain.c: the way on from a suit once picked up), or with -1
// (the default) the player's own, for as long as it has left. While worn,
// the floors it keeps out cost nothing.
void K_Path_AssumeSuit(double tics);

void K_Path_Free(k_path_t *path);

// "found", "blocked", ...
const char *K_Path_ResultName(k_pathresult_t result);

// One line about the outcome, e.g. "23 cells, 1840 units" or "a step 64
// units high at line 312 (1024,-320)".
void K_Path_Describe(const k_path_t *path, char *buf, int buf_len);

#ifdef __cplusplus
}
#endif

#endif
