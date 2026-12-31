//
// DESCRIPTION:
//	Karp's way to beat Doom II MAP30, the Icon of Sin.
//
//	The boss brain (250 health) stands behind the face on the north wall,
//	in a closet open to the arena only through a hole in the forehead, 64
//	wide and from 384 to 416 high. A rocket is 8 high and leaves 32 over
//	the feet, and with nothing in sight to aim at it flies level: only one
//	fired with the feet between 352 and 376 gets in. It flies on over the
//	brain (its top at 304) and bursts on the closet's back wall, 35 to 45
//	from it: about 100 damage. Three do it.
//
//	The pillar in the middle of the arena is a lift (its sides, special
//	62), too low as the level starts. The switch on the ledge in the south
//	(line 40, special 140) raises it by 512 to 416; from then on each ride
//	goes from there down to the arena's floor and up again, 4 a tic,
//	passing the right height twice, for 6 tics each time.
//
//	Its sides work from outside only. So the player stands with its middle
//	just past the south edge, its box still on the pillar: from there use
//	works the side it stands on, and it rides down and up again without
//	ever stepping off, a rocket each way. South, as the player then faces
//	north, to the brain.
//

#include <math.h>
#include <string.h>

#include "SDL.h"

#include "doomdef.h"
#include "doomstat.h"
#include "m_fixed.h"
#include "p_local.h"
#include "r_state.h"

#include "k_combat.h"
#include "k_graph.h"
#include "k_icon.h"
#include "k_log.h"

#define ICON_PILLAR 12
#define ICON_SWITCH 40          // the line that raises the pillar
#define ICON_LINES 93
#define ICON_TAG 2

// The pillar: a square.
#define PILLAR_X 2880.0
#define PILLAR_Y 832.0
#define PILLAR_HALF 64.0

// How far past the edge the player's middle stands: its box, 16 either
// side, half on the pillar.
#define EDGE_OUT 8.0
#define EDGE_NEAR 4.0           // there, when this near

// The feet's height as the rocket leaves: the middle of the 352 to 376 that
// gets it through the hole, and how far off it may be.
#define SHOT_FEET 364.0
#define SHOT_SLACK 8.0
#define LIFT_SPEED 4.0
#define SHOT_LEAD 8             // from the press to the rocket leaving (S_MISSILE1)
#define SHOT_AGAIN 20           // from one press to the next

// A monster in the rocket's way, nearer than this: its burst would hurt
// the player.
#define LANE_NEAR 200.0
#define ROCKET_HALF 11.0
#define LANE_DRIFT 40.0         // how far it may drift or charge into the way before
                                // the rocket is past it

#define WALK_SPEED 5.0          // to the edge
#define PRESS_TICS 8            // use pressed again after

// Between the rockets, low down and far from the next one's height, the
// player shoots at the monsters (combat's target and weapon), with this
// long left to bring the rocket launcher up again and turn back.
#define FREE_TICS 60

static boolean riding;
static int pillar = -1;
static int fired_tic;
static int press_tic;

static double ToMap(fixed_t v)
{
    return (double) v / FRACUNIT;
}

void K_Icon_Reset(void)
{
    riding = false;
    fired_tic = -SHOT_AGAIN;
    press_tic = -PRESS_TICS;
    pillar = gamemode == commercial && gamemission == doom2 && gamemap == 30
          && numlines == ICON_LINES && numsectors > ICON_PILLAR
          && sectors[ICON_PILLAR].tag == ICON_TAG && lines[ICON_SWITCH].tag == ICON_TAG
           ? ICON_PILLAR : -1;
}

int K_Icon_Pillar(void)
{
    return pillar;
}

int K_Icon_Raised(void)
{
    // Worked once, the switch loses its special.
    return pillar >= 0 && lines[ICON_SWITCH].special == 0;
}

static const mobj_t *Brain(void)
{
    const thinker_t *thinker;

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        const mobj_t *mo = (const mobj_t *) thinker;

        if (thinker->function.acp1 == (actionf_p1) P_MobjThinker && mo->type == MT_BOSSBRAIN)
        {
            return mo;
        }
    }

    return NULL;
}

int K_Icon_Spot(k_vec2_t *at, k_vec2_t *brain)
{
    const mobj_t *mo = pillar >= 0 ? Brain() : NULL;

    if (mo == NULL)
    {
        return false;
    }

    at->x = PILLAR_X;
    at->y = PILLAR_Y;
    brain->x = ToMap(mo->x);
    brain->y = ToMap(mo->y);
    return true;
}

int K_Icon_Aboard(void)
{
    const mobj_t *mo = players[consoleplayer].mo;
    double reach = PILLAR_HALF + 16.0;

    return pillar >= 0 && mo != NULL && fabs(ToMap(mo->x) - PILLAR_X) < reach
        && fabs(ToMap(mo->y) - PILLAR_Y) < reach
        && mo->z >= sectors[pillar].floorheight - FRACUNIT;
}

void K_Icon_Ride(int on)
{
    riding = on && pillar >= 0;
}

int K_Icon_Riding(void)
{
    return riding;
}

// Whether a monster in the rocket's way is so near that its burst would
// hurt the player. One further off is shot at: it clears the way.
static boolean LaneBlocked(const k_pose_t *pose)
{
    int i;

    for (i = 0; i < K_Combat_MonsterCount(); ++i)
    {
        const k_monster_t *monster = K_Combat_Monster(i);
        double along = monster->at.y - pose->y;

        if (along > 0.0 && along < LANE_NEAR + monster->radius
         && fabs(monster->at.x - pose->x) < monster->radius + ROCKET_HALF + LANE_DRIFT
         && monster->z < SHOT_FEET + 48.0 + LANE_DRIFT
         && monster->z + monster->height > SHOT_FEET + 24.0 - LANE_DRIFT)
        {
            return true;
        }
    }

    return false;
}

void K_Icon_BuildCommand(int tic, k_command_t *command)
{
    const player_t *player = &players[consoleplayer];
    k_vec2_t at, brain;
    k_pose_t pose;
    k_mover_t mover = K_Graph_SectorMover(pillar);
    double floor = ToMap(sectors[pillar].floorheight);
    double dx, dy, off, speed, angle, feet, left;
    boolean ready;

    memset(command, 0, sizeof(*command));

    if (!K_Icon_Spot(&at, &brain) || !K_Nav_Predict(tic, &pose))
    {
        return;
    }

    // To the edge, slowly; there, still.
    dx = PILLAR_X - pose.x;
    dy = PILLAR_Y - PILLAR_HALF - EDGE_OUT - pose.y;
    off = sqrt(dx * dx + dy * dy);
    speed = SDL_min(WALK_SPEED, off * 0.2);

    // Tics until the feet pass the right height; at the bottom, at the least.
    left = (SHOT_FEET - floor) / LIFT_SPEED - SDL_max(tic - gametic, 0);

    if (floor < SHOT_FEET - SHOT_SLACK * 2.0 && (mover != K_MOVER_UP || left > FREE_TICS)
     && K_Combat_Aim(tic, &angle))
    {
        K_Nav_BuildPlainCommand(tic, off > 1.0 ? dx / off * speed : 0.0,
                                off > 1.0 ? dy / off * speed : 0.0, &angle, command);
        K_Combat_Fire(tic, command);
        return;
    }

    angle = atan2(brain.y - pose.y, brain.x - pose.x);
    K_Nav_BuildPlainCommand(tic, off > 1.0 ? dx / off * speed : 0.0,
                            off > 1.0 ? dy / off * speed : 0.0, &angle, command);

    if (player->readyweapon != wp_missile)
    {
        if (player->pendingweapon == wp_nochange && player->weaponowned[wp_missile]
         && player->ammo[am_misl] > 0 && tic - press_tic >= PRESS_TICS)
        {
            command->change = 1;
            command->weapon = wp_missile;
            press_tic = tic;
        }

        return;
    }

    // At the top, at rest: down it goes.
    if (mover == K_MOVER_NONE)
    {
        if (off < EDGE_NEAR && floor > SHOT_FEET && tic - press_tic >= PRESS_TICS)
        {
            command->use = 1;
            press_tic = tic;
        }

        return;
    }

    if (mover != K_MOVER_UP && mover != K_MOVER_DOWN)
    {
        return;
    }

    ready = player->pendingweapon == wp_nochange && !player->attackdown
         && player->psprites[ps_weapon].state == &states[weaponinfo[wp_missile].readystate];

    // Where the feet are as the rocket leaves: the player moves before the
    // lift does each tic.
    feet = floor + (mover == K_MOVER_UP ? 1.0 : -1.0) * LIFT_SPEED
                   * (SDL_max(tic - gametic, 0) + SHOT_LEAD);

    if (ready && player->ammo[am_misl] > 0 && tic - fired_tic >= SHOT_AGAIN
     && fabs(feet - SHOT_FEET) <= SHOT_SLACK && fabs(pose.x - PILLAR_X) < 16.0
     && fabs(remainder(angle - pose.angle, 2.0 * 3.14159265358979323846)) < 0.01)
    {
        if (LaneBlocked(&pose))
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "a monster close by in the rocket's way - not fired");
        }
        else
        {
            const mobj_t *mo = Brain();

            command->attack = 1;
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "a rocket through the hole in the forehead, the "
                  "pillar on its way %s - the icon of sin at %d health",
                  mover == K_MOVER_UP ? "up" : "down", mo != NULL ? mo->health : 0);
        }

        fired_tic = tic;
    }
}
