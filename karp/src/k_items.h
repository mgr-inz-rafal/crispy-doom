//
// DESCRIPTION:
//	Karp items: every item lying in the level -
//	health, armour, ammo, weapons, power-ups; keys are the brain's - and
//	what picking each up would be worth now, as a detour the player may
//	make for it.
//
//	Plain C types only: the console (C++) includes this header.
//

#ifndef __K_ITEMS__
#define __K_ITEMS__

#include "k_map.h"

#ifdef __cplusplus
extern "C" {
#endif

// The spots on other floors kept for an item (k_item_t: off).
#define K_ITEM_OFF 4

typedef enum
{
    K_ITEM_HEALTH,
    K_ITEM_ARMOUR,
    K_ITEM_AMMO,
    K_ITEM_WEAPON,          // a backpack too
    K_ITEM_POWER,           // power-ups
} k_itemkind_t;

typedef struct
{
    k_vec2_t at;
    const char *name;       // "medikit"
    k_itemkind_t kind;
    int present;            // still lying there
    int dropped;            // dropped by a monster (half the ammo)
    int reachable;          // some spot the player can stand at touches it
                            // (K_Graph_PickupSpot): not under a tree, say
    k_vec2_t spot;          // reachable: where to go to pick it up
    k_vec2_t off[K_ITEM_OFF];   // reachable: spots on the floors around that
    int num_off;                // touch it too (K_Graph_PickupSpotsOff) - for
                                // one on a ledge, or in a recess too low to
                                // stand in
    double worth;           // what picking it up would give now, roughly in
                            // health points; 0 if the player would not pick
                            // it up, or it would give nothing that matters
    double together;        // with the items beside it, picked up on the same
                            // trip
    double danger;          // what the monsters guarding it would cost in
                            // health (K_Combat_Danger), beyond those that see
                            // the player where it stands (fought anyway); a
                            // quarter for a weapon not held while nothing
                            // better than the pistol is. The guards,
                            // reachable and spot looked at about once a
                            // second while it is worth anything
    double firepower;       // what killing its tough guards would take of the
                            // firepower in hand (0.5: half), beyond those
                            // fought where the player is anyway, less what
                            // the item adds to it (ammo, a weapon)
    int costly;             // that is too much for now (k_items.c:
                            // GUARD_FIREPOWER): left, reach 0
    double reach;           // how far out of its way the player may go for
                            // it and those beside it now, the danger taken
                            // off, in map units of detour (0: none, or out
                            // of reach)
    int urgent;             // worth breaking a fight off for, close by:
                            // health when LOW or CRITICAL (a stimpack's worth
                            // at least, with those beside it), a weapon the
                            // player lacks, and the ammo for a strong weapon
                            // while firepower is LOW or CRITICAL (any, while
                            // ammo is LOW), from ammo, a weapon or a backpack;
                            // a radiation suit, the floors ahead taking too
                            // much of the health (K_Items_FloorsAhead)
    int escape;             // urgent, and worth leaving a fight for however
                            // far: the health, when LOW or CRITICAL, the
                            // ammo when ammo is LOW or firepower CRITICAL,
                            // and invulnerability with a boss on the player
                            // (K_Combat_Boss)
    int first;              // a weapon better than the pistol while nothing
                            // better is held (a pistol start), or one not
                            // held that beats a monster the player is
                            // outgunned by (beats): goes before other
                            // items, but for health when CRITICAL (E3M8:
                            // the plasma rifle passed for the rockets
                            // nearer, one at a time, all over the map)
    int power;              // a rocket launcher, plasma rifle or BFG not
                            // held: a long way at least (k_items.c:
                            // POWER_REACH), and in the sweep before the
                            // exit gone for through any number of fixes
                            // (k_brain.c: CHAIN_MOST)
    int suit;               // a radiation suit: the brain weighs it only by
                            // the floors it would keep out on the way on;
                            // never swept
    int spare;              // a radiation suit left lying for now
                            // (K_Items_SuitPaced): worth nothing, and gone
                            // round on the way where there is room (k_nav.c)
    int beats;              // worth anything, it gives what would kill a
                            // monster the player met that what it holds
                            // cannot (K_Combat_Beats): running out
    int invuln;             // an invulnerability sphere: worth something only
                            // in a hard fight (K_Combat_HardFight) or with a
                            // boss on the player (K_Combat_Boss), then worth
                            // breaking it off for close by (urgent), dashed
                            // for through monsters; with a boss, run for
    int swept;              // it goes on to the next level and the player is
                            // short of it (k_items.c: SWEEP_STOCK): health,
                            // armour, ammo, a weapon, a backpack (and for an
                            // explorer what it picks up, but a radiation
                            // suit) - worth a long way while the brain
                            // sweeps before the exit
    int by_exit;            // it lies by a walk-over exit line
                            // (K_Specials_ByExitLine): not gone for, nor
                            // swept for - the player may run on over the line
    int under_crusher;      // it lies under a crusher (K_Specials_UnderCrusher):
                            // not gone for, nor swept for - a trap
} k_item_t;

// Called by Karp on every level load.
void K_Items_Reset(void);

// Once a tic in a level, after the condition and combat: which items still
// lie where, and their worth now. Items keep their index for the level; one
// dropped later (a monster's clip) gets a new one.
void K_Items_Tick(void);

// Set by the brain while it sweeps the level it is about to leave, the
// arsenal going on to the next: what is short (swept) is worth a long way.
void K_Items_Sweep(int on);

// -karpattitude explorer: every power-up and weapon the player would pick
// up is worth a detour, and a sweep (k_items.c: EXPLORE_WORTH) - but a
// radiation suit, only for the floors it keeps out (k_brain.c: SUIT_GAIN).
void K_Items_Explore(int on);

// Set by the brain while a trap lies on the way that the player is not in
// shape for (k_brain.c: TRAP_*): health is worth any detour, as at LOW in a
// fight - where there is any unguarded.
void K_Items_TrapAhead(int on);

// Set by the brain while the floors that hurt on the way would take too much
// of the health (k_brain.c: FLOORS_SHARE): health is worth any detour, as
// before a trap, and a radiation suit is urgent.
void K_Items_FloorsAhead(int on);

// Whether radiation suits are left lying for now: one worn (or
// invulnerability) has more than 10 s left - a suit picked up then would
// throw that time away (k_items.c: SUIT_NEXT).
int K_Items_SuitPaced(void);

// How many items lying about are worth a sweep (swept) from where the
// player is - a guess: a spot touches them, they are not too well guarded,
// and the detour a sweep allows for each covers there and back as the crow
// flies.
int K_Items_Sweepable(void);

int K_Items_Count(void);
const k_item_t *K_Items_Get(int index);

// What the item a monster of the engine's mobjtype_t drops when it dies
// would be worth now: a zombieman's or SS's clip, a shotgun guy's shotgun,
// a chaingunner's chaingun; 0 for the rest.
double K_Items_DropWorth(int type);

#ifdef __cplusplus
}
#endif

#endif
