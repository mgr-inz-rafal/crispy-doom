//
// DESCRIPTION:
//	Karp combat: what the bot sees - every
//	monster, and the projectiles in flight - which monster it shoots at,
//	with which weapon, the aiming and firing, and getting out of the way
//	of projectiles.
//
//	Plain C types only: the console (C++) includes this header.
//

#ifndef __K_COMBAT__
#define __K_COMBAT__

#include "k_map.h"
#include "k_nav.h"

#ifdef __cplusplus
extern "C" {
#endif

// A monster alive in the level. The bot knows them all, as a player who
// knows the map would (the user); it shoots only at those it can see.
typedef struct
{
    int type;               // the engine's mobjtype_t
    const char *name;       // "imp"
    k_vec2_t at;
    double angle;           // the way it faces, radians
    double radius;
    int health;
    int awake;              // it has a target: it saw or heard the player,
                            // or fights another monster
    int infighting;         // its target is another monster, alive: it is
                            // left to it, never shot at (a shot would turn
                            // it on the player)
    int attacking;          // winding up an attack or making it
    int hitscan;            // its attack is a bullet, which cannot be dodged
    int visible;            // the player can see it
    int shootable;          // the player's shots would find it (K_Sight_Aim):
                            // more than seeing a row of its pixels
    double z, height;       // its feet, and how tall it is
    double distance;        // from the player
} k_monster_t;

typedef struct
{
    const char *name;       // "imp fireball"
    k_vec2_t at;
    k_vec2_t velocity;      // map units per tic
    double radius;
    int own;                // the player fired it
    int incoming;           // it will pass within reach of the player
    double eta;             // incoming: tics to its closest approach
} k_projectile_t;

typedef struct
{
    int target;             // index into the monsters, -1 if none
    const char *weapon;     // the weapon wanted, NULL if none
    int sawing;             // it is the chainsaw, chosen for the target -
                            // brought up or kept up for it, not one merely
                            // in hand (k_overlay.c's chainsaw lines)
    int alive;              // monsters alive in the level
    int visible;            // of those, seen by the player
    int awake;              // of those seen, awake
    int kills;              // this level, as the level counts them
    int shots;              // fire presses this level
    int died;               // the player died this level
    int battle;             // fighting: the route waits (battle mode)
    int holding;            // holding short of an area that is not safe,
                            // letting its monsters come (k_area.h)
    int hold_area;          // holding: that area, -1 if not holding
    k_vec2_t hold_spot;     // holding: where the player stands, creeping on
    k_vec2_t hold_end;      // to where the creeping ends
    int creeping;           // holding, creeping on: nothing worth fighting
    int wary;               // walking the route warily: awake monsters near
                            // where it goes on (k_combat.c: WARY_*)
    int wary_waiting;       // and standing a while after a fight, for them
                            // to come
    int ducking;            // stepping out of the sight of a blow coming (an
                            // arch-vile's flame, a stream, a homing missile)
    k_vec2_t duck_spot;     // ducking: to where
    int barrel;             // shooting a barrel, at barrel_at
    k_vec2_t barrel_at;
    int volley;             // a rocket volley at a pack: how many in it, 0
                            // none
    int threats;            // projectiles and shots wound up for that could
                            // reach the player (k_threat.h)
    int dodges;             // stepped out of their way out of a fight, this
                            // level
    int missile_hits;       // hits from projectiles this level, and the
    int missile_damage;     // health they took
    int dodgeable_hits;     // of those, seen in time to step out of their
    int dodgeable_damage;   // way
    int foreseen_hits;      // and of those, taken knowingly: every way the
                            // player could have taken cost more
    char text[96];          // what it is doing, for the console
} k_combatstatus_t;

// Called by Karp on every level load.
void K_Combat_Reset(void);

// Once a tic in a level, whoever drives: the monsters and projectiles, what
// the player can see; while the bot drives, the target and the weapon for
// it. Logs the hits the player takes, the monsters that die and its death.
void K_Combat_Tick(int driving);

// For the command that will run as game tic `tic`, built while the bot
// drives: the way to face to shoot the target, from where the player will
// be then (K_Nav_Predict); until a shot pressed for leaves the weapon, what
// it was fired at. Returns 0 when there is nothing to aim at.
int K_Combat_Aim(int tic, double *angle);

// In battle mode, or stepping out of the way of something (a blast, blows,
// a projectile): the velocity to move at (map units per tic), nav holding
// its route - or following it still, for a sidestep on the way. Returns 0
// when nav drives.
int K_Combat_Move(double *vx, double *vy);

// Logs what projectiles took from the player this level, and how often it
// stepped out of their way.
void K_Combat_LogSummary(void);

// What going to (x, y), on a floor at `floor`, would cost in health,
// roughly: the live monsters within 1024 that could see the player there
// (in full within 512, less beyond), each by K_Combat_MonsterCost; asleep
// and facing away, half; a hopeless one awake within 384 whether it sees
// the spot or not, and any awake within 512 that could walk straight there
// (k_combat.c: LURK_REACH). Only the monsters at the spot, not those on the way to
// it (the user: those are met and fought anyway, and move about). boss gets
// the share of it from Cyberdemons and spider masterminds, whom no fight
// soon ends, and from hopeless monsters, never fought. firepower, if not
// NULL, gets what killing the tough ones would take of the firepower in
// hand, weighed alike: 0.5 for half of it (k_combat.c: FIREPOWER_ALL).
double K_Combat_Danger(double x, double y, double floor, double *boss, double *firepower);

// What the live monsters shut in a cage (K_Specials_Cage) would cost in
// health, all of them, awake or not: let out, they come (the user, MADDOOM
// E3M6: a baron on each of two medikits, sealed in, let out together by
// the yellow key room's threshold). firepower as K_Combat_Danger's; count
// gets how many, kind the costliest one's kind (a mobjtype_t, -1 for none);
// either may be NULL.
double K_Combat_CageDanger(int cage, double *firepower, int *count, int *kind);

// The guards an item at (x, y) cannot be had without meeting, whatever is
// fought where the player is: the monsters shut in its cage with it (-1 for
// none), and those standing by it, in sight, within 96 (k_combat.c:
// GUARD_NEAR) - each as K_Combat_MonsterCost. firepower as K_Combat_Danger's.
double K_Combat_Standing(double x, double y, double floor, int cage, double *firepower);

// The player's health and what its armour adds to it, as a fight takes it
// (the share the armour soaks up, while it lasts).
double K_Combat_Means(void);

// What picking up rounds more of each ammo (ammotype_t; NUMAMMO of them,
// within what the player carries) and the weapon (weapontype_t; NUMWEAPONS
// for none) would add to the firepower in hand, as a share of it: 0.5 for
// half as much again, as K_Combat_Danger's firepower measures it - a
// round's damage from the best gun held that fires it, from KEEP_AWAY off
// (k_combat.c); FIREPOWER_ALL when there is none in hand now.
double K_Combat_FirepowerGain(const int *rounds, int weapon);

// How many monsters the player can see within reach of it.
int K_Combat_MonstersWithin(double reach);

// The area with monsters inside, not safe, that the route goes into ahead
// (within 512 along it, past doors shut or not, not the player's own) -
// the one held short of while holding, and once found, kept while a fight
// goes on; -1 if none. A run for an item waits while there is one.
int K_Combat_MonstersAhead(void);

// The nearest awake monster above the weak tier, where the route goes on
// within 768 (the wary walk's, k_combat.c: WARY_*), that the route ahead
// passes nearer than a fight would keep it off - by its place in the list
// (K_Combat_Monster); -1 if none. A run for an item waits for its fight.
int K_Combat_ToughOnWay(void);

// The nearest awake monster above the weak tier, no boss, fighting another or
// not, that the route ahead passes within its blows' reach, out to BARRED_WAY
// along it; -1 if none. The run for an invulnerability sphere waits for it.
int K_Combat_WayBarred(void);

// Whether the weapon (weapontype_t), with ammo, would kill in time a monster
// awake that the player is outgunned by - one the guns and rounds it holds
// cannot kill (k_combat.c: hopeless), which is not fought but kept off; 0
// when there is none. Its ammo and the weapon are then running out
// (k_items.h).
int K_Combat_Beats(int weapon);

// Set by the brain: the kind of monster (a mobjtype_t; -1 for none) that
// must die for the level to go on - a boss. Met as one the player cannot
// kill with what it holds (hopeless), it is fought anyway once nothing that
// would beat it is left to fetch (k_items.h: beats).
void K_Combat_Needed(int type);

// Whether a monster of the kind (a mobjtype_t) is left alone now as one the
// player cannot kill with what it holds (hopeless) - not fought anyway as
// the one the level needs dead.
int K_Combat_Hopeless(int type);

// Whether a hard fight is on, or was within the last few seconds: in sight,
// awake, a Cyberdemon, a spider mastermind, an arch-vile or a monster the
// player cannot kill with what it holds (hopeless), or a crowd. What an
// invulnerability sphere is for (k_items.h: invuln).
int K_Combat_HardFight(void);

// The kind (a mobjtype_t) of a boss on the player - a Cyberdemon, a spider
// mastermind, an arch-vile awake in sight and not fighting another, or one
// that hurt the player - now or within the last 15 s; -1 if none.
// What makes an invulnerability sphere worth a run out of a fight
// (k_items.h: escape).
int K_Combat_Boss(void);

// The way left to the level's exit, nothing else to do first; -1 if there is.
// From the brain, each tic.
void K_Combat_ExitLeft(double left);

// Whether there is a spider mastermind, or any boss before the exit, to run
// past rather than fight (k_combat.c: PAST_REACH, PAST_EXIT): the brain breaks
// off the fight for it (K_Combat_Escape), does not fall back, and fetches
// nothing that is not nearly on the way.
int K_Combat_RunPast(void);

// Whether the player is invulnerable for long enough to chase a boss:
// combat closes in on one in sight, never keeping it off, and the brain goes
// after it out of sight. Once not, the boss is kept off and hidden from
// again, before it wears off.
int K_Combat_Chasing(void);

// Whether the player is invulnerable for INVULN_BOLD more at least (the
// user: nothing to protect itself from - no retreat, no cover, no run out
// of a fight for health, no fall back; all of it again before it wears off,
// to have the time to get away). Monsters are still kept off: the E3M9
// Cyberdemon, 190 off as it wore off.
int K_Combat_Invulnerable(void);

// Whether the awake monsters in sight are too many for the player
// (OUTMATCH_SHARE of its health and armour): fought from cover, or hidden
// from.
int K_Combat_Outmatched(void);

// The kind (a mobjtype_t) of the toughest monster - of the tough tier: a
// mancubus, an arch-vile, a baron, the spider mastermind, the Cyberdemon -
// that a player teleported to (x, y) would kill there (PIT_StompThing: their
// boxes overlap); -1 if none.
int K_Combat_OnSpot(double x, double y);

// Set by the brain while it goes through a teleporter to land on (x, y) and
// kill what stands there (on; 0 for none): those monsters are left alone - no
// target, not kept off nor hidden from, their area no hold's.
void K_Combat_Telefrag(int on, double x, double y);

// Set by the brain while it goes for a crusher's line, and while it waits
// for the crusher (the line; -1 for none): the monsters shut in under it
// (K_Specials_Crushes) are left alone - no target, not kept off, not walked
// warily past; the crusher kills them, no ammo spent - but one within reach
// of its blows.
void K_Combat_Crushing(int line);

// Set by the brain while it goes for health with health CRITICAL, or dashes
// for a weapon or ammo close by, with why ("health CRITICAL, going for
// health"); NULL when not: no fight is started, one going on is broken off,
// and the player runs, shooting on the way (fleeing).
void K_Combat_Escape(const char *why);

// Set by the brain while it passes a lift or a door that goes back by itself
// (on; 0 when not): the route is not walked warily (k_combat.c: WARY_*).
void K_Combat_Hurry(int on);

// Set by the brain while it wants the barrel at (x, y) out of the way: shot
// at from where the player is, once no monster is to be shot, with a weapon
// that pops it (brought up if need be). It must be in reach of the shots,
// and its chain clear of the player.
void K_Combat_ShootBarrel(int on, double x, double y);

// How many barrels within reach of (x, y) are shot and about to blow up.
int K_Combat_BlastsPending(double x, double y, double reach);

// Whether the player is running on through a stretch thick with barrels
// (k_combat.c: MINE_BARRELS): no detour meanwhile.
int K_Combat_AmongBarrels(void);

// Whether a point lies in the thick of the barrels, with monsters left alive
// to set them off: nothing there is worth a detour.
int K_Combat_ThickWithBarrels(double x, double y);

// Two giants the player sets on each other (k_combat.c: GIANT_*): whether
// there are any; the spots to do it from, best first, with what each costs
// (in units walked), where combat finds none to walk to straight - none
// otherwise, and the count returned; how far the nearer of the two is from
// (x, y); and no way to any of the spots, the two fought as any.
int K_Combat_Giants(void);
int K_Combat_GiantSpots(const k_vec2_t **spots, const double **costs);
double K_Combat_GiantDistance(double x, double y);
void K_Combat_NoGiantSpot(void);

// After nav built the command: brings up the weapon wanted, and fires if,
// after the command's turn, the player faces the target, and the shot is
// safe both from there and from where it leaves the weapon. Leaves alone a
// command in which nav uses, fires or changes weapons itself.
void K_Combat_Fire(int tic, k_command_t *command);

// What a kind of monster (a mobjtype_t) is called: "baron of hell".
const char *K_Combat_KindName(int type);

// What a fight with a kind of monster takes in health, roughly; 0 for one
// never fought (Commander Keen).
double K_Combat_KindCost(int type);

// Whether a kind of monster is of the weak tier: zombiemen, shotgun guys,
// chaingunners, SS, imps, lost souls, demons, spectres.
int K_Combat_Weak(int type);

// What a monster (by its place in this tic's list) is counted at where a
// route or an item is judged: its kind's cost, four times that for a
// hopeless one left alone - there is no fight with it.
double K_Combat_MonsterCost(int index);

int K_Combat_MonsterCount(void);
const k_monster_t *K_Combat_Monster(int index);
int K_Combat_ProjectileCount(void);
const k_projectile_t *K_Combat_Projectile(int index);

const k_combatstatus_t *K_Combat_GetStatus(void);

#ifdef __cplusplus
}
#endif

#endif
