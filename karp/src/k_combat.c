//
// DESCRIPTION:
//	Karp combat, the first of it:
//	shooting on the way.
//
//	Each tic the monsters and projectiles are listed from the thinkers,
//	and Karp's own sight checks tell which monsters the player can see.
//	The target is the one scoring best: one within reach of its blows or in
//	the way first, then the most dangerous kinds (hitscanners; a pain
//	elemental before the lost souls it spits out), awake ones,
//	attacking ones, near ones, those that drop what the player wants (a
//	shotgun guy, out of shells); far ones are left alone (the user: chasing
//	a far hitscanner wastes time and ammo), and so are tough ones whose
//	shots can be sidestepped across a large room (a cacodemon, a baron).
//	One that cannot come at the player (behind bars, on a ledge) is shot
//	at on the way, a shot or two, and never fought - unless it is a gunman,
//	or the player is comfy, with health and ammo to spare, or its blow has
//	just hurt the player (from a pit below a ledge: it can come after all),
//	or it stands where the route goes on to: there it can.
//	The weapon is the one that would hurt it most a tic, counting no more
//	than kills it, brought up only when clearly better than the one in
//	hand (a switch takes about 0.9 s), and never instead of one whose next
//	shot should kill the target. The pistol is the last resort: for
//	monsters with little health sniped at from far off, not closing in,
//	with the area clear, and when nothing better can hurt the target; the
//	bare fist comes after it, and melee is for weak monsters only, swung
//	with the monster's middle in reach, the player pushing into it. Rockets
//	and cells are kept for the tough monsters left (barons, arch-viles,
//	mancubi, the Cyberdemon, the spider mastermind) while there are no more
//	than their health takes, and some for the levels ahead: the weaker ones
//	get the other guns, unless they press the player - or, with rockets to
//	spare and health to spend, the player is daring (DARING_HEALTH): a
//	little of its own blast taken, the weak ones get rockets too, but one
//	alone never has the launcher brought up for it. Nav
//	faces the target wherever it
//	does not need the facing itself, and the weapon fires once the facing
//	after a command's turn is on the target.
//
//	Fight or avoid: a monster the guns and rounds held cannot
//	kill - too few, or too slow - is no target; one in sight near is kept
//	off, out of its sight, with nothing shot at it, and what would kill it
//	is gone for (K_Combat_Beats). With a boss the level needs dead, only the
//	ammo beyond what it takes counts against the others (BOSS_MARGIN).
//
//	Infighting: a monster fighting another is no target - a shot
//	would turn it on the player - but kept off as any; not the boss the level
//	needs dead (the user, E3M8: the spider mastermind fought the baron, the
//	bot stood in the open doing nothing, its stray bullets hitting it - busy,
//	it keeps its target 100 tics after each hit it takes); but one standing
//	in the player's way, close, is kept off a while to let it move, and
//	fought if it does not (UpdateBlocker). Telefrags: what stands
//	where the brain goes to land by a teleporter is left alone, its death on
//	its way (K_Combat_Telefrag). Invulnerable, the player fights far
//	monsters too and begins no hold (INVULN_BOLD); a hard fight is what a
//	sphere is for (K_Combat_HardFight).
//
//	Pistol and chaingun shots stray only when the trigger is held through
//	a shot (P_GunShot is accurate while refire is 0): far off they are
//	tapped, fired only from the ready state. The plasma rifle is held: let
//	go, it pauses 20 tics after each ball - mid-burst the trigger stays down
//	while the aim is near. Rockets are fired only where they would burst
//	well clear of the player, as the blast measures it, their path clear of
//	walls and other monsters, no lost soul near, and not while the player
//	is about to move as that cannot tell (ducking, retreating, a run); and
//	only at tough monsters, or bunched ones, unless the player is
//	invulnerable. A BFG ball's spray leaves from where the player stands
//	once it has burst: from the press till then the player is committed to
//	it - what the spray would find kept in sight (BFG_HOLD), no duck begun
//	but from what dodging cannot help or could kill (BFG_SUFFER).
//
//	Rocket volleys: at an awake pack far off, any monsters in
//	it, with nothing near the player, the rockets to spare - beyond those
//	kept for the levels ahead and, with no tough one in it, for the tough
//	ones - as many as its health takes, planned as it begins; each at the one
//	of it the rocket would do the most at then. A fight, the route waiting;
//	broken off once the pack spreads out or anything awake comes near.
//
//	Barrels: never set off near the player, by a shot that could
//	graze one (spread counted, and those behind the target) or a blow; kept
//	away from in battle. Shot on purpose, from a safe distance, when the
//	blast is worth more than a shot at the target, when one by the route
//	ahead could be set off by monsters as the player passes (if cheap), or
//	when the brain wants one out of the way. One a monster's shot has hit
//	already is primed: kept away from as one going off, and popped first.
//
//	Battle mode, as a human who is not speedrunning plays (the
//	user): a monster near enough to matter, awake, or asleep but close,
//	is fought before going on. The route waits (K_Nav_Pause); the player
//	faces the target, sticks with it until it is dead (a wounded one
//	first), and strafes side to side near where the fight began, backing
//	off from monsters that come close - the tougher the kind, the further
//	it is kept off: a baron is shot from afar, the player backing off as
//	far as it takes, toward room to back off further, and pressed hard
//	where there is none, retreating to open floor nearby - never over a
//	drop, onto a floor that hurts, or over a walk-over line that would
//	change something for good (a teleport line from behind, a lift that
//	comes back, the lights do not).
//	Once nothing has been worth shooting for a second, nav
//	plans its route again from where the player is. A target that has not
//	lost health for a while (out of reach of the shots) is left alone for
//	a time. Nav busy at a door, lift or switch, or running a jump, the
//	player shoots from where it is, as on the way. Hurt there by a monster
//	in reach of its blows that the shots cannot find (an imp clawing down
//	at a lift: vanilla's blows reach any height), the player steps away
//	from it, the route waiting.
//
//	Projectiles (k_threat.h): each way the player could move is
//	followed a second ahead against what flies at it or is about to - a
//	shot a monster winds up for is aimed at where the way puts the player
//	then - and costs the health its hits would take, a hit that could kill
//	far more. In battle that is one more part of each way's score; out of
//	a fight the route's way is judged, and when it would be hit the
//	cheapest way is taken: a sidestep on the way, or, if a hit could kill,
//	any way, the route waiting.
//
//	Escaping: while the brain goes for health with health
//	CRITICAL, or dashes for a weapon or ammo close by, no fight is started
//	and one going on is broken off; the player runs for it, shooting on the
//	way at what it sees - but not with a monster in reach of its blows,
//	which is fought first.
//
//	Holding: walking the route out of an area with no
//	monsters inside (k_area.h) toward one with monsters inside, the route
//	waits short of the way in, the player facing it and fighting what
//	comes or shows itself - a door pressed, then stood back from as it
//	rises - and, with nothing worth fighting, creeping slowly on to the way
//	in and a little past it; once there with still nothing worth fighting,
//	or the area safe, it goes in - and at once, under fire from monsters
//	elsewhere, which waiting does not bring. Runs for items wait while such
//	an area lies ahead (K_Combat_MonstersAhead). Never short of a boss's
//	area (the Cyberdemon, the spider mastermind), nor creeping toward it.
//
//	Cover: blows that need the monster to see the player -
//	an arch-vile's flame, an arachnotron's or the spider mastermind's
//	stream, a revenant's homing missile - are ducked out of sight of, just
//	in time, to the nearest spot it does not see that the player can get to
//	straight; and in battle each way the player could step counts what the
//	other monsters that would see it there cost: it fights from where the
//	fewest can shoot it. Those bosses are fought from beside cover, a step
//	out of their sight - and so is any fight while the player is outmatched,
//	the monsters on it costing more than half of what it has (a pack met as
//	a boss); with no cover in reach, it hides from the pack round a corner
//	and waits for them there, to come one by one.
//
//	Danger: what going to a spot would cost in health - the
//	monsters that could see the player there, each by what a fight with its
//	kind takes. A guarded medikit loses to a lonely one.
//

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "SDL.h"

#include "d_main.h"
#include "doomdef.h"
#include "doomstat.h"
#include "m_misc.h"
#include "p_local.h"

#include "k_area.h"
#include "k_combat.h"
#include "k_condition.h"
#include "k_graph.h"
#include "k_items.h"
#include "k_log.h"
#include "k_salt.h"
#include "k_sight.h"
#include "k_specials.h"
#include "k_threat.h"

#define K_PI 3.14159265358979323846
#define ANGLETURN_PER_RADIAN (65536.0 / (2.0 * K_PI))

// The blows ducked from (DUCK_EARLY).
extern void A_VileAttack();
extern void A_BspiAttack();
extern void A_SPosAttack();
extern void A_CyberAttack();
extern void A_Explode();

// Monsters further off are not sight-checked: far beyond any target.
#define SIGHT_REACH 2048.0

// Targets: none further than TARGET_REACH, asleep ones only within
// ASLEEP_REACH. The current target scores TARGET_STICK times more, and a
// wounded one up to WOUNDED more again, nearly dead: enough to finish it,
// not so much that a monster coming close is left alone (the user: a
// zombieman walked up a corridor unshot while the bot kept to a wounded
// target further off). One the aim must turn far round to scores less, by
// the angle from the target's way, not the facing: turning to a new
// target, the facing still on the old one scored it the more again (E3M2:
// a shotgun guy winding up behind the player and a lost soul ahead took
// turns as the target every 3 tics, the strafe turning round with each).
#define TARGET_REACH 1024.0
#define ASLEEP_REACH 512.0
#define TARGET_STICK 1.3
#define WOUNDED 0.5

// Monsters with no bullets - their shots can be sidestepped - and more than
// LEAVE_HEALTH left are left alone beyond LEAVE_REACH (LEAVE_KEEP for the
// target already, or it flips at the edge): a cacodemon or a baron across a
// large room is little threat, and fighting it there spends the ammo the
// hitscanners further on need (the user: the last bullets spent on a
// cacodemon that was no threat, then death to a shotgun guy). It is fought
// once it comes close, or stands in the way. Not the arch-vile, whose flame
// no sidestep escapes, nor the pain elemental, whose lost souls keep coming.
#define LEAVE_REACH 512.0
#define LEAVE_KEEP 640.0
#define LEAVE_HEALTH 100

// A target lost and found again within REGAIN_TICS is no new one: the time
// it has gone unhurt and the shots that missed it count on (MAP03: a
// spectre in a pit, a sliver of it showing over the rim as it moved, was
// lost and found 42 times in 30 s, each time anew, and never left alone).
#define REGAIN_TICS 70

// A monster that drops what the player wants scores a whole time more for
// each DROP_WORTH its drop is worth (k_items.h), counting no more than
// DROP_MOST (the user, Doom II MAP03: out of shells, a shotgun guy is four
// shells for one; MAP04: with three times the score at a pistol start, a
// shotgun guy 445 off was shot at while a zombieman stood in the way).
#define DROP_WORTH 25.0
#define DROP_MOST 25.0

// A monster within CLOSE_REACH - in reach of its blows, or in the way -
// scores CLOSE_FIRST times more (a monster within melee reach
// goes first; MAP04: a zombieman in the way held the bot 1.1 s, unshot).
// One fighting another in the player's way - within CLOSE_REACH, the
// route's next WAY_AHEAD through its box - is a blocker (UpdateBlocker; the
// user, E4M2: an imp fighting a monster afar, in the 64-wide corridor at the
// top of the stairs west of the cross, never shot; the bot pushed on it,
// stepped aside and back, its goals failed, and it stood there - "maybe we
// should eventually attack such a monster"). First it is kept off as a
// hopeless one is (Avoided: the route waits, others fought meanwhile), up to
// BLOCK_WAIT, while it stays on the route within BLOCK_AHEAD: let it move,
// its fight undisturbed (the user: "attacking a baron in such a situation
// would be deadly - it will retaliate badly"). Still there after, it is
// fought as any - but a hopeless one, kept off still. Not one fighting
// beside the way: their fight goes on.
#define CLOSE_REACH 96.0
#define WAY_AHEAD 128.0
#define BLOCK_AHEAD 512.0
#define BLOCK_WAIT (6 * TICRATE)
#define CLOSE_FIRST 4.0

// While a pain elemental the shots can find is within TARGET_REACH, and not
// left alone, lost souls score SOUL_SHARE: it spits them out as fast as they
// die, so it goes first, even past souls within CLOSE_REACH, unless it is far
// off and they are on the player (the user).
#define SOUL_SHARE 0.25

// Battle mode: for a target awake within BATTLE_REACH (asleep ones are
// targets only near anyway), in sight for SIGHTED_TICS in a row (a glimpse
// through a window is no fight: Doom II MAP02, monsters 420 units off
// showing for a tic or two, stopped the bot 58 times); over once there has
// been none for BATTLE_CALM tics. A target that loses no health for
// STALEMATE_TICS is left alone for IGNORE_TICS.
#define BATTLE_REACH 512.0
#define SIGHTED_TICS 8
#define BATTLE_CALM 35
#define STALEMATE_TICS 175
#define IGNORE_TICS 350
#define MAX_IGNORED 16

// A target MISS_SHOTS shots have not hurt is out of reach of them, as far
// as can be told (a sliver of it through a gap, the autoaim missing it): it
// is left alone for MISS_IGNORE_TICS (the user). Those of a projectile still
// in the air at it aside (InFlight; the user, E2M8: plasma at the
// Cyberdemon 450 off, a ball every 3 tics, each flying 18 - left alone
// after the fifth, before the first had got there, 7 times; with nothing to
// shoot, the bot crept on toward it).
#define MISS_SHOTS 5
#define MISS_IGNORE_TICS 70

// Moving in battle: at STRAFE_SPEED, one way for STRAFE_MIN to STRAFE_MIN +
// STRAFE_SPREAD tics, then the other; within LEASH of where the fight began;
// away from awake monsters nearer than KEEP_AWAY - or than their kind's own
// distance, if further (kind_t: keep) and they can come at the player - by
// KEEP_PUSH for each KEEP_AWAY nearer than that. Each way is tried at
// MOVE_LOOK ahead, in MOVE_WAYS directions.
//
// Kept off (the user: a baron fought point blank cornered the bot against a
// wall and clawed it to death; another, in a cramped place, it could hardly
// step aside from, and it died to a demon in its way - a baron shot from a
// long way off, even with the shotgun, is easy): the further a monster
// keeps the player off the more dangerous its kind, and the nearer it is
// inside that, the harder it pushes. Nearer than its own distance it
// presses the player: there is no leash, where the fight began moving along
// as the player backs off - at DODGE_SPEED, not STRAFE_SPEED (CORNER_*) -
// and each way scores ROOM_WEIGHT for each
// KEEP_AWAY it presses more as there is room on along it to back off
// further, out to ROOM_REACH (cornered, the player slips along the wall and
// round it, not into the corner). Rockets wanted - or the only gun but the
// pistol, against what they are for (RocketsFor) - keep the target
// ROCKET_ROOM beyond where rockets stop (ShotDamage), and each way scores
// ROCKET_TOWARD less as it goes toward it: running at it, rockets burst
// nearer (RocketGain). The target of a
// melee weapon (MeleeFor) is not backed off from: it must come close - its
// middle less than MELEE_IN inside the weapon's reach, each way scores
// MELEE_TOWARD as it goes toward it (strafing alone, the player soon leaves
// its reach): pushed into it (the user, E2M9: "the chainsaw kept missing the
// cacodemon - push forward"; the push ended at its front 48 off, its middle
// 79, and the saw reaches 64 to the middle). And
// no step in a fight, nor a sidestep or step away out of one, crosses a
// walk-over line that would change something for good (Trips; as creeping,
// CreepStops) - a lighting line, a WR lift or door that goes back by
// itself, a teleporter crossed from behind may be: backing off goes further
// than strafing. The way taken the tic before scores up to MOVE_KEEP more,
// as the way goes along it: two ways nearly alike in score do not take
// turns (the user, E3M2: "the bot just shakes left and right close to the
// wall or even in open space" - by a corner, the way ahead lost the target
// from sight, the bot stepped back the other way, and the way ahead had it
// in sight again, a turn round every tic or two).
#define MOVE_KEEP 0.4
#define STRAFE_SPEED 10.0
#define STRAFE_MIN 20
#define STRAFE_SPREAD 30
#define LEASH 128.0
#define KEEP_AWAY 192.0
#define KEEP_PUSH 2.0
#define ROOM_REACH 160.0
#define ROOM_STEP 16.0
#define ROOM_WEIGHT 1.0
#define ROCKET_TOWARD 1.0
#define MELEE_TOWARD 2.0
#define MAX_PUSHERS 32
#define MAX_TRIPS 64
#define MOVE_LOOK 32.0
#define MOVE_WAYS 16

// Retreating (the user, E3M9: barons fought in a cramped room, a bigger room
// nearby; E3M4 too, a baron's balls from 90 off, too near to step aside
// from; E3M9, teleported among three cacodemons, their balls from 60 to 100
// off): pressed hard - a monster RETREAT_PRESS times KEEP_AWAY or more
// inside its own distance - for RETREAT_AFTER, off open floor (a wall within
// RETREAT_OPEN), backing off does not work where the player is (a wall, a
// corner, a small room). Not by one that only bites: it follows the player
// anywhere, and a run from it is a run with it at the back (E3M5: a demon
// 74 off kept up with the retreat, biting, from 100 to dead in 2 s; backing
// off, the player shoots it). It retreats to open floor: the middle of a cell
// with no wall within RETREAT_OPEN, RETREAT_GAIN further from what presses
// it than the player is, walked to through open crossings within
// RETREAT_REACH, the way and the spot never nearer to any awake monster that
// can come at the player (Reaches: within reach of its blows too) than
// RETREAT_CLEAR (than the player is, if nearer: E3M5, retreating from a
// demon past three imps, clawed and burned from 84 to 15) - each crossing
// at its middle, or where that is not clear so, at the clear point along it
// nearest the middle (CrossAt); the nearest,
// what other monsters would see of it counted (Exposure). The fight goes
// on, shooting on the way; a step that
// something flying would hit is left to the fight's own move. Over once
// there (RETREAT_NEAR), once nothing has pressed for RETREAT_CALM, or after
// RETREAT_MOST; not again for RETREAT_AGAIN, nor looked for again for
// RETREAT_LOOK when none was found.
#define RETREAT_PRESS 0.5
#define RETREAT_AFTER (TICRATE / 2)
#define RETREAT_OPEN 128.0
#define RETREAT_GAIN 128.0
#define RETREAT_REACH 768.0
#define RETREAT_CLEAR 128.0
#define RETREAT_NEAR 32.0
#define RETREAT_CALM (TICRATE / 2)
#define RETREAT_MOST (4 * TICRATE)
#define RETREAT_AGAIN (3 * TICRATE)
#define RETREAT_LOOK TICRATE
#define RETREAT_POINTS 32

// In a standoff with a hopeless monster (AVOID_PAST) that sees the player
// for RETREAT_AFTER, backing off in its sight is no answer to bullets or
// rockets (E3M8: the spider mastermind, kept off at 500 in an open arena,
// shot the bot from 100 to dead in 3 s; no cover reachable before its next
// burst, the duck's test, was found): it retreats out of its sight - the
// nearest cell's middle it does not see, within HIDE_REACH through open
// crossings, the way clear of awake monsters as above, however long getting
// there takes. Over once there, once out of its sight for RETREAT_CALM, or
// after RETREAT_MOST. With none found, logged once for that monster. (The
// user, E4M1: kept off a hopeless baron 9 s in its room, then passed at 53
// and clawed dead - "didn't try to fight, but also didn't try to escape".
// In 14 runs from that level's start the hides that failed had looked no
// further than the player's own cell or the next: its ways out, but the
// blocking lines and the gaps between pillars, were all held clear of every
// awake monster within 1150, 5 to 29 of them - imps behind windows and on
// ledges that could not come too - each judged at its middle, a wide
// opening by its middle beside the baron, its ends far from it.)
#define HIDE_REACH 1024.0
#define RETREAT_SAMPLES 5
#define RETREAT_INSET 32.0

// Dead ends (the user, MUJDOOM MAP03: "it reverses back to the narrow alcove
// when the monster closet opens" - switch 198 at the end of a corridor 64
// wide and 208 long opens a closet off the hall it leaves; a baron came out,
// and backing off from it took the bot down the corridor, where its balls
// could not be stepped aside from, and clawed it at the end, 16 runs of 16;
// MAP02 the same into the alcoves of a hall). A way out of a cell is a dead
// end when, gone through, no floor further than DEAD_END_REACH walked from
// it can be reached without coming back through that cell - through
// crossings open now (a shut door is a wall in a fight), no jump nor
// teleporter, no floor that hurts unless the player stands on one: a
// corridor, an alcove, a closet, however the map's sectors and cells are cut
// (DeadEnd, DEAD_END_CELLS searched at the most). Pressed (KEEP_PUSH), a step
// whose way out of the player's cell within ROOM_REACH goes into one scores
// DEAD_END_COST less: backing off goes along the hall instead - unless every
// way does. Pressed in one already - the player's cell's side of a crossing
// is one - every step but those out through that crossing (its mouth's way)
// scores DEAD_END_COST less: out first, while the player is nearer that
// crossing than what presses it (MAP03 again: the switch at the corridor's
// end worked, the closet opened, the baron came while the bot fought the
// chaingunners from the corridor, 3 runs of 8; with the mouth blocked, it is
// fought from where the player is). No retreat nor hide ends in one
// (FindRetreat): what presses follows the player in.
#define DEAD_END_REACH 384.0
#define DEAD_END_CELLS 192
#define DEAD_END_COST 8.0

// Open floor is floor with no wall within OPEN_REACH.
#define OPEN_REACH 64.0

// The highest step the player climbs.
#define MAX_CLIMB 24.0

// Fired when the facing is within this share of the target's radius of its
// centre, seen from the player, or MIN_TOLERANCE radians.
#define AIM_SHARE 0.8
#define MIN_TOLERANCE 0.005

// With salt (k_salt.h) the aim wanders across a monster, up to AIM_SALT of
// its radius either side of its centre - well within AIM_SHARE - to a new
// point every AIM_SALT_TICS.
#define AIM_SALT 0.4
#define AIM_SALT_TICS 8

// Pistol and chaingun shots are tapped beyond this distance.
#define TAP_DISTANCE 192.0

// The plasma rifle fires again only with the trigger down as a shot ends
// (A_ReFire, as S_PLASMA2 begins); let go then, it waits out S_PLASMA2's 20
// tics - six balls' time (the user, E2M9: "it shoots a short burst at a
// cacodemon and then tries to shoot again, but the weapon has a cooldown;
// with the plasma it's better to keep the trigger on"). Mid-burst the
// trigger stays down while the facing is within PLASMA_HOLD times the
// aim's tolerance of the target, no barrel is at risk and the balls' way is
// clear (BallClear), whatever else would let go of it: a ball astray costs
// a cell, a burst broken 0.6 s - but a doorway's side takes every ball.
#define PLASMA_HOLD 3.0

// A weapon is brought up only if it rates SWITCH_GAIN times the one in
// hand, and not within SWITCH_WAIT tics of the last switch; if the one in
// hand cannot hurt the target at all, after SWITCH_TICS. A switch takes
// about 0.9 s (Doom II MAP02: with a gain of 1.3, 24 switches in a minute).
#define SWITCH_GAIN 2.0
#define SWITCH_WAIT 105
#define SWITCH_TICS 35

// One that rates SWITCH_FAST_GAIN times the one in hand is brought up after
// SWITCH_TICS (MAP02: the pistol, up for a shotgun guy 630 off, stayed 2 s
// more against zombiemen and shotgun guys 40 to 90 off). And none is, while
// the next shot of the one in hand should kill the target: rated no more
// than kills it, a super shotgun looked slower than the pistol against a
// wounded shotgun guy 158 off (MAP02), and was put away for it. In Doom a
// switch takes time; mid-fight it is for when it really pays (the user).
#define SWITCH_FAST_GAIN 3.0

// The pistol is the tool of last resort (the user, Doom II MAP03: the bot
// brought it up for imps, and closed in on a chaingunner with it). It rates
// PISTOL_SHARE of its damage, and is put away after SWITCH_TICS, unless no
// other weapon but the bare fist can hurt the target, or it is SNIPE_REACH
// off or more (SNIPE_KEEP with the pistol in hand already: MAP03, it came
// up for an imp 643 off and went again a second later at 581) with no more
// than SNIPE_HEALTH left, sniped at: a zombieman, shotgun guy, chaingunner,
// imp, SS or lost soul, or anything worn down that far - never a spider
// mastermind or a mancubus, which would take too long (the user). Never
// one closing in - over the last CLOSING_TICS it came CLOSING_MOST nearer
// the player or more, of itself (the player's own moves aside), or it has
// not been watched that long: it comes at the player, and soon it is a
// fight (MAP04: the pistol came up for an imp 646 off as the imps closed
// in, the shotgun again 1.4 s later at 238, and the bot died 2 s after;
// MAP02: shotgun guys sniped at 650 to 730 off walked into a fight within
// a second or two). Every awake monster hunts the player, so that is no
// test (the user: sniping never happened). One standing off - on a far
// ledge, behind a window - is sniped at. Zombiemen and shotgun guys get no
// more than that (MAP02: with the
// pistol theirs at any distance, it stayed up 40 s, the super shotgun
// beside it rating no better against them). And only with the area clear
// for SNIPE_CALM: no fight on, no awake monster in sight within
// SNIPE_CLEAR; mid-fight the player shoots with what it has in hand (the
// user, MAP02: snipes right after a fight ended, the pistol up and away
// again within a second or two). Barrels out of a fight are popped with
// it still (PopWeapon).
#define PISTOL_SHARE 0.25
#define SNIPE_REACH 640.0
#define SNIPE_KEEP 512.0
#define SNIPE_HEALTH 100
#define SNIPE_CLEAR 512.0
#define SNIPE_CALM (3 * TICRATE)
#define CLOSING_TICS TICRATE
#define CLOSING_MOST 32.0

// The bare fist (no berserk) is the last resort of all: it rates FIST_SHARE
// of its damage (MAP04: the shotgun ran dry with an imp 53 off, the fist
// tied with the pistol and came first, and the imps took the bot from 37
// to 5). So is any melee - the berserk fist, the chainsaw - against a
// monster with more than MELEE_HEALTH left: a baron or a cacodemon takes
// many blows, the player standing in reach of its own (the user: the fist
// brought up against a baron of hell, ammo full).
//
// Three weapons, three uses (the user: the fist up and away again a second
// later, the monster out of reach, the switches costing the time to shoot
// and leaving the player open; E2M8: the fist up for the cyberdemon 104 off,
// rockets too close, bullets gone):
// - the chainsaw is for what it keeps in pain, hardly able to attack: those
//   that bite only (a demon, a spectre, a lost soul), and a cacodemon or a
//   pain elemental with no other awake monster within SAW_ALONE of the
//   player. Against them it rates SAW_GAIN times its damage (it saves the
//   ammo), never less for their health, and is brought up MELEE_IN inside
//   its reach and kept up while they stay within MELEE_KEEP - they come
//   back for the next bite. A cacodemon or a pain elemental the guns held
//   fall short of (Outgunned) is sawn wherever it is, others about or not:
//   no gun fires at it, the chainsaw comes up and the player goes at it
//   (Sawn; the user, E2M9: low on ammo among cacodemons, the bot kept them
//   off as hopeless, the chainsaw in its pocket, and was cornered - "it
//   breaks their attack");
// - the berserk fist is for the weakest, zombiemen and imps, MELEE_IN inside
//   its reach: aimed badly, a punch that misses lets anything tougher answer
//   hard;
// - the bare fist is useless but when nothing else can fire and no ammo lies
//   in reach to be fetched.
// A melee weapon reaches its 64 to the monster's middle, not its front: the
// engine's line attack meets a thing at the line through its middle, corner
// to corner (PIT_AddThingIntercepts) - it is swung only with the middle in
// reach (a cacodemon, radius 31: swung from 95 off before, hitting only
// within about 64 - "it kept missing").
// With nothing else to fire, the chainsaw and the berserk fist go against
// anything. And any of them, the bare fist too, whatever ammo lies about,
// against one of the weakest - LAST_HEALTH at spawn or less: zombiemen,
// shotgun guys, chaingunners, SS, imps - MELEE_IN inside its reach, when no
// gun held can hurt it from there, rockets too close (MeleeLast; the user,
// Doom II MAP15: rockets only, a shotgun guy in the way, the bot pressed on
// it to get past, rightly holding the rockets, and it had shot after shot).
// Not against a tougher one for a weapon in hand that cannot fire for now
// (rockets too close). On a tie, a weapon that shoots wins.
#define FIST_SHARE 0.25
#define MELEE_HEALTH 200
#define MELEE_IN 16.0
#define MELEE_KEEP 128.0
#define SAW_ALONE 512.0
#define SAW_GAIN 2.0
#define LAST_HEALTH 70

// Cornered by a biter (the user: "helpless against a single spectre due to
// owning just the rocket launcher ... just fist him or run backwards and
// shoot a rocket"; E4M1 from the save, salt 443: the launcher up, bullets
// and shells gone, a spectre 50 off, the bot boxed in by a wall, a dead end
// and a baron, stepping to and fro at a unit a tic till bitten dead).
// Pressed, the player backs off at DODGE_SPEED (ChooseMove): a demon or a
// spectre chases at 5 a tic, so where there is room the gap opens at 11 a
// tic and the rockets fire once it is wide enough. One that bites only
// (BitesOnly) staying within CORNER_EDGE of its front while it presses the
// player, CORNER_TICS on end, has it cornered - backing off does not open
// the gap - and the fist is then the last resort against it as against the
// weakest (MeleeLast), if no gun held hurts it from there: a demon's and a
// spectre's pain chance is 180 of 256 (a lost soul's all), so most blows
// break the bite before it lands. Held CORNER_HOLD after it was last within
// MELEE_KEEP of the player.
#define CORNER_EDGE 64.0
#define CORNER_TICS 18
#define CORNER_HOLD (2 * TICRATE)

// Rockets (the user: the rocket launcher was a suicide on most levels). The
// blast reaches BLAST less the larger of the x and y distances, less the
// victim's radius (P_RadiusAttack), so a rocket is fired only where it
// would burst ROCKET_SAFE off the player measured that way, the blast, the
// player's box and a margin for its own moves: at the target's front, the
// target closing in during the flight (ROCKET_SPEED a tic), or at any other
// monster in its path, its radius counted; with its path clear of walls by
// its radius either side as far as a burst would hurt (a corner the
// centre misses). The weapon is wanted only where that holds as the player
// faces the target (RocketMin: ROCKET_SAFE of flight to its front along an
// axis, 1.41 times that on the diagonal - it was the diagonal whichever way
// the player faced, E4M1: barons fought 95 to 320 off in its rooms, the
// rockets brought up once, at 374). Sturdy - health STURDY_HEALTH and
// armour STURDY_ARMOUR at least - against a monster that is not weak, the
// burst may come STURDY_SAFE off: up to SELF_BLAST of its own blast where
// it bursts, more only as the player moves toward it (the user: trade a
// little health for the ammo a baron in a small room takes). Never at a
// lost soul, nor with one within SOUL_CLEAR: they charge
// at the player and meet the rocket halfway. All of it unless invulnerable
// for INVULN_LEFT tics more at least. And rockets are dear: against a
// monster with no more than ROCKET_HEALTH left and alone (no other within
// BUNCHED of it, where the blast would get it too) - any of the weak tier
// while daring (DARING_HEALTH) - they rate ROCKET_SHARE
// of their damage in hand, and are never brought up for one while another
// gun can fire - no rocket for a zombieman or an imp (the user; E3M3: up
// for imps 650 to 800 off, the shotgun rating little there, and away again
// within a second or two, four times in a minute). Nor without room to stay
// of use (RocketRoom): the target ROCKET_ROOM beyond where rockets stop, and
// beyond its run at the player over the switch (SWITCH_RAISE), and
// no other monster that can come at the player that near, which would soon
// be the target (the user: up for a baron with a demon in the way, the
// shotgun back at once, the demon biting all the while). The
// player's own run along the rocket's way counts (RocketGain): the rocket
// gains only ROCKET_SPEED less that on it, so every burst is nearer by that
// share - at a full run a fifth as far (the user, E2M6: 64 health off its
// own rocket; E1M9: shots on the way at imps and zombiemen 400 to 500 off,
// the player running after each rocket at 13 to 16 a tic and caught in the
// burst, on the imp, a barrel or a ledge - once killed). None pressed while
// the player is about to move as the check cannot tell (the user, E2: 5 of
// its own rockets in one run, one killing): ducking out of sight, or with a
// duck due within the rocket's lead (8 tics from the press, the duck taking
// the player behind the wall it then leaves into; E2M8, 53), retreating
// round a corner, stepping out of the way of something, running for an
// item (escape); and a fight is not broken off for a run while the
// player's rocket is on its way (E2M9: one at a cacodemon, the fight broken
// off for the soulsphere, the route ran the player at its burst, 42). With
// so little health one blast could kill (the armour's share counted), none
// on the way, nor at what is nearer than rockets are brought up for
// (RocketMin and ROCKET_ROOM beyond its front; E2M8: at 51 health, no
// armour, shot on the way to the soulsphere, killed by its own blast).
#define ROCKET_RADIUS 11.0
#define ROCKET_SPEED 20.0
#define MISSILE_SPAWN 32.0
#define ROCKET_SAFE (BLAST + PLAYER_RADIUS + 48.0)
#define SELF_BLAST 24.0
#define STURDY_SAFE (BLAST + PLAYER_RADIUS - SELF_BLAST)
#define STURDY_HEALTH 50
#define STURDY_ARMOUR 30
#define SOUL_CLEAR 384.0
#define INVULN_LEFT 70
#define ROCKET_HEALTH 100

// The room counts the target's own run at the player over the switch, while
// it closes in (Track): SWITCH_RAISE tics - the gun in hand lowered and the
// launcher raised, 16 tics each (A_Lower, A_Raise), and the 8 before the
// rocket leaves - at its kind's chase speed (E2, a tally: 34 switches to the
// launcher and back, nearly all for a cacodemon or a demon 300-400 off that
// was inside the safe distance by the time the launcher was up).
#define SWITCH_RAISE 40

// Daring with rockets (the user, 2026-11-28: "I'm tempted to use rockets due
// to their damage as long as I have reserve ... I have health OR I know
// there is a health to collect on the map"; "let's be more bold but try to
// stay safe ... to just see more rockets used in the run, not the runs
// being dominated by rockets"): while more rockets are held than are kept
// (VolleyFloor: for the levels ahead, for the tough monsters left) and
// health is OK - or LOW, the health lying in reach, less what its guards
// would cost, bringing it to DARING_HEALTH (the OK mark) - never CRITICAL.
// Then the weak monsters get rockets too (KeptFrom) - but one alone, any of
// the weak tier, never has the launcher brought up for it, only finished
// with it in hand ("if I have rocket launcher selected ... and there is just
// a single zombieman left, we can finish it with rocket no problem. but do
// not select rocket launcher explicitly for a single zombieman/imp") - and
// every rocket may burst as near as at a tough monster with the player
// sturdy, the armour not needed (STURDY_SAFE: "just 24" of its own blast).
// Never one whose blast could kill (BlastCouldKill), nor with a lost soul
// near (SoulNear).
#define DARING_HEALTH 85

// The BFG (the user, Doom II MAP15: a ball fired at a baron in the tower
// room, then the bot turned for a pain elemental): its 40 tracers leave from
// where the player stands 16 tics after the ball has burst (A_BFGSpray, on
// S_BFGLAND3), spread 45 degrees either way of the way the ball flew, out to
// 1024 - whichever way the player faces by then. So from the ball's leaving
// until its spray, the player keeps where it bursts - the monster it was
// fired at, the burst once it has - in sight, within BFG_CONE of the ball's
// way and BFG_REACH: a fight step that would lose it scores BFG_HOLD less,
// turning to another target or not; a fight is begun or kept on meanwhile
// (the route waits), and no retreat begun. Pressed only from the ready
// state, as rockets: held, A_ReFire fires again at the end of the shot, the
// ball leaving with no aim held for it. Held from the press on: the ball
// leaves 30 tics later, from where the player is then. And fired only with
// the ball's path clear (BallClear; MAP10: through a window at the
// Cyberdemon, the ball burst on its frame 39 to 55 units off, the spray
// finding nothing).
// From the press to the spray the player is committed to it (the user,
// 2026-11-28: "they shoot BFG and try to keep the eye-contact with monsters
// until the ball explodes and rays do the damage. So instead of hiding
// humans usually try to dance and avoid the bullets"; Doom II MAP13 with
// -karpidfa: a ball at a pack of revenants, a duck from a revenant missile
// behind a wall, the spray finding nothing; a press with a duck due, the
// ball left into the wall ducked behind, 28 off): no duck is begun - the
// fight steps out of the way of what flies at it instead - but from an
// arch-vile's flame, which no step escapes, from the spider mastermind's
// bullets beyond BFG_SUFFER ("from a distance, we'll be getting serious
// damage for a couple of seconds. But if the shot is from a moderately
// close distance it's better to suck the damage and let the traces hit"),
// and from a blow whose worst hit, the armour's share taken, could kill
// (DuckDespiteBfg); the ball is not pressed while one of those is due
// within its wind-up, nor while ducking, retreating or running for an item.
// And a fight step scores BFG_HOLD less by the share of what the spray
// would find it loses sight of: where the ball bursts, and the monsters in
// sight within the tracers' cone now (BfgKept).
// Not done, an idea for later (the user): the ball fired into a wall close
// by, the player stepping out of cover for the spray only.
#define BFG_CONE (40.0 * K_PI / 180.0)
#define BFG_REACH 960.0
#define BFG_HOLD 3.0
#define BFG_NEAR 32.0
#define BFG_SUFFER 512.0
#define MAX_BFG_CONE 16

// Invulnerable for INVULN_BOLD more at least (the user: plan to have it for
// the fight), the target is fought as far as TARGET_REACH, far and
// dodgeable or not, and no hold is begun; rockets fire whatever the burst
// (INVULN_LEFT). Nor is there anything to protect the player from (the
// user, 2026-11-28; K_Combat_Invulnerable): no retreat, no cover from
// gunmen (UpdatePeek), and the brain runs out of no fight for health and
// falls back from none; floors that hurt do not (k_map.h: K_Map_SuitTics).
// All of it again INVULN_BOLD before it wears off, time to get away.
// Monsters are still kept off as ever. Tried and dropped:
// keeping nothing off, closing in on the target - E3M9, rockets took the
// Cyberdemon (4000, no splash) to half in the 30 s, and as it wore off the
// bot stood 190 from it, and died to its rockets.
#define INVULN_BOLD (4 * TICRATE)

// A boss on the player (the user, Doom II MAP10: the Cyberdemon teleports
// between two rooms after the player, the sphere in one of them): a monster
// whose kind costs HARD_ONE or more - the Cyberdemon, the spider mastermind,
// the arch-vile - awake in sight within HARD_REACH, not fighting another, or
// one that hurt the player, within BOSS_LINGER (K_Combat_Boss): what makes an
// invulnerability sphere worth a run out of the fight (k_items.h) - long
// enough to finish the run (MAP10: at 5 s, a run of 2110 was given up half
// way, the Cyberdemon out of sight, teleported to the other room). And then
// chase it (the user), while CHASE_LEFT of the sphere is left at least: the
// boss is the target before any other (CHASE_FIRST), never kept off, each
// way scoring CHASE_WEIGHT as it goes toward it while it is further than
// CHASE_NEAR, where every shot lands - no leash, no room for rockets, no
// other monster's sight counted: none of them can hurt the player. Out of
// sight, the brain goes after it. With less left, a hopeless monster is
// hopeless again (Hopeless): the boss is kept off and hidden from in time -
// see above, E3M9, 190 off it as it wore off.
#define BOSS_LINGER (15 * TICRATE)
#define CHASE_LEFT (8 * TICRATE)
#define CHASE_FIRST 4.0
#define CHASE_WEIGHT 2.0
#define CHASE_NEAR 128.0

// The run for a sphere, a boss on the player, does not go past one that costs
// BARRED_COST or more, the boss aside, within BARRED_REACH of the way there,
// out to BARRED_WAY along it: it waits for its fight (K_Combat_WayBarred;
// Doom II MAP08, the barons round the Cyberdemon: the way to the sphere is a
// jump to the ledge they stand on - waited for in the whole room's sight,
// then jumped into their claws).
#define BARRED_COST 20.0
#define BARRED_REACH 80.0
#define BARRED_WAY 1024.0

// A hard fight, which an invulnerability sphere is for (the user: grab it
// when preparing for tough fights - a Cyberdemon, masses of monsters): awake
// in sight within HARD_REACH, not fighting another, a monster whose kind
// costs HARD_ONE or more (the Cyberdemon, the spider mastermind, the
// arch-vile) or that is hopeless, or monsters costing HARD_CROWD in all;
// lasting HARD_LINGER after, while the fight comes and goes from sight
// (K_Combat_HardFight).
#define HARD_REACH 1024.0
#define HARD_ONE 50.0
#define HARD_CROWD 80.0
#define HARD_LINGER (5 * TICRATE)

// Outmatched (the user, E4M2: "staying close to the baron on a narrow ledge
// is not a good choice... a human player will just run past them, leave
// them alone or try to kill them from a different spot" - two or three
// barons, or any strong lot, met as a boss): the awake monsters in sight
// within HARD_REACH, not fighting another, that can hurt the player from
// where they are (not one that only bites and cannot come) cost in all more
// than OUTMATCH_SHARE of what the player has - its health and the armour
// that would wear down with it (green takes a third of each hit, blue
// half): two barons at 100 health, one at 50. Then every fight is fought
// from beside cover, as against the bosses (UpdatePeek), whatever the
// target (E4M2: a baron, a cacodemon and imps on the bot, 62 against 120 -
// fought from the doorway of the secret room by door 226, and the level
// finished; the build before backed off from the baron in the open, a ball
// for 43, and died 3 s later). Over once they cost less than OUTMATCH_LEAVE
// of it for OUTMATCH_LINGER: they come and go from sight.
// With no cover in reach, seen by one of them for RETREAT_AFTER, contact is
// broken (the user: "it will make the monsters spread out, making them
// easier to kill... a very natural behavior of a human player"): the
// player hides from the pack - the nearest spot out of the sight of every
// one of them (FindRetreat, as from a hopeless monster) - and there waits
// for them, the fight held on PACK_LURK with nothing to shoot, its leash
// from that spot: they come round the corner one by one. Not again for
// PACK_AGAIN (they may not come: back out, it is fought in the open). No
// further than PACK_HIDE_REACH: the way there is run in their sight, as to
// cover (COVER_REACH; E4M1: a hide 630 off from four imps, the nearest at
// 50, and the bot died on the way).
#define OUTMATCH_SHARE 0.5
#define OUTMATCH_LEAVE 0.35
#define OUTMATCH_LINGER (3 * TICRATE)
#define PACK_LURK (4 * TICRATE)
#define PACK_AGAIN (10 * TICRATE)
#define PACK_HIDE_REACH 384.0
#define MAX_PACK 8

// Left alone for a telefrag (K_Combat_Telefrag): the monsters a player
// landing on the spot would overlap (PIT_StompThing), TELEFRAG_SLACK more for
// one stepping about in its cage.
#define TELEFRAG_SLACK 16.0

// Monsters fighting another, logged as left alone, at most at once.
#define MAX_INFIGHT 16

// Two giants set on each other (the user, Doom II MAP20: the spider
// mastermind and the Cyberdemon "almost kill themselves"): two of the kinds
// that cost HARD_ONE, not of one kind, no arch-vile (none turns on one),
// within GIANT_REACH, in sight of each other, awake or not (a shot at one
// asleep spoils it as well). A monster hurt turns on who hurt it, but not for
// a while after a shot of the player's (P_DamageMobj: threshold) - so neither
// is shot at, and the player walks,
// no more than GIANT_WALK, to where the shots of one at it go through the
// other: a gunman's rather than rockets (GIANT_ROCKETS further), they stray
// GIANT_SPREAD degrees and hit at once; each degree off the line counts
// GIANT_DEGREE further, and each unit nearer than GIANT_NEAR GIANT_CLOSE.
// Once they fight, out of it: a spot seen by one counts GIANT_SEEN further, one within
// GIANT_CLEAR degrees of its line of fire GIANT_LINE - and the route waits
// until one is dead. Given up for GIANT_SKIP when GIANT_MOST passes without a
// fight, or GIANT_IDLE with neither hurt. To bait them no spot nearer to
// either than GIANT_LEAST is stood at, nor one more than GIANT_LEVEL below
// them: from there the one further off seldom sees the player, and rockets
// burst on the edge between. With none to walk to, the brain is offered the
// best few others, GIANT_APART from each other, to go to by lift, and no
// shot is dodged off an edge (MAP20: down in the moat, all there was were
// the stairs up to the Cyberdemon, 320 off it - jumped off and climbed
// again at each rocket, out of the spider mastermind's sight most of the
// time, till one hit; the ring round the moat, a lift up, is level with
// both, and out of their reach). The one left is fought from
// afar as a boss the level needs dead is (FoughtFar): hurt already, it would
// shoot at the player all the way on.
#define GIANT_REACH 1600.0
#define GIANT_WALK 2400.0
#define GIANT_STEP 64.0
#define GIANT_ANGLES 72
#define GIANT_SPREAD 12.0
#define GIANT_DEGREE 10.0
#define GIANT_ROCKETS 1500.0
#define GIANT_NEAR 512.0
#define GIANT_CLOSE 6.0
#define GIANT_LEAST 448.0
#define GIANT_LEVEL 24.0
#define GIANT_APART 192.0
#define MAX_GIANT_SPOTS 6
#define GIANT_SEEN 300.0
#define GIANT_CLEAR 30.0
#define GIANT_LINE 1000.0
#define GIANT_POINTS 64
#define GIANT_REPLAN TICRATE
#define GIANT_LINGER (2 * TICRATE)
#define GIANT_MOST (40 * TICRATE)
#define GIANT_IDLE (15 * TICRATE)
#define GIANT_SKIP (60 * TICRATE)
#define GIANT_NO_WAY (10 * TICRATE)
#define GIANT_NONE 5
#define BUNCHED 96.0
#define ROCKET_SHARE 0.25
#define ROCKET_ROOM 64.0

// Tiers, by spawn health: the weak ones - zombiemen, shotgun guys,
// chaingunners, SS, imps, lost souls, demons, spectres - have WEAK_HEALTH or
// less; the tough ones - mancubi, arch-viles, barons, the spider mastermind,
// the Cyberdemon - TOUGH_HEALTH or more; revenants, cacodemons, pain
// elementals, hell knights and arachnotrons are between.
#define WEAK_HEALTH 150
#define TOUGH_HEALTH 600

// Rockets and cells are kept for the tough monsters (the user: with tough
// monsters alive, keep plasma cells in reserve for them; the low tier
// monsters are cleared with low tier weapons), each on its own (the user,
// 2026-11-27: plasma and rockets "serve a different purpose"; judged as one,
// E2M9's 40 cells went to any use once 25 rockets came with the launcher):
// while what the guns held that fire them - the rocket launcher; the plasma
// rifle or the BFG, the better - could do with the rounds there are
// (FLIES_HIT of their damage a round) is no more than the health of the
// tough monsters alive in the level - nor than RESERVE_SHARE of what they
// could do with as many as the player can carry - those guns rate nothing
// against a weak monster while another gun can fire, the pistol too, nor
// against one between while another gun but the pistol can. Above that,
// they are for anything, as before.
#define RESERVE_SHARE 0.5

// The rockets and cells kept are for the fight at hand too while the player
// is beset by monsters between the tiers - awake in sight within BESET_REACH,
// not fighting another, costing BESET_COST or more in all - and BESET_LINGER
// after (the user, E3M9: teleported among three cacodemons, 40 cells ready in
// the plasma rifle, the bot brought up the shotgun - the cells kept for
// barons, 720 of damage against their 4000 of health). The weak ones there
// too: kept from them, the plasma rifle and the shotgun swapped every 2 s
// between the cacodemons and the shotgun guys among them. Not for a hard
// fight as such (Doom II MAP10: the Cyberdemon about, the BFG brought up for a
// zombieman 672 off and an imp 624 off; the Cyberdemon won, 3 runs of 3,
// against 1 of 3 before).
#define BESET_REACH 512.0
#define BESET_COST 30.0
#define BESET_LINGER (2 * TICRATE)

// Rockets and cells are kept for the levels ahead too (the user, E2: the
// plasma rifle brought up for a lone imp, the cells gone by E2M5, E2M9's
// barons and cacodemons met with none - "keep a reserve even if no boss on
// the map; the shotgun and the chaingun for easier enemies, unless under
// pressure"): while the arsenal goes on to a next level
// (K_Condition_ArsenalGoesOn), up to CARRY_ROCKETS rockets and CARRY_CELLS
// cells in hand, each on its own (the user, 2026-11-27: "a good reserve is
// about 12 rockets and 120 plasma" - about one baron's health and two,
// FLIES_HIT of their damage a round; as one pool of 2000 of damage, E2M6 and
// E2M7: 31-57 rockets held, mostly unused for want of room, the plasma rifle
// brought up for lone cacodemons down to 20 cells), they rate nothing
// against a monster that is not tough while a gun but the pistol has
// CARRY_SPARE times its ammo's low mark (k_condition.c) - but for a fight
// the player is pressed in (UnderPressure): beset (BESET_COST), monsters but
// the tough costing CARRY_CROWD in all on it, weak ones too (BESET_LINGER
// after), or health CRITICAL. A weak monster gets none of them
// while the arsenal goes on, however many there are (the user, E3M3: 120
// cells, 2706 of damage, the plasma rifle brought up for a demon and kept on
// for the imps after, down to the 2000 of damage then kept). On the last
// level of an episode they are spent as before.
#define CARRY_ROCKETS 12
#define CARRY_CELLS 120
#define CARRY_SPARE 2
#define CARRY_CROWD 40.0

// A group of the weak ones that shoot - zombiemen, shotgun guys,
// chaingunners, imps and SS, any mix - is worth a rocket or a BFG ball,
// whatever is kept (RESERVE_SHARE, CARRY_ROCKETS; the user, E4M1: imps and
// shotgun guys behind a grate shot one by one from afar - "one rocket can
// clear a couple of enemies, being a large ammo saver"; "any group of 3+
// deserves a rocket attempt", "5+ for the BFG"): a rocket, GROUP_ROCKETS_HELD
// or more held, at one of a pack of GROUP_ROCKETS or more, each within
// BUNCHED of another (BLAST with the launcher up, so a pack spreading a
// little keeps it), the same pack whichever of it is the target (GroupOf); a
// BFG ball, GROUP_CELLS or more held, at one of GROUP_BFG or more in sight
// within BFG_CONE of the way to the target and BFG_REACH, where its tracers
// go (A_BFGSpray). Such a shot rates what it does to all of them
// (GroupRating: on each of the others, a rocket's blast less its distance
// from the target if it sees the burst there, P_RadiusAttack; or two
// tracers' worth, BFG_SPRAY; no more than kills each and a half), and is
// brought up even while the next shot of the gun in hand would kill the
// target. Only at a group within GROUP_REACH, with no monster of another
// kind awake within GROUP_CLEAR of the player, which would soon be the
// target (E4M1: brought up 11 times in 3 runs, fired twice - at groups up to
// 957 off on the way, gone from sight during the switch; held for one 526
// off while a spectre closed from 266 to 76; and up for one imp of a pack
// behind a grate and away for the next, the target another every few
// tics). Never with the ammo short for the level's boss (ForBoss).
#define GROUP_ROCKETS 3
#define GROUP_ROCKETS_HELD 10
#define GROUP_BFG 5
#define GROUP_CELLS 200
#define GROUP_REACH 640.0
#define GROUP_CLEAR 384.0
#define BFG_SPRAY 135.0
#define MAX_GROUP 32

// A volley of rockets at a pack far off (the user, 2026-11-27: the group
// shot above is for the show, the gibs; "the distant group is to save ammo
// and damage tough monsters (or gib weak) before they become a threat"):
// any mix of monsters, lost souls too (far off they are no threat - at worst
// a rocket is lost), awake, not fighting another, each within VOLLEY_SPREAD
// of another (chained, as the blast measures it; packs far off spread),
// VOLLEY_PACK or more, within TARGET_REACH (vanilla's rocket autoaim reaches
// 1024, P_SpawnPlayerMissile; further, a rocket flies level), nothing awake
// within VOLLEY_START of the player that could come at it, the pack itself
// too: the launcher takes 0.9 s to come up, and one of a pack begun at with
// its nearest 394-428 off was within VOLLEY_CLEAR in 0.1-0.5 s, the volley
// broken off before its first rocket and the gun brought back (E2M6, 5 of
// 6 volleys; an imp walks 85 units in that, a demon 160). It spends the
// rockets to spare only, whatever else is kept from the monsters in it
// (KeptFrom): those beyond the ones kept for the levels ahead
// (CARRY_ROCKETS) and, at a pack with no tough monster in it, beyond those
// kept for the tough ones (RESERVE_SHARE); never with the ammo short for
// the level's boss, but at a pack it is in (ForBoss). How many is planned
// as it begins and not looked at again (the user: "if I see 5 distant imps,
// maybe 2-3 rockets. If 30 barons, shoot all 20 rockets"; "we should not
// recalculate in the meantime, since the pack might spread"): the pack's
// health over what a rocket at the best of it would do (VolleyDamage: the
// hit as often as it lands, 1/(1 + distance/512), and its blast on each
// other one that would see the burst - none on a Cyberdemon or a spider
// mastermind), no more than there are to spare. Each rocket goes at the one
// it would do the most at, picked anew as the one before leaves; the best
// must catch two of the pack, or none is begun. A volley is a fight, the
// route waiting: on the way none would be fired with health a blast could
// take (BlastCouldKill). One of the pack coming within VOLLEY_CLEAR gets
// the rockets first, the one aimed at kept while it comes, burst as near as
// for a tough monster with the player sturdy (SafeBurst; the user: "if
// there is a demon from the pack running towards the bot, we can clear it
// with a rocket (maybe absorbing some damage) and keep pushing rockets into
// the rest of the pack"). It is over once all are fired, or broken off (the
// user: "there must be a way to stop this swarm of rockets if the group
// spreads too much"; "any new threat in the close proximity interrupts the
// distant attack"): the pack spread out - the best rocket would catch one,
// or do less than VOLLEY_SPREAD_SHARE of what each was planned to, judged
// as each rocket leaves or the one aimed at dies - none of it to fire at
// for VOLLEY_LOST (the launcher alone takes 0.9 s to come up), no rocket
// fired for VOLLEY_STALL,
// something awake but the pack within VOLLEY_CLEAR, one of the pack too
// near for any rocket (RocketMinTo; fought as any then), health CRITICAL, a
// run for an item, a retreat, or the rockets down to those kept. None at
// that pack again for VOLLEY_SKIP. Looked for every VOLLEY_LOOK tics.
#define VOLLEY_PACK 3
#define VOLLEY_SPREAD 192.0
#define VOLLEY_START 512.0
#define VOLLEY_CLEAR 384.0
#define VOLLEY_SPREAD_SHARE 0.5
#define VOLLEY_LOST TICRATE
#define VOLLEY_STALL (3 * TICRATE)
#define VOLLEY_SKIP (5 * TICRATE)
#define VOLLEY_LOOK 8
#define MAX_VOLLEY 32
#define MAX_VOLLEY_SKIP 64

// Hopeless (fight or avoid; the user, E3M9: the shells
// spent on the cyberdemon with the shotgun, then the bullets with the
// pistol, and the red key's room of hitscanners gone into with rockets
// only): a monster that is not weak the guns held cannot kill - the rounds
// there are would not take HOPELESS_SHARE of the health it has left (the
// target of a fight on, HOPELESS_KEEP: it flips at the edge; a wounded
// cacodemon with a little less than its health in hand, kept off and
// passed, bit the bot from 81 to 21 - most of the way is worth fighting, the
// damage rolls and the pain go the player's way often enough; and the boss
// the level needs dead once it could be fought - E3M8: the spider
// mastermind, half its health in hand, flipped every few seconds, the KILL
// goal walking up to it each time it was hopeless), or none of
// them would kill it within HOPELESS_TICS of firing on. A round counts from
// as far as a fight keeps the monster off (kind_t: keep): a projectile's
// FLIES_HIT of its damage (a big, slow target, kept where rockets fire), a
// bullet's or a pellet's as the spread and range allow (HitShare). Melee
// never counts - but one the chainsaw is for wherever it is (Sawn) is never
// hopeless; invulnerable for CHASE_LEFT more, nothing is.
// A hopeless monster is no target - no round is spent on it - and one
// awake in sight within its kind's distance (AVOID_PAST beyond it once kept
// off), whether it can come at the player or shoots from where it stands,
// is kept off: a standoff, battle mode
// with nothing to shoot, the route waiting while the player backs off it
// toward room, out of its sight (Exposure), until it has been out of sight
// for AVOID_LINGER - hidden round a corner, the route walked straight back
// at it, the cyberdemon having followed to 163 off (Doom II MAP10: two
// rockets, dead) - or is off, then BATTLE_CALM more. Kept off AVOID_MOST in
// all, it is passed for AVOID_SKIP,
// the route going on (never stuck: it may stand where the route goes) - but
// kept off still within CLOSE_REACH, in reach of its blows. While
// one met awake in sight stays awake, the ammo and weapons that would kill
// it in time are wanted (K_Combat_Beats; k_items.h: running out). A boss the
// level needs dead, met, with none of those left to fetch, is fought with
// what there is (K_Combat_Needed): kept off and passed for good it would
// never die.
// A hopeless monster left alone (LeftAlone) weighs HOPELESS_DANGER times
// its kind's cost where a route or an item is judged (K_Combat_MonsterCost:
// the danger of areas, K_Combat_Danger): a fight with it is not what the
// kind costs, there is none - it is kept off, or it kills (the user, E4M1:
// "having only a fist, he ran to the room with the baron that he left alone
// earlier, just to dance with the fist in the same room and die" - a health
// bonus worth 1 gone for through the wounded baron's rooms, 1000 units and
// 600 for the baron, not round the central room, 1850; the bonus beside its
// door counted unguarded, out of its sight). And within HOPELESS_NEAR of an
// item awake, it guards it whether it sees the spot or not: it walks there.
#define HOPELESS_DANGER 4.0
#define HOPELESS_NEAR 384.0
#define HOPELESS_SHARE 0.5
#define HOPELESS_KEEP 0.25
#define HOPELESS_TICS (60 * TICRATE)
#define FLIES_HIT 0.8
#define AVOID_PAST 128.0
#define AVOID_LINGER (3 * TICRATE)
#define AVOID_MOST (10 * TICRATE)
#define AVOID_SKIP (10 * TICRATE)
#define MAX_HOPELESS 16

// Ammo kept for the level's boss (the user, E3M8: the rockets and cells
// picked up spent on the cacodemons and the baron, too few left for the
// spider mastermind - "if a level is finished by killing a boss, do not
// waste ammo on other monsters while it is scarce; the cacodemons and the
// barons are easy to avoid"): while monsters of the kind the level needs
// dead live (K_Combat_Needed), what the guns held could do to them (InHand)
// is theirs up to BOSS_MARGIN times their health, and only the share beyond
// it counts against any other monster - but the map's other bosses
// (K_Specials_Bosses: MAP07's arachnotrons, the mancubi gone for first). One
// not weak is then hopeless with too little to spare: not fought, kept off.
// The rockets and cells kept for the tough monsters (RESERVE_SHARE) are kept
// from the tough ones but the boss too (KeptFrom: a baron gets the shotgun
// and the chaingun). A rocket's blast never hurts a Cyberdemon or a spider
// mastermind (P_RadiusAttack): ROCKET_DIRECT a round against them.
#define BOSS_MARGIN 1.5
#define ROCKET_DIRECT 90.0

// Monsters that cannot come at the player (the user: monsters shut in for
// good behind bars, fought for ammo the bot needed later): judged by the
// straight line from the monster to the player (WayClear), again every
// REACH_TICS - most often right, and a mistake only means the monster is
// killed later. Those within CLOSE_REACH can. One that cannot is shot on
// the way, OUT_SHOTS shots, and left alone for IGNORE_TICS; never fought
// (the route goes on), never shot asleep, nor if it only bites; it scores
// OUT_SHARE as a target. Not gunmen, whose bullets reach the player
// anyway: always cleared (the user). And when comfy - health OK and the
// ammo of the weapon in hand at COMFY_AMMO of what the player can carry or
// more, until it falls under UNCOMFY_AMMO - they are fought as any. Tried
// and dropped: a cacodemon or tougher shooting at the player from where it
// stands fought as any (E3M9: the cyberdemon on a ledge rocketed the bot at
// a switch) - Doom II MAP06's hell knights up on a ledge, left alone before
// and passed, were fought from below for 25 s, the ammo gone, and the bot
// died in all three runs (it had finished two of three). Vanilla's blows
// reach any height (P_CheckMeleeRange: within BLOW_RANGE, centre to
// centre, and in sight): one that has blows, stopped by a step, a ledge or
// bars so near the player that they reach it from there, can come at it
// (the user; Doom II MAP05, E3M6: imps in a pit clawed the bot at its edge
// from 41 and 52 units, and were left alone after two shots each, the bot
// passing by again and again, until they killed it). And one whose blow
// hurt the player, from within BLOW_REACH, can come at it for STRUCK_TICS
// after, whatever the straight line says (MAP05: the struck imp alone was
// fought, the three beside it still left alone). And one in an area the
// route goes into, within ON_WAY_REACH along it from the player, is fought
// as any (UpdateOnWay): areas join over floor open both ways, so there it
// can come at the player - which goes where it cannot, by a jump, a drop, a
// lift (the user, E4M2: a baron on a ledge across a gap from the bot's, on
// the way to the yellow key, left alone after two shots as one that could
// not come; the bot jumped the gap onto its ledge, was clawed for 14 and
// killed it point blank - "cannot come, but we need the path cleared").
// Not one in a pit or on a ledge the route only passes by: another area.
// Nor one that could walk to no point of the way there, nor to the player
// (WayClear without its blows, at the points and every WALK_STEP between),
// whose killing would take more than ON_WAY_FIREPOWER of the firepower in
// hand (InHand): run past, it cannot follow, and its blows over its lines
// are not waited for (FoughtAsAny) - the user, MADDOOM E3M4: a baron on a
// square of floor kept in by lines that block monsters, four green torches
// at its corners - "we can just run past him, saving a lot of ammo... fight
// him if we have plenty of ammo, but wasting last shells on it is not
// optimal"; the way round the square passes within its reach. Comfy, it is
// fought as any all the same.
#define BLOW_RANGE 60.0
#define REACH_TICS 17
#define REACH_PIECE 128.0
#define MAX_REACH_MEMO 64
#define OUT_SHOTS 2
#define OUT_SHARE 0.5
#define COMFY_AMMO 0.75
#define UNCOMFY_AMMO 0.5
#define STRUCK_TICS (30 * TICRATE)
#define MAX_STRUCK 8
#define ON_WAY_REACH 1024.0
#define MAX_WAY_AREAS 64
#define MAX_WAY_POINTS 64
#define WALK_STEP 64.0
#define ON_WAY_FIREPOWER 0.2

// Barrels (MT_BARREL, 20 health): dead, one blows up 12 to 15 tics later
// (S_BEXP to A_Explode), hurting whatever can see it for BLAST less the
// distance - the larger of the x and y distances, less the victim's radius
// (P_RadiusAttack) - never a Cyberdemon or Spider Mastermind. Barrels
// under BARREL_CHAIN apart set each other off (20 health: BLAST - 20 + the
// radius). The player keeps BLAST_SAFE from any barrel that could go off:
// the blast, its radius and a margin. No shot can graze a barrel that close
// (BARREL_MARGIN), counting the weapon's spread and the barrels behind the
// target, which a miss flies on to (the user: on Doom II MAP02 the bot came
// close to shooting barrels beside it).
#define BLAST 128.0
#define BARREL_HEALTH 20.0
#define BARREL_RADIUS 10.0
#define BARREL_HEIGHT 42.0
#define BLAST_HEIGHT 10.0
#define BARREL_CHAIN 118.0
#define BLAST_SAFE 160.0
#define BARREL_MARGIN 4.0
#define MAX_BARRELS 256

// A barrel in the way with nothing but rockets left, no clear shot at it: a
// rocket past it, to burst within SPLASH_REACH of one of its chain, SafeBurst
// off the player - looked for up to SPLASH_TURN degrees either side of it,
// each SPLASH_STEP (Doom II MAP23: the barrels before the exit lie in a niche
// beside a doorway; a bullet gets past its frame, a rocket, 22 wide, does
// not, and the bot aimed at them for minutes and never fired).
#define SPLASH_REACH 96.0
#define SPLASH_TURN 40
#define SPLASH_STEP 2
#define SPLASH_FAR 1024.0
#define SPLASH_TICS 8

// A barrel a monster's shot has hit already (less than BARREL_HEALTH left)
// is primed: the next hit sets it off (the user, E1M5: an imp's fireballs
// hit one twice in a doorway, the bot passing beside it, and it went off at
// the second). Kept away from in battle as one going off; and popped
// first, ahead of the target, from where the player is with the weapon in
// hand, when its chain is clear of the player and it lies within
// PRIMED_REACH of the player or by the route ahead. Out of a fight, one
// whose blast could reach the player while an awake monster can see it is
// stepped away from, as one going off, out to where it can be popped; for
// PRIMED_DODGE_TICS at the most, then passed (no shot at it from anywhere,
// the route leading past it).
#define PRIMED_REACH (2.0 * BLAST_SAFE)
#define PRIMED_DODGE_TICS (3 * TICRATE)

// A barrel is shot instead of the target when its blast is worth
// BARREL_GAIN times a shot at the target, and at least BARREL_MIN (a
// zombieman's cost): the monsters it would hurt, each by its kind's cost
// and the share of its health it would take, times the odds a shot pops
// it; one walking about as if it walked away DRIFT_PER_SPEED times its
// speed during the fuse, one attacking or asleep where it stands. Only the
// barrel shot counts, not those it would set off (the user: chains are too
// much). Another barrel is taken only at BARREL_SWITCH times the worth.
// With the weapon in hand, in BARREL_SHOTS shots at the most on average,
// and in a fight at one go (not the pistol or chaingun). It is shot at
// until it goes off: only shots that take none of its health count, and
// after BARREL_MISSES of them it is left alone a while (MAP23: two pistol
// bullets took 15, and it was left for another).
#define BARREL_GAIN 1.5
#define BARREL_SWITCH 1.5
#define BARREL_MIN 5.0
#define DRIFT_PER_SPEED 2.5
#define BARREL_SHOTS 2
#define BARREL_MISSES 3

// The brain's barrel is the live one within BLOCKING_DRIFT of where it
// stood.
#define BLOCKING_DRIFT 32.0

// A trap barrel (the user, MAP02: one the shotgun guys nearly always set
// off as the player passes): within BLAST_SAFE of the route TRAP_AHEAD
// ahead, where a live monster within TRAP_SEEN could see it. Popped first,
// from where the player is, but only when it is cheap: nothing else to
// shoot, ammo not LOW, a hitscan weapon in hand. Looked for every
// TRAP_TICS.
#define TRAP_AHEAD 768.0
#define TRAP_SEEN 1536.0
#define TRAP_TICS 8

// A stretch thick with barrels: MINE_BARRELS or more within BLAST_SAFE of the
// player or of the route MINE_AHEAD ahead (Doom II MAP23, "Barrels o' Fun":
// 60 of them in the start hall, a mancubus let out behind the player as it
// steps off the start; popping one by the way, fighting, stepping away from
// a blast, the bot was dead within 6 s in 15 tries of 19). No place there is
// safe, but a chain spreads at 8 units a tic at the most, and the player
// runs 16.7: so on along the route, no fight begun, no barrel popped, no
// blast stepped away from unless the route leads nearer to it - until
// MINE_TICS after the last such moment. Nor is one asleep shot at: at the
// teleporter's landing there, five hell knights and as many chaingunners
// sleep among 19 barrels, and the shot woke them all.
#define MINE_BARRELS 6
#define MINE_AHEAD 384.0
#define MINE_TICS (TICRATE / 2)
#define MINE_BLOWS 80.0             // a monster nearer than this, on the way, is fought
// Nor one the player, running on at MINE_RUN units a tic, is out of reach of
// by the time it goes off, or as far from as it would get turning back at
// MINE_TURN (stopped beside one 15 tics before it blew up, it was caught
// by the chain behind).
#define MINE_RUN 12.0
#define MINE_TURN 6.0
#define MINE_THICK 256.0            // an item is among them (K_Combat_ThickWithBarrels)

// A spider mastermind the level does not need dead is run past, not fought,
// unless with the BFG and PAST_CELLS (Doom II MAP23: 3000 health, and in the
// open its bullets take 25 to 40 health a second, at any distance; the bot
// began a fight at 512 off, backed away, broke it off, walked on and began
// again, for 20 to 60 s, where the run past it took 3): awake, within
// PAST_REACH, in sight now or within PAST_LINGER. Shot at on the way.
#define PAST_REACH 2048.0
#define PAST_CELLS 200
#define PAST_LINGER (3 * TICRATE)
// So is a Cyberdemon, and whatever the cells at hand, with no more than
// PAST_EXIT left of the way out of the level (Doom II MAP29: it stands right
// before the exit; 1 to 3 s away, the bot stopped to fight it, ducked from
// its rockets and fell back, and died of it in 5 games of 7).
#define PAST_EXIT 1536.0

// In battle, a spot within BLAST_SAFE of a barrel scores less: a monster's
// shot may set it off (the user: hit hard by a barrel a monster shot).
#define BARREL_AWAY 2.0
#define DYING_AWAY 6.0

// Out of a fight, a shot barrel about to go off whose blast could reach the
// player holds the route while the player steps away from it at DODGE_SPEED
// (MAP02: the bot shot one from a safe distance, then walked on toward it
// and its chain hit it).
#define DODGE_SPEED 16.0

// Projectiles, and the shots monsters wind up for (k_threat.h). Each way
// the player could move is followed from now as nav would steer it
// (K_Nav_Simulate), the player held where it could not step, looked at
// every CHECK_TICS; its hits cost the health they would take. In battle a
// way scores THREAT_WEIGHT less for each unit of that - an imp's fireball
// at full health about as much as losing the target from sight, a rocket
// that could kill far more than anything else (the user: at full health a
// few fireballs do no harm, while dodging them can make things worse;
// rockets always) - tried at STRAFE_SPEED and at DODGE_SPEED, which scores
// SPRINT_COST less. The strafe turns the other way on its own only with
// nothing coming: turning back is what walks into a shot.
#define THREAT_WEIGHT 0.1
#define SPRINT_COST 0.1
#define CHECK_TICS 6

// What a way would take is soaked up to SOAK_COST - about a cacodemon ball
// at full health - and weighs SOAK_EXCESS times as much beyond (Soaked; the
// user, MUJDOOM MAP01: "sucking a single caco ball is good. But a couple of
// them could be worth dodging" - on a pillar four cacodemon balls in 1.1 s
// took the bot from 109 health to 17, each one taken as every way cost
// more). A baron's ball, two of a cacodemon's, are dodged.
#define SOAK_COST 30.0
#define SOAK_EXCESS 3.0

// With every way that can be walked still taking more than SOAK_COST, a
// way off an edge is looked at too (DropWay: the user, "jump back the route
// or even fall to the nukage if it costs one or two burns"): within
// DROP_LOOK, onto a floor more than a step below that hurts no more than
// DROP_HURT_MOST a burn, from where there is a way on to the route's end.
// It costs DROP_COST - the ground given up, a burn's worth - and the burns
// of DROP_BURNS on a floor that hurts.
#define DROP_LOOK 64.0
#define DROP_STEP 8.0
#define DROP_PAST 24.0
#define DROP_HURT_MOST 10.0
#define DROP_COST 15.0
#define DROP_BURNS 2.0

// Out of a fight the way the route takes the player is judged the same way
// (standing, when nav waits at a door, lift or switch, or has no goal);
// when it would cost DODGE_MIN or more, so is each way at DODGE_SPEED, and
// the cheapest is taken: the route by ROUTE_KEEP, the way stepped already
// by DODGE_KEEP; a step within BLAST_SAFE of a barrel costs up to
// BARREL_COST (DYING_COST for one primed or going off). Walking the route
// the player sidesteps on the way, no more than 90 degrees off it, each
// unit of 1 - cos of the angle costing DETOUR_COST; unless a hit could kill:
// then the route waits, as it does standing, while the player steps any way
// (the user). Never riding a lift up, nor running a jump.
// A projectile hit seen DODGEABLE_TICS before or more came in time to step
// out of its way from standing (about 7 tics, and up to 3 before a command
// runs); counted apart: those are the dodging's misses, the rest came too
// close. Of those, one the way taken expected (K_Threat_HitBy) was taken
// knowingly: any other way cost more.
#define DODGEABLE_TICS 12

#define DODGE_MIN 1.0
#define ROUTE_KEEP 1.0
#define DODGE_KEEP 1.0
#define DETOUR_COST 3.0
#define BARREL_COST 10.0
#define DYING_COST 40.0

// Holding (the user: by default stay in safe areas - open a door and hold
// outside, cherry-picking, instead of rushing in to be surrounded). Walking
// the route from an area with no monsters inside (k_area.h; or a door's or
// lift's cells) - seen from the area ahead or not, fighting or not (Doom
// II MAP14: the blue door open, the chaingunner behind it saw the bot's
// area, which was then not safe, and the bot walked in to fight it at 65
// units) - when it is about to enter, within HOLD_START along it, an area
// that is not safe with HOLD_RISK or more of monsters inside (AreaRisk),
// through a narrow way (a door or lift, a narrow opening: over open floor
// there is no way in for them to come through one by one, and room to move
// aside in - the user, E2M9: held in the soulsphere's pit in the middle of
// an open room, short of another piece of it, the bot was surrounded; not
// begun on an island either, OnIsland), the route waits - begun no further
// off, so the route walks the player up
// to it, not a straight line (Doom II MAP04: begun 290 short of the spot,
// the bot walked to it over a floor that hurts, 40 health) - and is kept,
// out to HOLD_AHEAD, as the monsters come and make the player's own
// area unsafe (E1M5, E1M8: holds dropped within half a second, as soon as
// monsters came in sight, and the bot walked into the fight) - while the
// player stands HOLD_BACK short of the way
// in along the route (further back out of a door's or lift's cells, up to
// HOLD_BACK_MOST; straight back past the route's start, planned at the
// door), facing it, and fights what comes or can be seen, the fight
// leashed to the spot (HOLD_LEASH). A shut door on the way there is
// pressed first, and the hold begins as it rises: the player backs off
// while it opens. Shut again while holding (a fight from the spot outlasts
// it), it is opened again and the hold taken up again, its time going on.
// A lift on the way there, not down, starts no hold. The spot is never on
// a floor that hurts, as no fight is (C1), and creeping stops short of
// one, and CREEP_SHORT short of a jump, a crusher or a walk-over line that
// does something (CreepStops). With nothing worth fighting for CREEP_WAIT, the player at the spot
// (within HOLD_AT), the spot creeps toward the way in and
// CREEP_PAST beyond it along the route at CREEP_SPEED (the user: slowly, so
// monsters round the corners there see the player one by one - not stand,
// then rush in), and waits while there is; the player faces the way in,
// the first point of the creeping's way CREEP_LOOK on. Over once
// the area is safe, or below HOLD_RISK; once crept all the way with nothing
// worth fighting, or after HOLD_MOST in all, the area is gone into (never
// stuck) and not held off from again for HOLD_SKIP.
#define HOLD_AHEAD 512.0
#define HOLD_START 192.0
#define HOLD_AT 32.0
#define HOLD_RISK 10.0
#define HOLD_BACK 96.0
#define HOLD_BACK_MOST 384.0
#define HOLD_STEP 16.0
#define HOLD_LEASH 64.0
#define HOLD_MOST (20 * TICRATE)
#define HOLD_SKIP (20 * TICRATE)
#define HOLD_GAIN 0.25
#define HOLD_SPEED 8.0
#define HOLD_NEAR 12.0
#define CREEP_WAIT (TICRATE / 2)
#define CREEP_SPEED 3.0
#define CREEP_PAST 64.0
#define CREEP_LOOK 64.0
#define CREEP_SHORT 24.0
#define CREEP_POINTS 32

// Out of a fight, a player that has come no nearer to the spot for
// HOLD_STALL, HOLD_AT off it or more, cannot get there: the hold is over, the
// route planned again (Doom II MAP03: the floor ahead rose during a hold,
// a step of 184 on the way creeping went; the player stood short of the
// spot until HOLD_MOST was up, 10 s).
#define HOLD_STALL (2 * TICRATE)

// Under fire while holding (the user, E3M6: held 16.5 s short of an area
// with three monsters asleep inside, the bot stood sidestepping fireballs
// from imps on the floor below and a cacodemon's from beyond - waiting
// brings only those inside that can come): after HOLD_FIRE hits or
// sidesteps from monsters that cannot come at the player, or in another
// area than the one held and the player's own (not in a door or lift, as
// those that come out are), the hold is over, the route goes on, and the
// area is not held off from again for HOLD_SKIP. Those that cannot come
// count wherever they are (E3M6 again: held 16.1 s, the imps in the pit
// below this time inside the area held).
#define HOLD_FIRE 3

// And while holding, one in sight, awake, that cannot come, is fought from
// the spot (FoughtAsAny: HeldAt) if killing it would take no more than
// HOLD_FIREPOWER of the firepower in hand (the user, MADDOOM E3M4: the bot
// held short of a room by the plasma rifle's cage, the cacodemon inside
// shooting through the bars - left alone as one that cannot come, its balls
// sidestepped four times, the fifth hit for 25, every way judged worse).
// Not begun only in sight of such - tried first: the bot went into the
// start's room instead, three awake inside, dead in 10 s.
#define HOLD_FIREPOWER 0.3

// Holding short of a ledge (the user, MUJDOOM MAP01: fighting on a pillar,
// cacodemons that could not come shooting at the bot, it soaked their balls
// with no room to step aside - "don't go onto a narrow, exposed stretch
// while awake monsters that shoot can see it; hold short of it on solid
// ground first"). Walking the route on floor with room to step aside, when
// within LEDGE_START along it a stretch of LEDGE_LENGTH or more begins
// where the player would stand within LEDGE_NARROW of an edge it could drop
// over (sampled every LEDGE_STEP, out to LEDGE_LOOK), and awake monsters
// that shoot, LEDGE_RISK of them or more (their fights' cost), see it: the
// route waits where the player is, and those in sight are fought from there
// as any (HeldAt), as far off as they count (TARGET_REACH). Over once fewer have seen it for LEDGE_CLEAR (not held
// short of again for LEDGE_AGAIN); after LEDGE_MOST, or LEDGE_HURT lost
// meanwhile (holding does not answer what cannot be seen from here), the
// ledge is gone onto, and not held short of again for HOLD_SKIP within
// LEDGE_SKIP of it. Taken up again there within HOLD_SKIP of its end, a hold
// keeps its first start and health, so LEDGE_MOST and LEDGE_HURT bound the
// whole stay (Doom II MAP06: begun afresh seven times in 40 s for a revenant
// across the pit, the bot soaked its missiles and was hit off a jump at
// last). Not while making for an item (escape), nor bold.
#define LEDGE_START 96.0
#define LEDGE_LENGTH 48.0
#define LEDGE_NARROW 24.0
#define LEDGE_STEP 16.0
#define LEDGE_LOOK 256.0
#define LEDGE_RISK 15.0
#define LEDGE_MOST (6 * TICRATE)
#define LEDGE_HURT 25
#define LEDGE_SKIP 128.0
#define LEDGE_SAMPLES 16
#define LEDGE_CLEAR TICRATE
#define LEDGE_AGAIN (3 * TICRATE)

// Walking warily (the user, MUJDOOM MAP02: "creep in, fight, creep in,
// fight" - a fight in the hall won, the bot ran on for switch 358 into the
// barons' room, its barons and hell knights awake for 20 s just out of
// sight beyond the line that keeps them in, and died there; "it tends to
// run into the smaller section of the room and fight barons while there are
// more previously awaken monsters"). Out of a fight, with awake monsters
// above the weak tier (WEAK_HEALTH) within WARY_REACH that stand where the
// route goes on (OnWay) - in sight or not, WARY_RISK of them or more (their
// fights' cost), not those run past, fighting one another, left alone as
// hopeless, nor a boss (never crept toward) - the route is walked no faster
// than WARY_SPEED, a walk (K_Nav_Creep): they come into sight one by one,
// as far off as can be, and are fought there. Not for the weak, nor at a
// creep's pace (the user's choice after the regression: walked so for
// imps, spectres and zombies too, at CREEP_SPEED, E4M1 took 23% longer,
// E1M5 25-30%, for no fewer deaths). Just after a fight the player stands
// WARY_WAIT first, facing the way on, the route waiting: those that chase
// come meanwhile. Neither walking slowly nor standing while one in sight
// that shoots, not fought, sees the player (ShotAt): the way is walked as
// usual out of its fire. Not on a run
// for an item (escape: its worth against its guards decides), nor passing a
// mover that goes back (K_Combat_Hurry), nor bold; a hold, a duck or a dodge
// goes first. After WARY_MOST of it with no kill, the route is walked as
// usual for HOLD_SKIP: those may never come, nor be seen.
#define WARY_RISK 15.0
#define WARY_REACH 768.0
#define WARY_SPEED 8.0
#define WARY_WAIT (3 * TICRATE)
#define WARY_MOST (30 * TICRATE)

// Ducking (the user: some threats are answered by getting
// out of sight, not by dodging): an arch-vile winding up its flame (it
// lands as the vile enters A_VileAttack, 66 tics after the attack starts,
// and only if the vile still sees the player), an arachnotron or the
// spider mastermind winding up its stream or firing it (it stops once they
// lose sight: A_SpidRefire), a revenant's homing missile coming (in the
// open it turns back for pass after pass; it meets a wall), the next rocket
// of a Cyberdemon that is fought (the user, E4M6: peeking from cover - the
// bot met the Cyberdemon at the door of its room 200 off, its back to a
// drop, and died to its rockets every time): the first 6 tics after its
// volley begins, the next two 24 apart, each landing its flight later at
// ROCKET_SPEED, aimed where the player is as it leaves. Once the volley is
// past, the fight brings the player back into its sight to fire (ChooseMove
// scores a step out of the line of fire less). Not while the player is
// invulnerable till it lands, nor from one left alone as hopeless, nor in a
// retreat: that one is hidden from instead (E2M8, the pistol only: six ducks
// in 6 s cut the hide round the corner short, the bot dithering 170 to 280
// off it, dead at 20 s). From when the
// blow is coming the nearest spot out of its sight (as the monster sees:
// P_CheckSight from its eyes; the missile's, where it will be when the
// player gets there, on its way to the player) is looked for every
// DUCK_REPLAN tics: one the player gets to in time, straight along one of
// MOVE_WAYS rays, every DUCK_STEP on floor it can step on, at a spot every
// DUCK_RING out to DUCK_REACH, from standing, strafing (DUCK_THRUST a tic,
// the friction DUCK_FRICTION: top speed 13.3), DUCK_CORNER tics more for
// each corner, DUCK_LATENCY tics late (the commands already sent; Doom II
// MAP11, MAP14: reckoned at 16 a tic from the start, the bot got to cover
// after the flame). Spots other monsters see (DUCK_SEEN each, by
// what they cost) and ways that something flies along (DUCK_HIT a point
// of health) count as further off. With none along the rays, the cells
// the player can walk to through open crossings, nearest first (portal
// middle to portal middle), out to DUCK_GRAPH_REACH: the nearest whose
// middle is out of sight and in time, walked to by way of the portals
// (Doom II MAP14: a hold in a pocket off a door, ledges on three sides,
// the vile looking in and up the corridor beyond: the cover was back
// through the door and to the side). The player shoots on, and steps there
// once the time left is the time to get there and DUCK_SLACK (Doom II
// MAP14: looked for only 24 tics before the flame, no cover was in reach,
// and the vile killed the bot; a vile's attack is its time to be shot).
// The route waits, the fight goes on from there; over DUCK_LINGER after
// the blow is past, or after DUCK_MOST. None in time: logged once a blow.
#define DUCK_REPLAN 4
#define DUCK_SLACK 6
#define DUCK_STEP 8.0
#define DUCK_RING 32.0
#define DUCK_REACH 512.0
#define DUCK_SPEED 16.0
#define DUCK_THRUST 1.25
#define DUCK_FRICTION 0.90625
#define DUCK_TRAVEL_TICS 105
#define DUCK_CORNER 3
#define DUCK_LATENCY 4
#define DUCK_SEEN 4.0
#define DUCK_HIT 8.0
#define DUCK_LINGER (TICRATE / 4)
#define DUCK_MOST (3 * TICRATE)
#define DUCK_GAIN 0.5
#define DUCK_NEAR 4.0
#define DUCK_MISSILE_REACH 512.0
#define DUCK_STREAM 18
#define DUCK_GRAPH_REACH 768.0
#define DUCK_POINTS 32
#define DUCK_WAYPOINT 24.0

// Fighting from cover (the user, E3M8: "cover from the spider" - fought in
// its open arena, the bot was shot down with "no cover from the spider
// mastermind in reach": the stream winds up in 20 tics, so cover had to lie
// within some 110 units): in a fight with a monster whose blows are ducked
// from (DuckThreat: an arch-vile, an arachnotron, the spider mastermind, a
// Cyberdemon fought), or with any while outmatched (OUTMATCH_SHARE; a ball
// coming, the step into cover is one more way out of it), the player
// fights from a spot that sees it a step short of cover - along each of
// MOVE_WAYS rays out to COVER_REACH, every
// COVER_STEP on floor it can step on, the first spot out of the monster's
// sight, and the spot at most COVER_GAP before it that the gun sees it from;
// the nearest, spots other monsters see counting further off (DUCK_SEEN).
// The fight is leashed to it (COVER_LEASH), and monsters press the player
// only within KEEP_AWAY - but a Cyberdemon, whose rockets want room (E3M8:
// the baron passed for the boss's sake, 382 off, pushed the bot off its
// way to cover). Kept while it still sees the target and the cover is still
// out of its sight, looked at every COVER_REPLAN. A blow coming, the duck
// takes the player behind; after it, the leash brings it back to fire. No
// further than COVER_REACH: cover 480 off was run for across the open, hit
// 9 times on the way.
#define COVER_REACH 320.0
#define COVER_STEP 16.0
#define COVER_GAP 32.0
#define COVER_LEASH 32.0
#define COVER_REPLAN (TICRATE / 2)

// Exposure (C4): in battle, each way the player could step scores less by
// what the awake monsters but the target that would see it there cost
// (EXPOSE_WEIGHT a point; the MAX_EXPOSERS costliest in sight within
// EXPOSE_REACH, or out of sight within LURK_REACH and not fighting another,
// not those that only bite): it fights from where the fewest can shoot it -
// a door frame, a corner, the target alone in sight. Those out of sight see
// the spot all the same (the user, MUJDOOM MAP02: backing off from spectres
// and cacodemons, the bot stepped into the sight of the barons round the
// corner, awake for 20 s; hiding from a cacodemon, it hid beside them).
#define EXPOSE_WEIGHT 0.05
#define EXPOSE_REACH 1024.0
#define MAX_EXPOSERS 6
#define LURK_REACH 512.0

// Out of a fight, hurt in the last BLOW_HOLD tics by a monster within
// BLOW_REACH that the shots cannot find, the player holds the route - even
// waiting at a door or lift - and steps away from it until it is BLOW_SAFE
// off, where the autoaim may find it (the user, Doom II MAP03: an imp at the
// top clawed the bot riding the lift up for 25, vanilla's blows reaching
// any height). So too from an awake one there whose blows would reach the
// player (WayClear), before they do (Doom II MAP05: imps in a pit under the
// edge the route ran along, fought from further off as the shots found
// them, clawed the bot each time it came back to the edge).
#define BLOW_REACH 96.0
#define BLOW_SAFE 160.0
#define BLOW_HOLD 35

// With no walkable way to step away, blows are left to the route for
// BLOW_NOWHERE: on a ledge 64 wide over an imp the shots could not find,
// stepping away and the route took turns every few tics, the route back to
// the edge each time, until the imp clawed the bot from 155 to death (E3M3,
// sector 114). The route's way down meets it level, where they do. So too
// with no way that gets BLOW_GAIN further from it, and once stepping away
// has gone on for BLOW_MOST: on a ledge too small to get BLOW_SAFE off it,
// the step away never ended, the route waiting for ever (Doom II MAP13, the
// yellow key's ledge: an imp below 50 to 70 off; the bot stood there 11 to
// 46 s, its fellows' fireballs undodged, until killed - 6 runs of 15).
#define BLOW_NOWHERE (2 * TICRATE)
#define BLOW_GAIN 8.0
#define BLOW_MOST (3 * TICRATE)

// A spot to step to keeps EDGE_MARGIN from any edge the player could slip
// off; stepping away from a blast or blows, no less than the player is
// already (MAP03: on the very edge of a pit, a demon below biting, no spot
// was far enough from it, and the bot stood and died).
#define EDGE_MARGIN (PLAYER_RADIUS + 8.0)

// A projectile is incoming when it will pass within the player's radius
// and PROJECTILE_MARGIN of it, within PROJECTILE_HORIZON tics.
#define PLAYER_RADIUS 16.0
#define PROJECTILE_MARGIN 8.0
#define PROJECTILE_HORIZON 70.0

// A target that moved further than this in a tic teleported.
#define TARGET_JUMP 64.0

// The monsters guarding a spot: those within DANGER_REACH that can see the
// player standing there - or awake within LURK_REACH, that could walk there
// (WayClear) - in full within DANGER_FULL, less and less beyond; asleep and
// facing away, a share of ASLEEP_AWAY (it may sleep through the visit:
// P_LookForPlayers looks only ahead).
#define DANGER_REACH 1024.0
#define DANGER_FULL 512.0
#define ASLEEP_AWAY 0.5

// An item's guards met there whatever is fought where the player is
// (K_Combat_Standing): those shut in a cage with it, and those standing
// within GUARD_NEAR of it (MADDOOM's E3M6: a medikit with a baron on it, the
// baron fought from 90 off, counted as fought anyway; the fight was broken
// off for the medikit 15 times over, each time back into the baron).
#define GUARD_NEAR 96.0

// And what killing them would take of the firepower in hand: of each tough
// one (above WEAK_HEALTH), its health over what the guns held could do to it
// with the rounds there are (InHand), weighed as its danger is; one nothing
// held kills in time (none in hand), FIREPOWER_ALL - all of it and more. The
// user (MADDOOM E3M4, from a pistol start): a baron standing on the blue
// armour was fought with the shotgun for the armour, the shells went, and
// the bot was helpless against the monsters after - "not based purely on
// weapons, but what firepower is going to be left after the fight". What an
// item adds to it is measured against a monster GAIN_RADIUS wide (an imp,
// a zombieman), KEEP_AWAY off (K_Combat_FirepowerGain).
#define FIREPOWER_ALL 10.0
#define GAIN_RADIUS 20.0
#define PLAYER_HEIGHT 56.0

// How far a fight keeps a kind off (keep; KEEP_AWAY for those with none):
// the weak ones are shot from near, as they come; the tougher a kind the
// further, out of reach of its blows, its shots seen coming from further
// off. Monsters fire less the further off they are, at the least past 264
// for those with blows and 392 for those without (P_CheckMissileRange); the
// Cyberdemon's rockets burst on the player from near, and the spider
// mastermind's bullets spread.
//
// The chaingunner is feared as the worst of them, and its fight costs as a
// baron's: a bullet every 4 tics, none of them dodged (the user, MUJDOOM
// MAP01: "chaingunners are pretty deadly, which we didn't notice since most
// of our test runs were on Doom 1 wads" - 121 of the health the bot lost
// there, more than any other kind, much of it while other monsters were
// shot at).
typedef struct
{
    mobjtype_t type;
    const char *name;
    double threat;          // how much to fear it as a target, roughly
    double cost;            // the health a fight with it takes, roughly
    boolean hitscan;        // its attack is a bullet
    double keep;            // how far a fight keeps it off, 0 for KEEP_AWAY
} kind_t;

static const kind_t kinds[] =
{
    { MT_POSSESSED, "zombieman",         3.0,   5.0, true,    0.0 },
    { MT_SHOTGUY,   "shotgun guy",       4.0,  10.0, true,    0.0 },
    { MT_CHAINGUY,  "chaingunner",       6.0,  30.0, true,    0.0 },
    { MT_WOLFSS,    "Wolfenstein SS",    4.0,  10.0, true,    0.0 },
    { MT_SPIDER,    "spider mastermind", 6.0, 100.0, true,  512.0 },
    { MT_VILE,      "arch-vile",         6.0,  50.0, false, 384.0 },
    { MT_PAIN,      "pain elemental",    6.0,  20.0, false, 320.0 },
    { MT_UNDEAD,    "revenant",          4.0,  25.0, false, 320.0 },
    { MT_FATSO,     "mancubus",          4.0,  30.0, false, 384.0 },
    { MT_BABY,      "arachnotron",       4.0,  25.0, false, 320.0 },
    { MT_CYBORG,    "cyberdemon",        6.0, 100.0, false, 512.0 },
    { MT_BRUISER,   "baron of hell",     3.0,  30.0, false, 384.0 },
    { MT_KNIGHT,    "hell knight",       3.0,  20.0, false, 320.0 },
    { MT_HEAD,      "cacodemon",         2.5,  15.0, false, 256.0 },
    { MT_TROOP,     "imp",               2.0,   8.0, false,   0.0 },
    { MT_SERGEANT,  "demon",             2.0,   8.0, false, 256.0 },
    { MT_SHADOWS,   "spectre",           2.0,  10.0, false, 256.0 },
    { MT_SKULL,     "lost soul",         2.0,   6.0, false,   0.0 },
    { MT_KEEN,      "Commander Keen",    0.5,   0.0, false,   0.0 },
    { MT_BOSSBRAIN, "icon of sin",       0.0,   0.0, false,   0.0 },
};

static const kind_t other_kind = { NUMMOBJTYPES, "monster", 1.0, 10.0, false, 0.0 };

typedef struct
{
    weapontype_t weapon;
    weapontype_t slot;      // the number key that brings it up
    const char *name;
    int shot;               // ammo a shot takes
    double damage;          // a shot's average damage, all of it on target
    double tics;            // between shots, firing on
    int lead;               // from the press to the shot leaving: the attack
                            // states before the one that fires
    double spread;          // degrees a shot strays either way
    boolean taps;           // no spread when tapped
    boolean flies;          // a projectile: a moving target can dodge it
    double reach;           // melee: how far it reaches; 0 otherwise
    double range;           // beyond this it rates less and less, down to a
                            // quarter at twice that (shells are not spent
                            // far off); 0 for no limit
} weapon_t;

// The fist's slot brings up the chainsaw when the player has it, and the
// shotgun's the super shotgun.
static const weapon_t weapons[] =
{
    { wp_fist,         wp_fist,     "fist",            0,  11.0, 22.0,  4,  0.0, false, false, 64.0,   0.0 },
    { wp_chainsaw,     wp_fist,     "chainsaw",        0,  11.0,  4.0,  0,  0.0, false, false, 64.0,   0.0 },
    { wp_pistol,       wp_pistol,   "pistol",          1,  10.0, 20.0,  4,  5.6, true,  false,  0.0,   0.0 },
    { wp_shotgun,      wp_shotgun,  "shotgun",         1,  70.0, 37.0,  3,  5.6, false, false,  0.0, 400.0 },
    { wp_supershotgun, wp_shotgun,  "super shotgun",   2, 200.0, 57.0,  3, 11.2, false, false,  0.0, 300.0 },
    { wp_chaingun,     wp_chaingun, "chaingun",        1,  10.0,  4.5,  0,  5.6, true,  false,  0.0,   0.0 },
    { wp_missile,      wp_missile,  "rocket launcher", 1, 120.0, 20.0,  8,  0.0, false, true,   0.0,   0.0 },
    { wp_plasma,       wp_plasma,   "plasma rifle",    1,  22.5,  3.0,  0,  0.0, false, true,   0.0,   0.0 },
    { wp_bfg,          wp_bfg,      "BFG",            40, 500.0, 60.0, 30,  0.0, false, true,   0.0,   0.0 },
};

static k_monster_t *monsters;
static const mobj_t **monster_mobjs;
static int num_monsters;
static int monster_capacity;

static k_projectile_t *projectiles;
static const mobj_t **projectile_mobjs;
static int num_projectiles;
static int projectile_capacity;

// The monsters alive last tic, to tell which died since. Compared, never
// followed: a mobj removed from the level is freed.
static const mobj_t **was_alive;
static int num_was_alive;
static int was_alive_capacity;

// The states of the monsters' attacks: from their missile and melee states
// on, until they go back to chasing.
static byte attack_states[NUMSTATES];
static boolean attack_states_marked;

static k_combatstatus_t status;
static const mobj_t *target_mo;     // the target, last tic
static const mobj_t *lost_mo;       // the target before, and when it was lost
static int lost_tic;
static k_vec2_t target_last;        // where it was then
static k_vec2_t target_velocity;    // smoothed, units per tic
static int wanted = -1;             // the weapon wanted, -1 if none
static int wanted_group;            // how many share in its shot (GroupShot)
static boolean wanted_pair;         // the other shotgun (PAIR_FAR, PAIR_NEAR)
static boolean can_hurt;            // some weapon in hand can hurt the target
                                    // (one not weak: from where a fight keeps
                                    // it, it being no hopeless one)
static int last_switch;             // leveltime of the last switch pressed
static const mobj_t *shot_mo;       // what the last press read was fired at
static int shot_tic = -1;           // and the tic its shot leaves (lead)
static k_vec2_t shot_at;            // where it was last seen
static int unclear_tic;             // the area was last not clear (UpdateClear)
static int last_health = -1;

// The target's health, and when it last went down (or the target changed);
// how many tics in a row it has been the target.
static int target_health;
static int progress_tic;
static int sighted;

// Where the target was over the last CLOSING_TICS, and whether it is
// closing in (PistolRight).
static k_vec2_t target_track[CLOSING_TICS];
static int tracked;
static boolean closing;

// Shots fired since the target was last hurt, told by the ammo the weapon in
// hand uses going down.
static int misses;
static int last_ammo;
static int last_ammo_type = am_noammo;

// Targets given up on for now, and until when; unreachable: given up on as
// one that could not come at the player, only until it can.
typedef struct
{
    const mobj_t *mo;
    int until;
    boolean unreachable;
} ignored_t;

static ignored_t ignored[MAX_IGNORED];

// Battle mode.
static boolean battle;
static int battle_since;
static int battle_kills;            // the kill count when it began
static k_vec2_t anchor;             // where it began
static int calm;                    // tics without a target worth fighting
static int strafe_dir = 1;          // 1 or -1: to the target's left or right
static int strafe_tics;             // until it turns the other way
static const mobj_t *strafe_mo;     // the one strafed round
static k_vec2_t move;               // the velocity wanted
static int moved_tic = -1;          // when ChooseMove last chose it (MOVE_KEEP)
static boolean pressed;             // a monster presses the player (KEEP_PUSH)
static const mobj_t *pressed_mo;    // the one last logged as pressing
static const mobj_t *dead_logged_mo; // and as kept out of a dead end by
static const mobj_t *out_logged_mo; // and as pressing the player out of one
static int presser = -1;            // this tic's, by place in the list, and
static double press;                // by how many KEEP_AWAY inside its distance

// Retreating to open floor (RETREAT_OPEN): the way there (the spot last),
// the point gone for, since when, the tics with nothing pressing; the tics
// pressed hard in a row, and when it may be looked for again.
static boolean retreating;
static boolean retreat_hide;        // out of the sight of a hopeless monster
static boolean retreat_pack;        // or of the pack, outmatched (PACK_LURK)
static const mobj_t *hide_none_mo;  // the one no spot out of its sight was
                                    // found from (logged once)
static int seen_tics;               // in a standoff, seen by it, in a row
static k_vec2_t retreat_points[RETREAT_POINTS];
static int retreat_num_points;
static int retreat_next;
static int retreat_since;
static int retreat_calm;
static int hard_pressed;
static int retreat_again;

// The walk-over lines near the player this tic that do something, which no
// step in a fight crosses (Trips).
static int trips[MAX_TRIPS];
static int num_trips;

// The area with monsters inside the route goes into ahead, as last found
// (K_Combat_MonstersAhead).
static int ahead_area = -1;

// Fights broken off: the brain goes for health, CRITICAL, or dashes for a
// weapon or ammo close by (K_Combat_Escape), and why.
static boolean escape;
static char escape_why[96];

// Rockets, and cells, kept for the tough monsters (RESERVE_SHARE), and for
// the levels ahead (CARRY_ROCKETS, CARRY_CELLS); by ammo type, as logged
// (KeptFrom judges the carry by what the weapon's next shot would leave).
static boolean reserve[NUMAMMO];
static boolean carry[NUMAMMO];
static int reserve_rounds[NUMAMMO];     // the rounds those for the tough ones come to

// A volley at a pack far off (VOLLEY_PACK): on or not; the pack as it
// began, and the member the next rocket goes at (compared, never
// followed); the rockets planned and fired, what each was to do, and those
// it leaves; the rockets held last tic; when one of the pack could last be
// fired at; when it began, and when it began or its last rocket left; the
// kill count as it began. The pack of the last one, until when it gets none (VOLLEY_SKIP). Per
// monster this tic, whether a pack looked at holds it. This level's
// volleys, their rockets and the kills meanwhile, for the summary.
static boolean volley;
static const mobj_t *volley_members[MAX_VOLLEY];
static int volley_count;
static const mobj_t *volley_aim;
static const mobj_t *volley_close;      // the last of the pack aimed at as it came
static int volley_planned;
static int volley_fired;
static double volley_each;
static int volley_floor;
static int volley_rockets;
static int volley_seen;
static int volley_since;
static int volley_shot;
static int volley_kills;
static struct
{
    const mobj_t *mo;
    int until;
} volley_skip[MAX_VOLLEY_SKIP];
static boolean *volley_in;
static int volley_in_capacity;
static int volleys_made;
static int volley_rounds;
static int volley_killed;

// Hopeless monsters (HOPELESS_SHARE): this tic, by place in the list, and per
// weapon whether it would kill one awake in time (K_Combat_Beats); those
// logged as hopeless; the one kept off this tic (by place, -1 if none), the
// one kept off last and for how long in all, and the one passed, until when.
static boolean *hopeless;
static int hopeless_capacity;
static boolean beats[NUMWEAPONS];
static int needed = -1;             // the kind the level needs dead (K_Combat_Needed)
static boolean fight_needed;        // and fought anyway this tic, hopeless or not
static double boss_spare = 1.0;     // the share of the ammo not kept for it (BOSS_MARGIN)
static boolean boss_short;          // none to spare, as last logged
static const mobj_t *hopeless_logged[MAX_HOPELESS];
// A monster fighting another in the player's way (BLOCK_WAIT): which, and
// since when.
static const mobj_t *blocker_mo;
static int blocker_since;

static int avoid = -1;
static const mobj_t *avoid_mo;
static int avoid_tics;
static int avoid_seen;              // when the one kept off was last in sight
static const mobj_t *passed_mo;
static int passed_until;

// Monsters fighting another, logged as left alone (MAX_INFIGHT).
static const mobj_t *infight_logged[MAX_INFIGHT];

// The two giants to set on each other (GIANT_*), NULL if none: whether they
// fight each other, when last seen to; the tics spent on it;
// their health and when it last changed; the way to the spot to stand at.
static const mobj_t *giants_mo[2];
static boolean giants_fighting;
static int giants_fought;
static int giants_tics;
static int giants_none;                 // looks for a spot in a row, none found
static int giants_health;
static int giants_health_tic;
static int giants_skip_until;
static int giants_plan_tic;
static boolean giants_spotted;
static k_vec2_t giants_points[GIANT_POINTS];
static int giants_num_points;
static int giants_next;
static k_vec2_t giant_spots[MAX_GIANT_SPOTS];   // for the brain to go to,
static double giant_costs[MAX_GIANT_SPOTS];     // and what each costs
static int num_giant_spots;
static const mobj_t *giant_left;        // the one left of them, and its kind
static int giant_left_type;

// The player's BFG ball whose spray is to come (BFG_HOLD), this tic: the way
// it flew, where it is, whether it has burst; what the last BFG press was
// fired at; the ball whose spray comes next tic, and the one last logged
// (compared, never followed).
static boolean bfg_pending;
static double bfg_angle;
static k_vec2_t bfg_ball;
static double bfg_z;
static boolean bfg_burst;
static const mobj_t *bfg_mo;
static boolean bfg_spraying;
static const mobj_t *bfg_logged;

// Invulnerable for INVULN_BOLD more, this tic; when a hard fight was last
// on (HARD_LINGER), and when the player was last beset or crowded
// (BESET_LINGER, CARRY_CROWD).
static boolean bold;
static boolean daring;                  // with rockets (DARING_HEALTH), this tic
static int hard_seen;
static int beset_seen;
static int crowd_seen;
static int boss_seen;               // a boss last on the player (BOSS_LINGER),
static int boss_type = -1;          // and its kind

// The spot the brain goes to land on, to telefrag what stands there
// (K_Combat_Telefrag), and its area.
static boolean telefrag_on;
static k_vec2_t telefrag_at;
static int telefrag_area = -1;

// Barrels in the level, live ones and those about to blow up. Barrels that
// would set each other off share a chain; a chain with a barrel within
// BLAST_SAFE of the player is near: never shot, never grazed.
typedef struct
{
    const mobj_t *mo;
    k_vec2_t at;
    double z;
    boolean live;           // not yet shot to death
    int health;
    int chain;              // the first barrel of its chain
} barrel_t;

typedef enum
{
    BARREL_NONE,
    BARREL_WEAPON,          // its blast is worth more than a shot at the target
    BARREL_TRAP,            // by the route ahead, where monsters could set it off
    BARREL_BLOCKING,        // in the way: the brain asked (K_Combat_ShootBarrel)
    BARREL_PRIMED,          // hit already: the next hit sets it off
} barrelwhy_t;

static barrel_t barrels[MAX_BARRELS];
static int num_barrels;
static boolean chain_near[MAX_BARRELS];     // per chain (its first barrel)
static boolean minefield;                   // running on through barrels
static int mine_until;                      // (MINE_BARRELS), till then
static int past_until;                      // run past a boss (PAST_REACH), till then
static double exit_left = -1.0;             // the way left to the exit (K_Combat_ExitLeft)
static int blast_tic;                       // when a barrel last blew up
                                            // within reach of the player

static const mobj_t *barrel_mo;             // the barrel shot at, NULL if none
static int barrel_target = -1;              // its index this tic
static boolean splash;                      // a rocket past it (SPLASH_REACH),
static k_vec2_t splash_at;                  // to burst there
static int splash_tic;
static barrelwhy_t barrel_why;
static int barrel_health;                   // its health last tic
static int barrel_misses;                   // shots that took none of it
static char barrel_reason[64];

// The barrel the brain wants gone (BARREL_BLOCKING), if any.
static boolean blocking_wanted;
static k_vec2_t blocking_at;

// Stepping away from a blast about to go off, or from a monster's blows
// (dodging_blow: from blow_mo), at DODGE_SPEED.
static boolean dodging;
static boolean dodging_blow;
static const mobj_t *blow_mo;
static int blow_since;              // when stepping away from it began (BLOW_MOST)
static int nowhere_until;           // blows left to the route (BLOW_NOWHERE)
static boolean dodging_primed;
static const mobj_t *primed_mo;     // the primed barrel stepped away from last
static int primed_tics;             // and for how long in all

// Out of the way of projectiles, out of a fight (DodgeMissiles): the way
// stepped (of MOVE_WAYS), and whether the route goes on meanwhile.
static boolean dodging_missile;
static int missile_way;
static boolean missile_on_way;

// In battle with nothing to shoot for now: the way stepped out of the way
// of projectiles, -1 if none.
static int battle_way = -1;

// Holding short of an area that is not safe (HOLD_AHEAD): which, where the
// route goes in, where the player stands (creeping on to hold_end, along
// the way creeping goes, its point crept toward next), since when, the
// tics with nothing worth fighting, and whether it has crept, the hits and
// sidesteps from outside (HOLD_FIRE); the area gone into after a hold,
// until when; the hold given up as its door shut, its start, and until when
// it is taken up again from there.
static boolean holding;
static boolean ledge_holding;               // short of a ledge (LEDGE_*)
static k_vec2_t ledge_at;                   // where the ledge begins
static int ledge_since;
static int ledge_health;                    // the player's, as the hold began
static int ledge_clear;                     // tics no monster that shoots saw it
static int ledge_stopped;                   // when the last hold was over
static k_vec2_t ledge_skip_at;              // not held short of again
static int ledge_skip_until;
static int hold_area;
static k_vec2_t hold_spot;
static k_vec2_t hold_end;
static k_vec2_t creep_points[CREEP_POINTS];
static int creep_num_points;
static int creep_next;
static int hold_since;
static int hold_quiet;
static boolean hold_crept;
static int hold_fire;
static const mobj_t *hold_fire_what;    // the projectile last counted
static double hold_nearest;         // the nearest to the spot lately, and the
static int hold_stall;              // tics since (HOLD_STALL)
static int hold_skip_area = -1;
static int hold_skip_until;
static int hold_shut_area = -1;
static int hold_shut_since;
static int hold_shut_until;

// Walking warily (WARY_*): on, standing after a fight, when the last fight
// was over, the tics of it since the last kill and the kill count then, and
// until when it is not taken up again; passing a mover (K_Combat_Hurry).
static boolean wary;
static boolean wary_waiting;
static int wary_since;
static int wary_count;                  // this tic's: how many near the way on,
static double wary_risk;                // and what they would cost
static int battle_over = -WARY_WAIT;
static int wary_tics;
static int wary_kills;
static int wary_skip_until;
static boolean hurry;

// The biter that has the player cornered (CORNER_*), until when; how long
// one has pressed it within CORNER_EDGE.
static const mobj_t *cornered_mo;
static int cornered_until;
static int corner_tics;

// The line of the crusher the brain sets going or waits for, -1 if none
// (K_Combat_Crushing); this tic's monsters it kills, by place in the list,
// worked out for that line (crushed_line).
static int crushing_line = -1;
static int crushed_line = -1;
static boolean *crush_kills;
static int crush_kills_capacity;

// Ducking (DUCK_REPLAN): the way there (the spot last) and the point gone
// for, out of whose sight (a monster or a missile; compared, never
// followed), what, since when, the tics since its blow was last coming,
// and the blow the player found no cover from (logged once). Before it:
// out of whose sight a spot was looked for, when, whether found, and how
// long getting there takes, and whether a duck is due within a rocket's
// lead. And the cell search's (DUCK_GRAPH_REACH): per cell, how far, where
// it is come into, and from which cell.
static boolean ducking;
static boolean duck_soon;
static boolean bfg_duck_soon;           // within a BFG ball's wind-up (DuckDespiteBfg)
static const mobj_t *bfg_stay_from;     // the blow last not ducked from for it, logged
static k_vec2_t duck_points[DUCK_POINTS];
static int duck_num_points;
static int duck_next;
static const mobj_t *duck_from;
static char duck_what[32];
static int duck_since;
static int duck_calm;
static const mobj_t *duck_none_from;
static const mobj_t *plan_from;
static int plan_tic;
static boolean plan_found;
static int plan_tics;
static double *cover_distance;
static k_vec2_t *cover_entry;
static int *cover_from;
static int *cover_hops;
static int *cover_open;
static int cover_capacity;

// Fighting from cover (COVER_REACH): whether a spot is held to, it, the
// cover beside it, out of whose sight, when looked at last, and the one no
// cover was found from (logged once).
static boolean peeking;
static k_vec2_t peek_spot;
static k_vec2_t peek_hide;

// Where the player stands this tic: steps are from there (Steppable).
static k_vec2_t standing_at;
static const mobj_t *peek_mo;
static int peek_tic;
static const mobj_t *peek_none_mo;

// Outmatched (OUTMATCH_SHARE), and when last at OUTMATCH_LEAVE or more; the
// pack this tic (by place in the list, the costliest MAX_PACK); hiding from
// it (PACK_LURK): seen out of cover for how long, waiting round the corner
// until when, and not again until when.
static boolean outmatched;
static int outmatched_seen;
static int pack[MAX_PACK];
static int num_pack;
static int pack_exposed;
static int pack_lurk_until;
static int pack_again;

// What exposes the player (EXPOSE_WEIGHT): this tic's costliest awake
// monsters in sight, but the target.
static int exposers[MAX_EXPOSERS];
static int num_exposers;

// When a monster or its shot last hurt the player.
static int hurt_tic;

// Whether monsters could come at the player (WayClear), judged at tic.
typedef struct
{
    const mobj_t *mo;
    int tic;
    boolean reaches;
} reachmemo_t;

static reachmemo_t reach_memo[MAX_REACH_MEMO];

// And whether they could walk to some point of the route (UpdateOnWay).
static reachmemo_t walk_memo[MAX_REACH_MEMO];

// Monsters whose blows hurt the player, and until when they can come at it
// (STRUCK_TICS).
typedef struct
{
    const mobj_t *mo;
    int until;
} struck_t;

static struck_t struck[MAX_STRUCK];

// Comfy: those that cannot come at the player are fought as any; and the
// shots on the way at the target that cannot.
static boolean comfy;
static int out_shots;

// The monsters in an area the route goes into (ON_WAY_REACH), and those of
// them run past: this tic, by place in the list, for the first on_way_count.
static boolean *on_way;
static boolean *run_past;
static int on_way_capacity;
static int on_way_count;

static double ToMap(fixed_t value)
{
    return value / 65536.0;
}

static double Distance(k_vec2_t a, k_vec2_t b)
{
    return sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
}

static double Wrap(double angle)
{
    return atan2(sin(angle), cos(angle));
}

static const kind_t *Kind(int type)
{
    int i;

    for (i = 0; i < arrlen(kinds); ++i)
    {
        if (kinds[i].type == type)
        {
            return &kinds[i];
        }
    }

    return &other_kind;
}

// Projectiles and other things that hurt the player.
static const char *ThingName(int type)
{
    switch (type)
    {
        case MT_TROOPSHOT:      return "imp fireball";
        case MT_HEADSHOT:       return "cacodemon ball";
        case MT_BRUISERSHOT:    return "baron ball";
        case MT_ARACHPLAZ:      return "arachnotron plasma";
        case MT_FATSHOT:        return "mancubus fireball";
        case MT_TRACER:         return "revenant missile";
        case MT_ROCKET:         return "rocket";
        case MT_PLASMA:         return "plasma";
        case MT_BFG:            return "BFG ball";
        case MT_SPAWNSHOT:      return "spawn cube";
        case MT_BARREL:         return "barrel";
        case MT_BOSSBRAIN:      return "boss brain";
        default:                return Kind(type)->name;
    }
}

static const weapon_t *WeaponOf(int weapon)
{
    int i;

    for (i = 0; i < arrlen(weapons); ++i)
    {
        if (weapons[i].weapon == weapon)
        {
            return &weapons[i];
        }
    }

    return NULL;
}

static boolean IsMonster(const mobj_t *mo)
{
    return (mo->flags & MF_COUNTKILL) || mo->type == MT_SKULL;
}

static void MarkAttackStates(void)
{
    int t, k, s, steps;

    if (attack_states_marked)
    {
        return;
    }

    for (t = 0; t < NUMMOBJTYPES; ++t)
    {
        const mobjinfo_t *info = &mobjinfo[t];
        int starts[2] = { info->missilestate, info->meleestate };

        for (k = 0; k < 2; ++k)
        {
            for (s = starts[k], steps = 0;
                 s > S_NULL && s < NUMSTATES && s != info->seestate && s != info->spawnstate
                 && !attack_states[s] && steps < 32; ++steps)
            {
                attack_states[s] = 1;
                s = states[s].nextstate;
            }
        }
    }

    attack_states_marked = true;
}

// The height a player's shots leave from (P_LineAttack, P_AimLineAttack):
// 8 above its middle.
static double GunHeight(const mobj_t *player_mo)
{
    return ToMap(player_mo->z) + ToMap(player_mo->height) * 0.5 + 8.0;
}

static void AddMonster(const mobj_t *mo, const mobj_t *player_mo, k_vec2_t me)
{
    const kind_t *kind = Kind(mo->type);
    k_monster_t *monster;

    if (num_monsters == monster_capacity)
    {
        monster_capacity = SDL_max(64, monster_capacity * 2);
        monsters = realloc(monsters, monster_capacity * sizeof(*monsters));
        monster_mobjs = realloc(monster_mobjs, monster_capacity * sizeof(*monster_mobjs));
    }

    monster = &monsters[num_monsters];
    monster_mobjs[num_monsters++] = mo;
    monster->type = mo->type;
    monster->name = kind->name;
    monster->at.x = ToMap(mo->x);
    monster->at.y = ToMap(mo->y);
    monster->angle = mo->angle * (2.0 * K_PI / 4294967296.0);
    monster->radius = ToMap(mo->radius);
    monster->health = mo->health;
    monster->awake = mo->target != NULL;
    monster->infighting = mo->target != NULL && mo->target->player == NULL
                       && mo->target->health > 0 && (mo->target->flags & MF_SHOOTABLE)
                       && mo->type != needed;
    monster->attacking = mo->state != NULL && attack_states[mo->state - states];
    monster->hitscan = kind->hitscan;
    monster->z = ToMap(mo->z);
    monster->height = ToMap(mo->height);
    monster->distance = Distance(me, monster->at);
    monster->visible = monster->distance <= SIGHT_REACH && K_Sight_Things(player_mo, mo);
    monster->shootable = monster->visible
                      && K_Sight_Aim(me.x, me.y, GunHeight(player_mo), monster->at.x,
                                     monster->at.y, monster->z, monster->z + monster->height);

    ++status.alive;
    status.visible += monster->visible;
    status.awake += monster->visible && monster->awake;
}

static void AddProjectile(const mobj_t *mo, const mobj_t *player_mo, k_vec2_t me)
{
    k_projectile_t *projectile;
    double rx, ry, vv, t;

    if (num_projectiles == projectile_capacity)
    {
        projectile_capacity = SDL_max(64, projectile_capacity * 2);
        projectiles = realloc(projectiles, projectile_capacity * sizeof(*projectiles));
        projectile_mobjs = realloc(projectile_mobjs,
                                   projectile_capacity * sizeof(*projectile_mobjs));
    }

    projectile_mobjs[num_projectiles] = mo;
    projectile = &projectiles[num_projectiles++];
    projectile->name = ThingName(mo->type);
    projectile->at.x = ToMap(mo->x);
    projectile->at.y = ToMap(mo->y);
    projectile->velocity.x = ToMap(mo->momx);
    projectile->velocity.y = ToMap(mo->momy);
    projectile->radius = ToMap(mo->radius);
    projectile->own = mo->target == player_mo;
    projectile->incoming = false;
    projectile->eta = 0.0;

    // Its closest approach, the player standing still.
    rx = projectile->at.x - me.x;
    ry = projectile->at.y - me.y;
    vv = projectile->velocity.x * projectile->velocity.x
       + projectile->velocity.y * projectile->velocity.y;

    if (projectile->own || vv < 1e-6)
    {
        return;
    }

    t = -(rx * projectile->velocity.x + ry * projectile->velocity.y) / vv;

    if (t > 0.0 && t < PROJECTILE_HORIZON)
    {
        double cx = rx + projectile->velocity.x * t;
        double cy = ry + projectile->velocity.y * t;

        if (sqrt(cx * cx + cy * cy) < PLAYER_RADIUS + projectile->radius + PROJECTILE_MARGIN)
        {
            projectile->incoming = true;
            projectile->eta = t;
        }
    }
}

// The larger of the x and y distances: how the engine measures a blast.
static double AxisDistance(k_vec2_t a, k_vec2_t b)
{
    return SDL_max(fabs(b.x - a.x), fabs(b.y - a.y));
}

// A barrel standing, or shot and about to blow up (before A_Explode). Its
// chain is worked out later (UpdateChains).
static void AddBarrel(const mobj_t *mo, boolean *changed)
{
    boolean live = mo->health > 0 && (mo->flags & MF_SHOOTABLE);
    k_vec2_t at = { ToMap(mo->x), ToMap(mo->y) };
    barrel_t *barrel;

    if (!live && mo->state == &states[S_BEXP4]
     && AxisDistance(at, standing_at) < BLAST + PLAYER_RADIUS)
    {
        blast_tic = leveltime;
    }

    if (num_barrels == MAX_BARRELS
     || (!live && (mo->state == NULL || mo->state - states < S_BEXP
                   || mo->state - states >= S_BEXP4)))
    {
        return;
    }

    barrel = &barrels[num_barrels++];
    *changed |= barrel->mo != mo || barrel->live != live;
    barrel->mo = mo;
    barrel->at.x = ToMap(mo->x);
    barrel->at.y = ToMap(mo->y);
    barrel->z = ToMap(mo->z);
    barrel->live = live;
    barrel->health = mo->health;
}

// Hit already, and still standing: the next hit sets it off.
static boolean Primed(const barrel_t *barrel)
{
    return barrel->live && barrel->health < BARREL_HEALTH;
}

static int ChainOf(int i)
{
    while (barrels[i].chain != i)
    {
        i = barrels[i].chain = barrels[barrels[i].chain].chain;
    }

    return i;
}

// Whether a barrel within BLAST_SAFE of the player standing at `at` is a
// danger to it: its blast could see the player (a dead barrel is a quarter
// of its height, BLAST_HEIGHT), or the gun could hit it (the user, E1M7:
// through a door going up, the gun could hit a barrel 104 off that the blast
// could not see yet, and the bot shot at it; a door is open by the time the
// barrel goes off).
static boolean BarrelNear(const barrel_t *barrel, k_vec2_t at, const mobj_t *player_mo)
{
    double eye = ToMap(player_mo->z) + ToMap(player_mo->height) * 0.75;

    return barrel->live && AxisDistance(at, barrel->at) < BLAST_SAFE
        && (K_Sight_Check(at.x, at.y, eye, barrel->at.x, barrel->at.y, barrel->z,
                          barrel->z + BLAST_HEIGHT)
            || K_Sight_Aim(at.x, at.y, GunHeight(player_mo), barrel->at.x, barrel->at.y,
                           barrel->z, barrel->z + BARREL_HEIGHT));
}

// Which live barrels would set each other off, when the list changed
// (live barrels stand still); and which chains are near the player: have a
// barrel near it (BarrelNear).
static void UpdateChains(boolean changed, const mobj_t *player_mo)
{
    k_vec2_t me = { ToMap(player_mo->x), ToMap(player_mo->y) };
    int i, j;

    if (changed)
    {
        for (i = 0; i < num_barrels; ++i)
        {
            barrels[i].chain = i;
        }

        for (i = 0; i < num_barrels; ++i)
        {
            for (j = i + 1; j < num_barrels; ++j)
            {
                if (barrels[i].live && barrels[j].live
                 && AxisDistance(barrels[i].at, barrels[j].at) < BARREL_CHAIN
                 && ChainOf(i) != ChainOf(j) && K_Sight_Things(barrels[j].mo, barrels[i].mo))
                {
                    barrels[ChainOf(j)].chain = ChainOf(i);
                }
            }
        }

        for (i = 0; i < num_barrels; ++i)
        {
            ChainOf(i);
        }
    }

    for (i = 0; i < num_barrels; ++i)
    {
        chain_near[i] = false;
    }

    for (i = 0; i < num_barrels; ++i)
    {
        if (!chain_near[barrels[i].chain] && BarrelNear(&barrels[i], me, player_mo))
        {
            chain_near[barrels[i].chain] = true;
        }
    }
}

// Whether a live barrel is near enough that a melee blow might hit it.
static boolean BarrelBeside(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    int i;

    for (i = 0; i < num_barrels; ++i)
    {
        if (barrels[i].live && AxisDistance(me, barrels[i].at) < BLAST_SAFE)
        {
            return true;
        }
    }

    return false;
}

static boolean WasAlive(const mobj_t *mo)
{
    int i;

    for (i = 0; i < num_was_alive; ++i)
    {
        if (was_alive[i] == mo)
        {
            return true;
        }
    }

    return false;
}

// A BFG ball of the player's: its spray to come, in flight or burst (the
// spray runs on entering S_BFGLAND3), and the tic before it.
static void NoteBfg(const mobj_t *mo)
{
    boolean flying = (mo->flags & MF_MISSILE) != 0;

    if (!flying && mo->state != &states[S_BFGLAND] && mo->state != &states[S_BFGLAND2])
    {
        return;
    }

    bfg_pending = true;
    bfg_angle = mo->angle * (2.0 * K_PI / 4294967296.0);
    bfg_ball.x = ToMap(mo->x);
    bfg_ball.y = ToMap(mo->y);
    bfg_z = ToMap(mo->z);
    bfg_burst = !flying;

    if (mo->state == &states[S_BFGLAND2] && mo->tics <= 1 && mo != bfg_logged)
    {
        bfg_spraying = true;
        bfg_logged = mo;
    }
}

// The monsters and projectiles, and the monsters that died since last tic.
static void Collect(const player_t *player)
{
    const mobj_t *player_mo = player->mo;
    k_vec2_t me = { ToMap(player_mo->x), ToMap(player_mo->y) };
    const thinker_t *thinker;
    int was_barrels = num_barrels;
    boolean changed = false;
    int i;

    num_monsters = 0;
    num_projectiles = 0;
    num_barrels = 0;
    status.alive = status.visible = status.awake = 0;
    bfg_pending = false;
    bfg_spraying = false;
    K_Threat_Begin(player_mo);

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        const mobj_t *mo = (const mobj_t *) thinker;

        if (thinker->function.acp1 != (actionf_p1) P_MobjThinker)
        {
            continue;
        }

        if (mo->type == MT_BFG && mo->target == player_mo)
        {
            NoteBfg(mo);
        }

        if (mo->flags & MF_MISSILE)
        {
            AddProjectile(mo, player_mo, me);
            K_Threat_AddMissile(mo);
        }
        else if (mo->type == MT_BARREL)
        {
            AddBarrel(mo, &changed);
        }
        else if (IsMonster(mo))
        {
            if (mo->health > 0 && !(mo->flags & MF_CORPSE))
            {
                AddMonster(mo, player_mo, me);
                K_Threat_AddMonster(mo, monsters[num_monsters - 1].visible);
            }
            else if (WasAlive(mo))
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s is dead (%d kills of %d)",
                      Kind(mo->type)->name, player->killcount, totalkills);
            }
        }
    }

    if (was_alive_capacity < num_monsters)
    {
        was_alive_capacity = monster_capacity;
        was_alive = realloc(was_alive, was_alive_capacity * sizeof(*was_alive));
    }

    for (i = 0; i < num_monsters; ++i)
    {
        was_alive[i] = monster_mobjs[i];
    }

    num_was_alive = num_monsters;

    // Winding up: the ball will leave facing what it was fired at.
    if (!bfg_pending && bfg_mo != NULL && shot_mo == bfg_mo && gametic <= shot_tic
     && player->readyweapon == wp_bfg)
    {
        for (i = 0; i < num_monsters && monster_mobjs[i] != bfg_mo; ++i)
        {
        }

        if (i < num_monsters)
        {
            bfg_pending = true;
            bfg_burst = false;
            bfg_angle = atan2(monsters[i].at.y - me.y, monsters[i].at.x - me.x);
            bfg_ball = monsters[i].at;
            bfg_z = monsters[i].z;
        }
    }

    UpdateChains(changed || num_barrels != was_barrels, player_mo);
    K_Threat_End();
    status.threats = K_Threat_Count();
}

// "the imp", "its own blast"; what hurt the player.
static void AttackerName(const player_t *player, char *buf, int buf_len)
{
    if (player->attacker == NULL && blast_tic > 0 && leveltime - blast_tic <= 1)
    {
        // Set off by one whose own blast nobody is behind.
        M_StringCopy(buf, "a barrel blowing up", buf_len);
    }
    else if (player->attacker == NULL)
    {
        M_StringCopy(buf, "a floor that hurts, or a crusher", buf_len);
    }
    else if (player->attacker == player->mo)
    {
        // A barrel's blast counts as whoever set it off.
        M_StringCopy(buf, "a blast it set off (its rocket, or a barrel)", buf_len);
    }
    else
    {
        M_snprintf(buf, buf_len, "the %s", ThingName(player->attacker->type));
    }
}

// A monster's blow hurt the player from `distance` off: it can come at the
// player for STRUCK_TICS (Reaches) - logged if it was judged one that
// cannot.
static void Strike(const mobj_t *mo, double distance)
{
    int i, slot = 0;

    for (i = 0; i < MAX_STRUCK; ++i)
    {
        if (struck[i].mo == mo)
        {
            slot = i;
            break;
        }

        if (struck[i].until < struck[slot].until)
        {
            slot = i;
        }
    }

    for (i = 0; i < MAX_REACH_MEMO; ++i)
    {
        if (reach_memo[i].mo == mo && !reach_memo[i].reaches
         && (struck[slot].mo != mo || leveltime >= struck[slot].until))
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s's blow reached the player from %.0f units "
                  "off - it can come at the player after all, for %d s", ThingName(mo->type),
                  distance, STRUCK_TICS / TICRATE);
            break;
        }
    }

    struck[slot].mo = mo;
    struck[slot].until = leveltime + STRUCK_TICS;
}

static int IndexOf(const mobj_t *mo);
static boolean Reaches(int index);

// A hit on the player, or a sidestep (out of the way of `what`, once for
// each: a fireball can start a sidestep a few times as it comes), while
// holding, from a monster waiting does not bring (HOLD_FIRE): one that
// cannot come at the player, or one outside the area held - in another
// area than that and the player's own, not in a door or lift.
static void FireOnHold(const mobj_t *from, const mobj_t *what, k_vec2_t me)
{
    const k_areamap_t *areas = K_Area_Get();
    int area, i;

    if (!holding || from == NULL || !IsMonster(from) || (what != NULL && what == hold_fire_what))
    {
        return;
    }

    area = K_Area_Of(K_Map_CellAt(ToMap(from->x), ToMap(from->y)));
    i = IndexOf(from);

    if ((i >= 0 && !Reaches(i))
     || (area != hold_area && area != K_Area_Of(K_Map_CellAt(me.x, me.y))
         && (area < 0 || !areas->areas[area].passage)))
    {
        ++hold_fire;
        hold_fire_what = what;
    }
}

// Hits from monsters and blasts; not from floors that hurt, which come
// every 32 tics and are counted by the route (k_path.c). A projectile's
// (k_threat.h) with how long it was seen coming, and what the player was
// doing about it, and counted. A monster's blow (no projectile, no bullet,
// from within BLOW_REACH) marks it as one that can come at the player
// (Strike).
static void LogHits(const player_t *player)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    char name[64];
    const char *by;
    int damage, seen, foreseen;

    if (last_health >= 0 && player->health < last_health && player->attacker != NULL)
    {
        const mobj_t *attacker = player->attacker;

        damage = last_health - player->health;
        by = attacker != player->mo ? K_Threat_HitBy(&seen, &foreseen) : NULL;

        if (by != NULL)
        {
            ++status.missile_hits;
            status.missile_damage += damage;

            if (seen >= DODGEABLE_TICS)
            {
                ++status.dodgeable_hits;
                status.dodgeable_damage += damage;
                status.foreseen_hits += foreseen > 0;
            }

            K_Log(K_LOG_COMBAT, K_LOG_INFO, "hit for %d by the %s, seen %.1f s before%s, %s - "
                  "%d health left", damage, by, (double) seen / TICRATE,
                  seen < DODGEABLE_TICS ? ""
                  : foreseen > 0 ? " (in time to dodge; foreseen, every way cost more)"
                  : foreseen == 0 ? " (in time to dodge; not foreseen)"
                  : " (in time to dodge; no way judged)",
                  ducking ? "ducking" : battle ? "fighting" : dodging_missile ? "dodging"
                  : nav->action == K_ACTION_RIDE ? "riding a lift"
                  : !K_Nav_CanPause() ? "working a door, lift or switch, or jumping"
                  : "not dodging", player->health);
        }
        else
        {
            AttackerName(player, name, sizeof(name));
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "hit for %d by %s - %d health left", damage, name,
                  player->health);
        }

        if (attacker != player->mo)
        {
            k_vec2_t from = { ToMap(attacker->x), ToMap(attacker->y) };
            double distance = Distance(me, from);

            hurt_tic = leveltime;
            FireOnHold(attacker, NULL, me);

            if (IsMonster(attacker) && Kind(attacker->type)->cost >= HARD_ONE)
            {
                boss_seen = leveltime;
                boss_type = attacker->type;
            }

            if (by == NULL && IsMonster(attacker) && !Kind(attacker->type)->hitscan
             && distance < BLOW_REACH)
            {
                Strike(attacker, distance);
            }
        }
    }

    last_health = player->health;
}

static boolean CanFire(const player_t *player, const weapon_t *weapon)
{
    ammotype_t ammo = weaponinfo[weapon->weapon].ammo;

    return player->weaponowned[weapon->weapon]
        && (ammo == am_noammo || player->ammo[ammo] >= weapon->shot);
}

// Whether its number key brings it up: not the fist with the chainsaw in
// hand's reach, nor the shotgun once the player has the super shotgun - but
// with either shotgun in hand, no switch on (PAIR_NEAR).
static boolean Selectable(const player_t *player, const weapon_t *weapon)
{
    return !(weapon->weapon == wp_fist && player->weaponowned[wp_chainsaw])
        && !(weapon->weapon == wp_shotgun && player->weaponowned[wp_supershotgun]
             && !((player->readyweapon == wp_shotgun || player->readyweapon == wp_supershotgun)
                  && player->pendingweapon == wp_nochange));
}

// Whether a lost soul that could charge at the player is within SOUL_CLEAR of
// it: no rockets. Awake, in sight, not fighting another (the user, Doom II
// MAP15: out of bullets and shells, the rocket launcher just picked up, lost
// souls all about - asleep, behind walls, charging at each other - and the
// bot stood looking at a shotgun guy 302 off, nothing to shoot it with,
// shot from 76 health to 26).
static boolean SoulNear(void)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].type == MT_SKULL && monsters[i].distance < SOUL_CLEAR
         && monsters[i].awake && monsters[i].visible && !monsters[i].infighting)
        {
            return true;
        }
    }

    return false;
}

// What share of its flight a rocket fired along the unit way (ux, uy) gains
// on the player: 1 standing or running off, less the faster it runs along.
// In a fight, as it runs now; on the way, as the route runs on after the
// shot, at RUN_SPEED toward the next waypoint (E1M9: fired at a standstill,
// the player then ran on at 16 a tic behind the rocket into its burst).
#define RUN_SPEED 16.0

static double RocketGain(const player_t *player, double ux, double uy)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    double run = ToMap(player->mo->momx) * ux + ToMap(player->mo->momy) * uy;

    if (!battle && !holding && !dodging && !ducking && path != NULL
     && nav->state == K_NAV_DRIVING && nav->target >= 0 && nav->target < path->num_points)
    {
        double dx = path->points[nav->target].x - ToMap(player->mo->x);
        double dy = path->points[nav->target].y - ToMap(player->mo->y);
        double length = sqrt(dx * dx + dy * dy);

        if (length > 1e-6)
        {
            run = SDL_max(run, RUN_SPEED * (dx * ux + dy * uy) / length);
        }
    }

    return (ROCKET_SPEED - SDL_max(0.0, SDL_min(run, ROCKET_SPEED - 1.0))) / ROCKET_SPEED;
}

// RocketGain for rating the rocket launcher: in a fight as if the player
// stood - it moves as the fight wants, and with rockets wanted does not run
// at the target (ChooseMove); they are fired only as it runs (RocketClear).
// E3M9: the launcher up for the cyberdemon 391 off, the pistol 1.5 s later
// at 369 - strafing on a slant toward it, the rockets rated nothing - three
// times, the bullets gone on it and on cacodemons, none left for the
// hitscanners in the red key's room.
static double RateGain(const player_t *player, double ux, double uy)
{
    return battle ? 1.0 : RocketGain(player, ux, uy);
}

static int SpawnHealth(int type);

// Whether the monster is one of the pack of the volley on (VOLLEY_PACK).
static boolean InVolley(const mobj_t *mo)
{
    int k;

    for (k = 0; volley && k < volley_count; ++k)
    {
        if (volley_members[k] == mo)
        {
            return true;
        }
    }

    return false;
}

// How far off the player a rocket must burst, as the blast measures it (the
// larger of the x and y distances): ROCKET_SAFE; sturdy, at a monster that
// is not weak, or one of a volley's pack (the user: a demon of it running
// at the player is cleared with a rocket, "maybe absorbing some damage"),
// or at any while daring (DARING_HEALTH, the armour not needed then),
// STURDY_SAFE.
static double SafeBurst(const player_t *player, const k_monster_t *monster)
{
    boolean pack = monster != NULL && monster >= monsters && monster < monsters + num_monsters
                && InVolley(monster_mobjs[monster - monsters]);

    return monster != NULL && (SpawnHealth(monster->type) > WEAK_HEALTH || pack || daring)
        && player->health >= STURDY_HEALTH
        && (player->armorpoints >= STURDY_ARMOUR || daring)
           ? STURDY_SAFE : ROCKET_SAFE;
}

// How far a rocket flies along the unit way (ux, uy) before it is SafeBurst
// off: further on a slant, 1.41 times as far on the diagonal.
static double RocketMin(const player_t *player, const k_monster_t *monster, double ux, double uy)
{
    return SafeBurst(player, monster) / SDL_max(SDL_max(fabs(ux), fabs(uy)), 0.7071);
}

// RocketMin toward the monster from where the player is; the diagonal for
// none.
static double RocketMinTo(const player_t *player, const k_monster_t *monster)
{
    double dx, dy, length;

    if (monster == NULL)
    {
        return RocketMin(player, NULL, 0.7071, 0.7071);
    }

    dx = monster->at.x - ToMap(player->mo->x);
    dy = monster->at.y - ToMap(player->mo->y);
    length = sqrt(dx * dx + dy * dy);

    return length > 1e-6 ? RocketMin(player, monster, dx / length, dy / length)
                         : RocketMin(player, monster, 0.7071, 0.7071);
}

// The share of a bullet's or a pellet's damage that lands on a thing of the
// radius at the distance: as the spread allows (none when tapped far off),
// less and less beyond the weapon's range.
static double HitShare(const weapon_t *weapon, double distance, double radius)
{
    double hit = 1.0;

    if (!(weapon->taps && distance > TAP_DISTANCE))
    {
        double half = atan2(radius, distance) * 180.0 / K_PI;

        hit = SDL_min(1.0, half / weapon->spread);
    }

    if (weapon->range > 0.0 && distance > weapon->range)
    {
        double share = weapon->range / distance;

        hit *= SDL_max(0.25, share * share);
    }

    return hit;
}

// A projectile lands less often the farther it flies - the longer the
// monster has to walk out of its way: one in 1 + distance / BALL_MISS on
// one of BALL_RADIUS (an imp's, what it was judged on), the farther in
// step with a bigger one's width (the user, 2026-11-28: the bot fought the
// spider mastermind from 840 off with the chaingun in hand - the BFG rated
// only 1.4 times as well, with 38% of its balls landing on a thing 256
// wide; now 80%, and the BFG brought up).
#define BALL_MISS 512.0
#define BALL_RADIUS 20.0

// The damage a shot of the weapon would do, on average, to a thing of the
// radius at the distance (the monster, if not NULL): 0 if it cannot fire,
// the thing is out of a melee weapon's reach, a barrel is beside the player
// (a blow could set it off), or a rocket could hurt the player too
// (RocketMinTo, the player's run toward the thing counted - RocketGain;
// SOUL_CLEAR).
static double ShotDamage(const player_t *player, const weapon_t *weapon, double distance,
                         double radius, const k_monster_t *monster)
{
    const k_vec2_t *at = monster != NULL ? &monster->at : NULL;
    double damage = weapon->damage, hit = 1.0, gain = 1.0;

    if (!CanFire(player, weapon))
    {
        return 0.0;
    }

    if (weapon->reach > 0.0)
    {
        if (distance - radius > weapon->reach || BarrelBeside(player))
        {
            return 0.0;
        }

        if (weapon->weapon == wp_fist && player->powers[pw_strength])
        {
            damage *= 10.0;
        }
    }
    else if (weapon->flies)
    {
        if (at != NULL && distance > 1e-6)
        {
            gain = RateGain(player, (at->x - ToMap(player->mo->x)) / distance,
                            (at->y - ToMap(player->mo->y)) / distance);
        }

        if (weapon->weapon == wp_missile && player->powers[pw_invulnerability] < INVULN_LEFT
         && (distance - radius - ROCKET_RADIUS < RocketMinTo(player, monster) / gain
             || SoulNear()))
        {
            return 0.0;
        }

        hit = 1.0 / (1.0 + distance / (BALL_MISS * SDL_max(1.0, radius / BALL_RADIUS)));
    }
    else
    {
        hit = HitShare(weapon, distance, radius);
    }

    return damage * hit;
}

// The damage a tic the weapon would do to the monster, no more than kills
// it counting (and a half: not all hits land as hoped).
static double Rating(const player_t *player, const weapon_t *weapon, const k_monster_t *monster)
{
    return SDL_min(ShotDamage(player, weapon, monster->distance, monster->radius, monster),
                   monster->health * 1.5) / weapon->tics;
}

static boolean Ignored(const mobj_t *mo)
{
    int i;

    for (i = 0; i < MAX_IGNORED; ++i)
    {
        if (ignored[i].mo == mo && leveltime < ignored[i].until)
        {
            return true;
        }
    }

    return false;
}

static void Ignore(const mobj_t *mo, int tics, boolean unreachable)
{
    int i, slot = 0;

    for (i = 0; i < MAX_IGNORED; ++i)
    {
        if (ignored[i].until < ignored[slot].until)
        {
            slot = i;
        }
    }

    ignored[slot].mo = mo;
    ignored[slot].until = leveltime + tics;
    ignored[slot].unreachable = unreachable;
}

static void DropTarget(void)
{
    status.target = -1;
    target_mo = NULL;
    wanted = -1;
    can_hurt = false;
    status.weapon = NULL;
    status.sawing = false;
    sighted = 0;
    misses = 0;
}

// The target in this tic's list, found by its mobj; -1 if it is gone.
static int IndexOf(const mobj_t *mo)
{
    int i;

    for (i = 0; mo != NULL && i < num_monsters; ++i)
    {
        if (monster_mobjs[i] == mo)
        {
            return i;
        }
    }

    return -1;
}

// Where the BFG ball pending bursts, to be kept in sight (BFG_HOLD): the
// monster it was fired at, while it flies and that one lives; else the ball,
// the height of a monster round it.
static void BfgAnchor(k_vec2_t *at, double *bottom, double *top)
{
    int i = bfg_burst ? -1 : IndexOf(bfg_mo);

    if (i >= 0)
    {
        *at = monsters[i].at;
        *bottom = monsters[i].z;
        *top = monsters[i].z + monsters[i].height;
    }
    else
    {
        *at = bfg_ball;
        *bottom = bfg_z - 24.0;
        *top = bfg_z + 32.0;
    }
}

// Whether the spray of the BFG ball pending, from a player at `from` with
// its gun at `gun`, would find what is round its burst: in sight, within
// BFG_CONE of the ball's way and BFG_REACH. True when none is pending.
static boolean BfgSees(k_vec2_t from, double gun)
{
    double bottom, top;
    k_vec2_t at;

    if (!bfg_pending)
    {
        return true;
    }

    BfgAnchor(&at, &bottom, &top);

    return Distance(from, at) <= BFG_REACH
        && (Distance(from, at) < BFG_NEAR
            || fabs(Wrap(atan2(at.y - from.y, at.x - from.x) - bfg_angle)) <= BFG_CONE)
        && K_Sight_Aim(from.x, from.y, gun, at.x, at.y, bottom, top);
}

// The monsters the spray of the BFG ball pending would find from where the
// player is now: in the shots' reach, within BFG_CONE of the ball's way and
// BFG_REACH; by their places in the list, up to max. None when none is
// pending.
static int BfgCone(k_vec2_t me, int *cone, int max)
{
    int count = 0, i;

    for (i = 0; bfg_pending && i < num_monsters && count < max; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (monster->shootable && Kind(monster->type)->cost > 0.0
         && monster->distance <= BFG_REACH
         && fabs(Wrap(atan2(monster->at.y - me.y, monster->at.x - me.x) - bfg_angle))
            <= BFG_CONE)
        {
            cone[count++] = i;
        }
    }

    return count;
}

// The share of what the spray of the BFG ball pending would find that a
// player at `from`, its gun at `gun`, would keep in sight: where the ball
// bursts (BfgSees), and each of those in the cone now (BfgCone) still in it
// from there. 1 when none is pending.
static double BfgKept(k_vec2_t from, double gun, const int *cone, int count)
{
    int seen, k;

    if (!bfg_pending)
    {
        return 1.0;
    }

    seen = BfgSees(from, gun);

    for (k = 0; k < count; ++k)
    {
        const k_monster_t *monster = &monsters[cone[k]];

        seen += Distance(from, monster->at) <= BFG_REACH
             && fabs(Wrap(atan2(monster->at.y - from.y, monster->at.x - from.x) - bfg_angle))
                <= BFG_CONE
             && K_Sight_Aim(from.x, from.y, gun, monster->at.x, monster->at.y, monster->z,
                            monster->z + monster->height);
    }

    return (double) seen / (count + 1);
}

// The tic before a spray: what it will find, logged.
static void LogSpray(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double bottom, top;
    k_vec2_t at;
    int count = 0, i;

    BfgAnchor(&at, &bottom, &top);

    for (i = 0; i < num_monsters; ++i)
    {
        count += monsters[i].shootable && monsters[i].distance <= 1024.0
              && fabs(Wrap(atan2(monsters[i].at.y - me.y, monsters[i].at.x - me.x) - bfg_angle))
                 <= K_PI / 4.0;
    }

    K_Log(K_LOG_COMBAT, K_LOG_INFO, "BFG spray next tic - the burst %.0f units off, %s; %d "
          "monsters in its cone and sight", Distance(me, at),
          BfgSees(me, GunHeight(player->mo)) ? "in sight" : "out of its sight or cone", count);
}

// Whether the monster is fought from afar: a Cyberdemon or a spider
// mastermind the level needs dead (K_Combat_Needed) - the brain takes the
// player to a spot that sees it from out to 768 (k_brain.c: FIRE_RINGS),
// not up to it, and it is fought from there as from anywhere in sight
// within TARGET_REACH: no fight left for nearer (BATTLE_REACH), none left
// alone across a large room (LEAVE_REACH), fought as any though it may not
// come at the player (the user, E4M6: met at the door of its room 130 to
// 250 off, too near for rockets or cover; left alone for 10 s as one that
// cannot come, shot at on the way).
static boolean FoughtFar(int type)
{
    return (type == needed || (giant_left != NULL && type == giant_left_type))
        && (type == MT_CYBORG || type == MT_SPIDER);
}

// A tough monster with no bullets across a large room (LEAVE_REACH).
static boolean FarAndDodgeable(const k_monster_t *monster, const mobj_t *mo)
{
    return !monster->hitscan && monster->type != MT_VILE && monster->type != MT_PAIN
        && monster->health > LEAVE_HEALTH && !FoughtFar(monster->type)
        && monster->distance > (mo == target_mo ? LEAVE_KEEP : LEAVE_REACH);
}

// Whether the target closes in on the player: over the last CLOSING_TICS it
// came CLOSING_MOST nearer or more of itself, the player's own moves aside.
// One not watched that long yet (same: the target last tic too) counts as
// closing in.
static void Track(k_vec2_t me, const k_monster_t *monster, boolean same)
{
    if (!same)
    {
        tracked = 0;
    }

    if (tracked >= CLOSING_TICS)
    {
        k_vec2_t then = target_track[tracked % CLOSING_TICS];

        // Its own move, toward where the player is now.
        closing = ((monster->at.x - then.x) * (me.x - monster->at.x)
                 + (monster->at.y - then.y) * (me.y - monster->at.y))
                / SDL_max(monster->distance, 1.0) >= CLOSING_MOST;
    }
    else
    {
        closing = true;
    }

    target_track[tracked++ % CLOSING_TICS] = monster->at;
}

// Whether the monster could come at the player along the straight line
// between them: no wall, no line that blocks monsters, room for its height
// at every line, and for one that walks, no step up or drop over MAX_CLIMB
// (monsters do not step off ledges, P_TryMove). A door it can open counts
// as open (P_UseSpecialLine: monsters work manual doors, not secret ones);
// one that flies heeds no floors. In pieces of REACH_PIECE, for the lines
// near each. With blows: stopped short by a line that is no wall nor shut,
// so near the player that its blows reach it over the line (BLOW_RANGE),
// one that has blows comes at it after all.
static boolean WayClear(const k_monster_t *monster, const mobj_t *mo, k_vec2_t me,
                        boolean blows)
{
    const k_map_t *map = K_Map_Get();
    boolean flies = (mo->flags & MF_FLOAT) != 0;
    k_vec2_t a = monster->at;
    double dx = me.x - a.x, dy = me.y - a.y;
    double length = sqrt(dx * dx + dy * dy);
    int pieces = (int) (length / REACH_PIECE) + 1;
    double stop = 2.0;      // along the line, monster 0 to player 1: where it is stopped
    boolean wall = false;   // and whether by a wall, or a shut sector
    int found[128];
    int p, k, count;

    for (p = 0; p < pieces && stop > 1.0; ++p)
    {
        k_vec2_t p0 = { a.x + dx * p / pieces, a.y + dy * p / pieces };
        k_vec2_t p1 = { a.x + dx * (p + 1) / pieces, a.y + dy * (p + 1) / pieces };
        k_vec2_t min = { SDL_min(p0.x, p1.x), SDL_min(p0.y, p1.y) };
        k_vec2_t max = { SDL_max(p0.x, p1.x), SDL_max(p0.y, p1.y) };

        count = K_Graph_LinesNear(min, max, found, arrlen(found));

        for (k = 0; k < count; ++k)
        {
            const k_line_t *line = &map->lines[found[k]];
            double ex = line->v2.x - line->v1.x, ey = line->v2.y - line->v1.y;
            double s0 = ex * (p0.y - line->v1.y) - ey * (p0.x - line->v1.x);
            double s1 = ex * (p1.y - line->v1.y) - ey * (p1.x - line->v1.x);
            double t0 = (p1.x - p0.x) * (line->v1.y - p0.y) - (p1.y - p0.y) * (line->v1.x - p0.x);
            double t1 = (p1.x - p0.x) * (line->v2.y - p0.y) - (p1.y - p0.y) * (line->v2.x - p0.x);
            double from_floor, from_ceiling, to_floor, to_ceiling, at, opening;
            boolean front;

            // Not crossed by this piece.
            if (s0 * s1 >= 0.0 || t0 * t1 >= 0.0)
            {
                continue;
            }

            at = (p + s0 / (s0 - s1)) / pieces;

            if (line->back_sector < 0)
            {
                if (at < stop)
                {
                    stop = at;
                    wall = true;
                }

                continue;
            }

            if (line->special == 1 && !(line->flags & ML_SECRET))
            {
                continue;
            }

            // The front side is on the right of v1 to v2.
            front = s0 < 0.0;
            K_Map_SectorHeights(front ? line->front_sector : line->back_sector, &from_floor,
                                &from_ceiling);
            K_Map_SectorHeights(front ? line->back_sector : line->front_sector, &to_floor,
                                &to_ceiling);
            opening = SDL_min(from_ceiling, to_ceiling) - SDL_max(from_floor, to_floor);

            if (((line->flags & (ML_BLOCKING | ML_BLOCKMONSTERS)) || opening < monster->height
                 || (!flies && fabs(to_floor - from_floor) > MAX_CLIMB))
             && at < stop)
            {
                stop = at;
                wall = opening <= 0.0;
            }
        }
    }

    return stop > 1.0
        || (blows && !wall && mo->info->meleestate != S_NULL
            && (1.0 - stop) * length + monster->radius < BLOW_RANGE);
}

// Whether the monster (by its place in this tic's list) has hurt the player
// with its blow lately (STRUCK_TICS).
static boolean Struck(int index)
{
    int k;

    for (k = 0; k < MAX_STRUCK; ++k)
    {
        if (struck[k].mo == monster_mobjs[index] && leveltime < struck[k].until)
        {
            return true;
        }
    }

    return false;
}

// Whether the monster (by its place in this tic's list) could come at the
// player: within CLOSE_REACH, its blow having hurt the player lately
// (Struck), or the way clear, judged every REACH_TICS.
static boolean Reaches(int index)
{
    const k_monster_t *monster = &monsters[index];
    const mobj_t *mo = monster_mobjs[index];
    const mobj_t *player_mo = players[consoleplayer].mo;
    k_vec2_t me = { ToMap(player_mo->x), ToMap(player_mo->y) };
    int k, slot = 0;

    if (monster->distance < CLOSE_REACH || Struck(index))
    {
        return true;
    }

    for (k = 0; k < MAX_REACH_MEMO; ++k)
    {
        if (reach_memo[k].mo == mo)
        {
            if (reach_memo[k].tic <= leveltime && leveltime - reach_memo[k].tic < REACH_TICS)
            {
                return reach_memo[k].reaches;
            }

            slot = k;
            break;
        }

        if (reach_memo[k].tic < reach_memo[slot].tic)
        {
            slot = k;
        }
    }

    reach_memo[slot].mo = mo;
    reach_memo[slot].tic = leveltime;
    reach_memo[slot].reaches = WayClear(monster, mo, me, true);
    return reach_memo[slot].reaches;
}

// Whether the monster (by its place in this tic's list) could walk to some
// point of the way (WayClear, its blows aside) - the points, and every
// WALK_STEP between them; judged every REACH_TICS.
static boolean WalksTo(int index, const k_vec2_t *way, int num_way)
{
    const k_monster_t *monster = &monsters[index];
    const mobj_t *mo = monster_mobjs[index];
    int k, slot = 0, s, steps;
    boolean walks = false;

    for (k = 0; k < MAX_REACH_MEMO; ++k)
    {
        if (walk_memo[k].mo == mo)
        {
            if (walk_memo[k].tic <= leveltime && leveltime - walk_memo[k].tic < REACH_TICS)
            {
                return walk_memo[k].reaches;
            }

            slot = k;
            break;
        }

        if (walk_memo[k].tic < walk_memo[slot].tic)
        {
            slot = k;
        }
    }

    for (k = 0; k < num_way && !walks; ++k)
    {
        steps = k + 1 < num_way ? (int) (Distance(way[k], way[k + 1]) / WALK_STEP) + 1 : 1;

        for (s = 0; s < steps && !walks; ++s)
        {
            k_vec2_t at = way[k];

            if (s > 0)
            {
                at.x += (way[k + 1].x - way[k].x) * s / steps;
                at.y += (way[k + 1].y - way[k].y) * s / steps;
            }

            walks = WayClear(monster, mo, at, false);
        }
    }

    walk_memo[slot].mo = mo;
    walk_memo[slot].tic = leveltime;
    walk_memo[slot].reaches = walks;
    return walks;
}

// Monsters that only bite, or charge: no threat from behind bars.
static boolean BitesOnly(int type)
{
    return type == MT_SERGEANT || type == MT_SHADOWS || type == MT_SKULL;
}

static double InHand(const player_t *player, const k_monster_t *monster);

// Each tic: the monsters in an area the route goes into, from the player's
// route cell on, within ON_WAY_REACH along it (leg i runs from point i in
// route cell leg_cells[i]) - but one that could walk to no point of the way
// there, the player's own neither (WalksTo), whose killing would take more
// than ON_WAY_FIREPOWER of the firepower in hand: it is run past.
static void UpdateOnWay(k_vec2_t me)
{
    const player_t *player = &players[consoleplayer];
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    int areas[MAX_WAY_AREAS];
    k_vec2_t way[MAX_WAY_POINTS];
    int num_areas = 0, num_way = 1, crossed, last, area, i, k, r;
    double along = 0.0;
    k_vec2_t from = me;

    way[0] = me;

    if (on_way_capacity < num_monsters)
    {
        on_way_capacity = monster_capacity;
        on_way = realloc(on_way, on_way_capacity * sizeof(*on_way));
        run_past = realloc(run_past, on_way_capacity * sizeof(*run_past));
    }

    on_way_count = num_monsters;

    for (i = 0; i < num_monsters; ++i)
    {
        on_way[i] = false;
        run_past[i] = false;
    }

    if (path == NULL || nav->state != K_NAV_DRIVING || path->num_cells <= 0)
    {
        return;
    }

    crossed = SDL_max(nav->route_cell, 0);

    for (i = SDL_max(nav->target, 1); i < path->num_points; ++i)
    {
        along += Distance(from, path->points[i]);
        from = path->points[i];
        last = i < path->num_points - 1 ? path->leg_cells[i] : path->num_cells - 1;

        if (num_way < MAX_WAY_POINTS)
        {
            way[num_way++] = from;
        }

        // The player's own route cell, however far the point.
        if (along > ON_WAY_REACH)
        {
            last = crossed;
        }

        for (k = crossed; k <= last && k < path->num_cells; ++k)
        {
            area = K_Area_Of(path->cells[k]);

            for (r = 0; r < num_areas && areas[r] != area; ++r)
            {
            }

            if (area >= 0 && r == num_areas && num_areas < MAX_WAY_AREAS)
            {
                areas[num_areas++] = area;
            }
        }

        crossed = SDL_max(crossed, last + 1);

        if (along > ON_WAY_REACH)
        {
            break;
        }
    }

    for (i = 0; i < num_monsters && num_areas > 0; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double in_hand;

        area = K_Area_Of(K_Map_CellAt(monster->at.x, monster->at.y));

        for (r = 0; r < num_areas && areas[r] != area; ++r)
        {
        }

        on_way[i] = area >= 0 && r < num_areas;

        if (!on_way[i] || player->mo == NULL)
        {
            continue;
        }

        in_hand = InHand(player, monster);

        if (in_hand <= 0.0 || monster->health > in_hand * ON_WAY_FIREPOWER)
        {
            on_way[i] = WalksTo(i, way, num_way);
            run_past[i] = !on_way[i];
        }
    }
}

// Whether the monster (by its place in this tic's list) is run past
// (UpdateOnWay).
static boolean RunPast(int index)
{
    return index < on_way_count && run_past[index];
}

// Whether the monster (by its place in this tic's list) stands where the
// route goes on to (UpdateOnWay).
static boolean OnWay(int index)
{
    return index < on_way_count && on_way[index];
}

// Whether those that cannot come at the player are fought as any: comfy,
// health OK and the weapon in hand's ammo plentiful (COMFY_AMMO, until
// under UNCOMFY_AMMO).
static void UpdateComfy(const player_t *player)
{
    ammotype_t ammo = weaponinfo[player->readyweapon].ammo;
    double share = ammo == am_noammo || player->maxammo[ammo] <= 0
                 ? 0.0 : (double) player->ammo[ammo] / player->maxammo[ammo];

    if (K_Condition_Get()->health != K_NEED_OK || share < UNCOMFY_AMMO)
    {
        comfy = false;
    }
    else if (share >= COMFY_AMMO)
    {
        comfy = true;
    }
}

// What killing the monster (by its place in this tic's list) would take of
// the firepower in hand (InHand): 0.5 for half; FIREPOWER_ALL if nothing
// held kills it in time.
static double FirepowerShare(int index)
{
    double in_hand = InHand(&players[consoleplayer], &monsters[index]);

    return in_hand > 0.0 ? SDL_min(monsters[index].health / in_hand, FIREPOWER_ALL)
                         : FIREPOWER_ALL;
}

// Whether the monster is fought from a hold's spot (HOLD_FIREPOWER), or
// from short of a ledge (LEDGE_*): in sight, awake, killed with no more
// than that share of the firepower.
static boolean HeldAt(int index)
{
    return (holding || ledge_holding) && monsters[index].visible && monsters[index].awake
        && !monsters[index].infighting && FirepowerShare(index) <= HOLD_FIREPOWER;
}

// Whether the target must be fought as any: a gunman, or one that can come
// at the player, or comfy, or one fought from afar (FoughtFar), or one where
// the route goes on to (OnWay), or one in sight of a hold's spot (HeldAt).
// One run past (RunPast) only once its blow has hurt the player (Struck):
// its blows reach over its lines, but the player walking on is gone before
// they land (a baron's, an imp's, a demon's wound up for 16 tics). And a
// Commander Keen the level needs dead (MAP32): it hangs there, never awake.
static boolean FoughtAsAny(int index)
{
    return monsters[index].hitscan || (monsters[index].type == MT_KEEN && needed == MT_KEEN) || comfy
        || FoughtFar(monsters[index].type) || OnWay(index)
        || (RunPast(index) ? Struck(index) : Reaches(index)) || HeldAt(index);
}

// Whether a monster (by its place in this tic's list) is left alone as a
// target: given up on for now (Ignore), unless within CLOSE_REACH - in
// reach of its blows, or in the way - or given up on as one that could not
// come at the player, that now can (E1M6: an imp left so up the stairs came
// down and clawed the bot from 83 health to 12, unshot, for the 10 s).
static boolean IgnoredTarget(int index)
{
    int i;

    // One of the two giants to set on each other (GIANT_*).
    if (monster_mobjs[index] == giants_mo[0] || monster_mobjs[index] == giants_mo[1])
    {
        return true;
    }

    if (monsters[index].distance < CLOSE_REACH)
    {
        return false;
    }

    for (i = 0; i < MAX_IGNORED; ++i)
    {
        if (ignored[i].mo == monster_mobjs[index] && leveltime < ignored[i].until)
        {
            return !ignored[i].unreachable || !FoughtAsAny(index);
        }
    }

    return false;
}

// The health a kind of monster is spawned with: its tier (WEAK_HEALTH,
// TOUGH_HEALTH).
static int SpawnHealth(int type)
{
    return type >= 0 && type < NUMMOBJTYPES ? mobjinfo[type].spawnhealth : 0;
}

// Whether the weapon fires the rockets or cells kept for the tough monsters
// (RESERVE_SHARE).
static boolean Reserved(const weapon_t *weapon)
{
    ammotype_t ammo = weaponinfo[weapon->weapon].ammo;

    return ammo == am_misl || ammo == am_cell;
}

// The damage a round of the gun does to the monster, from as far as a fight
// keeps it off: a projectile's FLIES_HIT of all of it, a bullet's or a
// pellet's as the spread and range allow (HOPELESS_SHARE); a rocket's but
// the blast against a Cyberdemon or a spider mastermind (ROCKET_DIRECT).
static double RoundDamage(const weapon_t *weapon, const k_monster_t *monster)
{
    double distance = SDL_max(Kind(monster->type)->keep, KEEP_AWAY);
    double damage = weapon->weapon == wp_missile
                 && (monster->type == MT_CYBORG || monster->type == MT_SPIDER)
                    ? ROCKET_DIRECT : weapon->damage;

    return damage * (weapon->flies ? FLIES_HIT : HitShare(weapon, distance, monster->radius))
         / weapon->shot;
}

// Whether the kind is one of the map's bosses (K_Specials_Bosses): what ammo
// is kept for (BOSS_MARGIN), never kept from.
static boolean MapBoss(int type)
{
    k_boss_t bosses[4];
    int count = K_Specials_Bosses(bosses, arrlen(bosses));
    int i;

    for (i = 0; i < count; ++i)
    {
        if (bosses[i].type == type)
        {
            return true;
        }
    }

    return false;
}

// Whether ammo is kept from the monster for the level's boss (BOSS_MARGIN).
static boolean ForBoss(const k_monster_t *monster)
{
    return boss_spare < 1.0 && monster->type != needed && !MapBoss(monster->type);
}

// Whether the gun, firing on, would kill the monster within HOPELESS_TICS,
// the ammo aside.
static boolean InTime(const weapon_t *weapon, const k_monster_t *monster)
{
    return weapon->reach <= 0.0
        && monster->health * weapon->tics
           <= HOPELESS_TICS * RoundDamage(weapon, monster) * weapon->shot;
}

// What the guns held that would kill the monster in time could do to it
// with the rounds there are: of each ammo type, by the best of them; but
// the share kept for the level's boss (ForBoss).
static double InHand(const player_t *player, const k_monster_t *monster)
{
    double best[NUMAMMO] = { 0.0 }, can = 0.0;
    int i, a;

    for (i = 0; i < arrlen(weapons); ++i)
    {
        const weapon_t *weapon = &weapons[i];
        ammotype_t ammo = weaponinfo[weapon->weapon].ammo;

        if (ammo != am_noammo && player->weaponowned[weapon->weapon]
         && Selectable(player, weapon) && InTime(weapon, monster))
        {
            best[ammo] = SDL_max(best[ammo], RoundDamage(weapon, monster));
        }
    }

    for (a = 0; a < NUMAMMO; ++a)
    {
        can += player->ammo[a] * best[a];
    }

    return ForBoss(monster) ? can * boss_spare : can;
}

// Whether the guns held fall short of a monster of its kind: what is in
// hand would not take HOPELESS_SHARE of the health it is spawned with - not
// of what it has left, which the chainsaw wears down while the ammo stays.
static boolean Outgunned(const player_t *player, const k_monster_t *monster)
{
    return InHand(player, monster) < SpawnHealth(monster->type) * HOPELESS_SHARE;
}

// Whether the chainsaw is the weapon for the monster wherever it is: a
// cacodemon or a pain elemental, which it keeps in pain, the player holding
// it and the guns held falling short (Outgunned).
static boolean Sawn(const player_t *player, const k_monster_t *monster)
{
    return (monster->type == MT_HEAD || monster->type == MT_PAIN)
        && player->weaponowned[wp_chainsaw] && Outgunned(player, monster);
}

// Whether the monster was logged as hopeless, and has been since.
static boolean WasHopeless(const mobj_t *mo)
{
    int k;

    for (k = 0; k < MAX_HOPELESS; ++k)
    {
        if (hopeless_logged[k] == mo)
        {
            return true;
        }
    }

    return false;
}

// Whether the monster (by its place in this tic's list) is hopeless: not
// weak, and what is in hand would not take HOPELESS_SHARE of its health -
// unless it is sawn. Never while invulnerable for CHASE_LEFT more.
static boolean Hopeless(const player_t *player, int index)
{
    const k_monster_t *monster = &monsters[index];
    double share = (battle && monster_mobjs[index] == target_mo)
                || (monster->type == needed && !WasHopeless(monster_mobjs[index]))
                   ? HOPELESS_KEEP : HOPELESS_SHARE;

    return SpawnHealth(monster->type) > WEAK_HEALTH && Kind(monster->type)->cost > 0.0
        && player->powers[pw_invulnerability] < CHASE_LEFT
        && InHand(player, monster) < monster->health * share && !Sawn(player, monster);
}

// Whether a monster of the kind is chased (CHASE_LEFT): a boss, the player
// invulnerable for long enough.
static boolean Chased(const player_t *player, int type)
{
    return player->powers[pw_invulnerability] >= CHASE_LEFT && Kind(type)->cost >= HARD_ONE;
}

// Whether an item that would beat a hopeless monster met lies in reach, worth
// the detour (k_items.h: beats).
static boolean Fetchable(void)
{
    int i;

    for (i = 0; i < K_Items_Count(); ++i)
    {
        const k_item_t *item = K_Items_Get(i);

        if (item->present && item->beats && item->reachable && item->reach > 0.0)
        {
            return true;
        }
    }

    return false;
}

// Whether the monster (by its place in this tic's list) is left alone as
// hopeless: no target, kept off - but for the kind the level needs dead
// while nothing that would beat it is left to fetch (fight_needed).
static boolean LeftAlone(int index)
{
    return hopeless[index] && !(fight_needed && monsters[index].type == needed);
}

// Whether the monster (by its place in this tic's list) stands where the
// brain goes to land, to telefrag it (TELEFRAG_SLACK).
static boolean Spared(int index)
{
    double block = monsters[index].radius + PLAYER_RADIUS + TELEFRAG_SLACK;

    return telefrag_on && fabs(monsters[index].at.x - telefrag_at.x) < block
        && fabs(monsters[index].at.y - telefrag_at.y) < block;
}

// Whether the monster (by its place in this tic's list) is shut in under
// the crusher the brain sets going or waits for (K_Combat_Crushing), out of
// reach of its blows (CLOSE_REACH): the crusher kills it - no target, not
// kept off (the route to the crusher's line does not wait for it), not
// walked warily past.
static boolean Crushed(int index)
{
    return crushing_line >= 0 && crushed_line == crushing_line && crush_kills[index]
        && monsters[index].distance >= CLOSE_REACH;
}

// Each tic, the list made anew: which monsters the crusher kills.
static void UpdateCrushed(void)
{
    int i;

    crushed_line = crushing_line;

    if (crushing_line < 0)
    {
        return;
    }

    if (crush_kills_capacity < num_monsters)
    {
        crush_kills_capacity = monster_capacity;
        crush_kills = realloc(crush_kills, crush_kills_capacity * sizeof(*crush_kills));
    }

    for (i = 0; i < num_monsters; ++i)
    {
        crush_kills[i] = K_Specials_Crushes(crushing_line, monster_mobjs[i]) != 0;
    }
}

// Each tic: the monsters fighting another, logged as each is left alone, in
// sight within TARGET_REACH (MAX_INFIGHT).
static void UpdateInfighting(void)
{
    int i, k;

    for (k = 0; k < MAX_INFIGHT; ++k)
    {
        i = IndexOf(infight_logged[k]);

        if (infight_logged[k] != NULL && (i < 0 || !monsters[i].infighting))
        {
            infight_logged[k] = NULL;
        }
    }

    for (i = 0; i < num_monsters; ++i)
    {
        if (!monsters[i].infighting || !monsters[i].visible
         || monsters[i].distance > TARGET_REACH)
        {
            continue;
        }

        for (k = 0; k < MAX_INFIGHT && infight_logged[k] != monster_mobjs[i]; ++k)
        {
        }

        if (k < MAX_INFIGHT)
        {
            continue;
        }

        for (k = 0; k < MAX_INFIGHT && infight_logged[k] != NULL; ++k)
        {
        }

        if (k < MAX_INFIGHT)
        {
            infight_logged[k] = monster_mobjs[i];
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "leaving the %s alone, %.0f units off - it fights "
                  "the %s", monsters[i].name, monsters[i].distance,
                  Kind(monster_mobjs[i]->target->type)->name);
        }
    }
}

// Whether the rockets and cells kept are for the monsters between the tiers
// too (BESET_COST).
static boolean Beset(void)
{
    return leveltime - beset_seen <= BESET_LINGER;
}

// Whether the rockets and cells kept for the levels ahead are for the fight
// at hand (CARRY_CROWD).
static boolean UnderPressure(void)
{
    return Beset() || leveltime - crowd_seen <= BESET_LINGER
        || K_Condition_Get()->health == K_NEED_CRITICAL;
}

// The rounds of the ammo kept for the levels ahead (CARRY_ROCKETS,
// CARRY_CELLS); 0 for the others.
static int CarryOf(int ammo)
{
    return ammo == am_misl ? CARRY_ROCKETS : ammo == am_cell ? CARRY_CELLS : 0;
}

// What of the rockets and cells is kept (by ammo type: reserve, carry), but
// what is in `but` (NULL for nothing): "rockets", "cells", "rockets and
// cells"; NULL for none.
static const char *KeptNames(const boolean *kept, const boolean *but)
{
    boolean rockets = kept[am_misl] && (but == NULL || !but[am_misl]);
    boolean cells = kept[am_cell] && (but == NULL || !but[am_cell]);

    return rockets && cells ? "rockets and cells" : rockets ? "rockets" : cells ? "cells" : NULL;
}

// Each tic: whether a hard fight is on (HARD_ONE, HARD_CROWD), whether the
// player is beset (BESET_COST) or pressed (CARRY_CROWD) - logged as it
// begins with rockets and cells kept - and whether it is invulnerable enough
// to fight far monsters (INVULN_BOLD).
static void UpdateHard(const player_t *player)
{
    double crowd = 0.0, beset = 0.0, pressing = 0.0;
    boolean one = false, was = Beset(), was_pressed = UnderPressure();
    const char *kept = KeptNames(reserve, NULL), *carried = KeptNames(carry, reserve);
    int i;

    bold = player->powers[pw_invulnerability] >= INVULN_BOLD;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        // Invulnerable, a boss fighting another is still to be reckoned with
        // once that wears off: chased, and the next sphere worth a run.
        if (monster->awake && monster->visible && monster->infighting
         && player->powers[pw_invulnerability] > 0 && monster->distance <= HARD_REACH
         && Kind(monster->type)->cost >= HARD_ONE)
        {
            boss_seen = leveltime;
            boss_type = monster->type;
        }

        if (monster->awake && monster->visible && !monster->infighting
         && monster->distance <= HARD_REACH)
        {
            crowd += Kind(monster->type)->cost;
            one |= Kind(monster->type)->cost >= HARD_ONE || hopeless[i];

            if (Kind(monster->type)->cost >= HARD_ONE)
            {
                boss_seen = leveltime;
                boss_type = monster->type;
            }
            beset += monster->distance <= BESET_REACH && SpawnHealth(monster->type) > WEAK_HEALTH
                  && SpawnHealth(monster->type) < TOUGH_HEALTH ? Kind(monster->type)->cost : 0.0;
            pressing += monster->distance <= BESET_REACH
                     && SpawnHealth(monster->type) < TOUGH_HEALTH ? Kind(monster->type)->cost : 0.0;
        }
    }

    if (one || crowd >= HARD_CROWD)
    {
        hard_seen = leveltime;
    }

    if (beset >= BESET_COST)
    {
        beset_seen = leveltime;
    }

    if (pressing >= CARRY_CROWD)
    {
        crowd_seen = leveltime;
    }

    if (!was && Beset() && kept != NULL)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s for this fight - %.0f health's worth of monsters "
              "between the tiers on the player", kept, beset);
    }

    if (!was_pressed && UnderPressure() && carried != NULL)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s kept for the levels ahead for this fight - %s",
              carried, Beset() || pressing >= CARRY_CROWD
                       ? "monsters crowding on the player" : "health CRITICAL");
    }
}

// Each tic: the share of the ammo not kept for the level's boss
// (BOSS_MARGIN); logged as none comes to be left to spare, and some again.
static void UpdateBossShare(const player_t *player)
{
    double need = 0.0, can;
    int boss = -1, i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].type == needed)
        {
            need += monsters[i].health * BOSS_MARGIN;
            boss = i;
        }
    }

    if (boss < 0)
    {
        boss_spare = 1.0;
        boss_short = false;
        return;
    }

    can = InHand(player, &monsters[boss]);
    boss_spare = can > need ? 1.0 - need / can : 0.0;

    if ((boss_spare <= 0.0) != boss_short)
    {
        boss_short = boss_spare <= 0.0;
        K_Log(K_LOG_COMBAT, K_LOG_INFO, boss_short
              ? "ammo kept for the %s - %.0f of its damage in hand, %.0f of its health; no "
                "other monster but the weak fought"
              : "ammo to spare beyond the %s's - %.0f of its damage in hand, %.0f of its health",
              monsters[boss].name, can, need / BOSS_MARGIN);
    }
}

// Each tic: which monsters are hopeless; logged as each becomes so, awake in
// sight, and again once it can be fought. Those logged, met awake, are what
// the player is outgunned by while they stay awake (beats).
static void UpdateHopeless(const player_t *player)
{
    int i, k, w;

    UpdateBossShare(player);

    if (hopeless_capacity < num_monsters)
    {
        hopeless_capacity = monster_capacity;
        hopeless = realloc(hopeless, hopeless_capacity * sizeof(*hopeless));
    }

    for (i = 0; i < num_monsters; ++i)
    {
        hopeless[i] = Hopeless(player, i);
    }

    // The kind the level needs dead, met as hopeless (logged by last tic, the
    // items judged since), with nothing to fetch that would beat it.
    for (k = 0, i = -1; k < MAX_HOPELESS && i < 0; ++k)
    {
        i = IndexOf(hopeless_logged[k]);
        i = i >= 0 && hopeless[i] && monsters[i].type == needed ? i : -1;
    }

    if (i >= 0 && !Fetchable())
    {
        if (!fight_needed)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s must die for the level to go on, and nothing "
                  "that would beat it is left to fetch - fought with what the player holds",
                  monsters[i].name);
        }

        fight_needed = true;
    }
    else
    {
        fight_needed = false;
    }

    for (k = 0; k < MAX_HOPELESS; ++k)
    {
        i = IndexOf(hopeless_logged[k]);

        if (hopeless_logged[k] != NULL && (i < 0 || !hopeless[i]))
        {
            if (i >= 0)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s can be fought now - %.0f of its %d "
                      "health in hand", monsters[i].name, InHand(player, &monsters[i]),
                      monsters[i].health);
            }

            hopeless_logged[k] = NULL;
        }
    }

    for (i = 0; i < num_monsters; ++i)
    {
        if (!hopeless[i] || !monsters[i].awake || !monsters[i].visible)
        {
            continue;
        }

        for (k = 0; k < MAX_HOPELESS && hopeless_logged[k] != monster_mobjs[i]; ++k)
        {
        }

        if (k < MAX_HOPELESS)
        {
            continue;
        }

        for (k = 0; k < MAX_HOPELESS && hopeless_logged[k] != NULL; ++k)
        {
        }

        if (k < MAX_HOPELESS)
        {
            hopeless_logged[k] = monster_mobjs[i];
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s, %.0f units off, is beyond what the player "
                  "holds%s - %.0f of its %d health in hand; not fought, kept off",
                  monsters[i].name, monsters[i].distance,
                  ForBoss(&monsters[i]) ? " but for the boss" : "",
                  InHand(player, &monsters[i]), monsters[i].health);
        }
    }

    memset(beats, 0, sizeof(beats));

    // Not one passed for the boss's sake (ForBoss): nothing is fetched to
    // fight it.
    for (k = 0; k < MAX_HOPELESS; ++k)
    {
        i = IndexOf(hopeless_logged[k]);

        for (w = 0; i >= 0 && monsters[i].awake && !ForBoss(&monsters[i]) && w < arrlen(weapons);
             ++w)
        {
            beats[weapons[w].weapon] |= InTime(&weapons[w], &monsters[i]);
        }
    }
}

// Each tic: whether rockets, and cells, are kept for the tough monsters left
// (RESERVE_SHARE), and for the levels ahead (CARRY_ROCKETS, CARRY_CELLS);
// logged as it changes.
static void UpdateReserve(const player_t *player)
{
    double best[NUMAMMO] = { 0.0 }, need = 0.0;
    int i, a;

    for (i = 0; i < num_monsters; ++i)
    {
        if (SpawnHealth(monsters[i].type) >= TOUGH_HEALTH)
        {
            need += monsters[i].health;
        }
    }

    for (i = 0; i < arrlen(weapons); ++i)
    {
        if (Reserved(&weapons[i]) && player->weaponowned[weapons[i].weapon])
        {
            ammotype_t ammo = weaponinfo[weapons[i].weapon].ammo;

            best[ammo] = SDL_max(best[ammo],
                                 weapons[i].damage * FLIES_HIT / SDL_max(weapons[i].shot, 1));
        }
    }

    for (a = 0; a < NUMAMMO; ++a)
    {
        const char *name = a == am_misl ? "rockets" : "cells";
        int keep = CarryOf(a);
        int count = player->ammo[a];
        double can = count * best[a];
        boolean held, carried;

        if (a != am_misl && a != am_cell)
        {
            continue;
        }

        held = need > 0.0 && can > 0.0
            && can <= SDL_min(need, player->maxammo[a] * best[a] * RESERVE_SHARE);
        carried = K_Condition_ArsenalGoesOn() && can > 0.0 && count <= keep;
        reserve_rounds[a] = need > 0.0 && best[a] > 0.0
                          ? (int) (SDL_min(need, player->maxammo[a] * best[a] * RESERVE_SHARE)
                                   / best[a])
                          : 0;

        if (held && !reserve[a])
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s kept for the tough monsters left - %d in hand, "
                  "%.0f of their damage, %.0f of their health", name, count, can, need);
        }
        else if (!held && reserve[a] && can > 0.0)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s %s - %d in hand, %.0f of their damage, %.0f of "
                  "the tough monsters' health", name,
                  carried ? "kept for the levels ahead only" : "for anything again", count, can,
                  need);
        }

        if (carried && !carry[a] && (held || !reserve[a]))
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s kept for the levels ahead - %d in hand, up to %d",
                  name, count, keep);
        }
        else if (!carried && carry[a] && can > 0.0 && !held)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s for %s again - %d in hand, more than the %d kept "
                  "for the levels ahead", name,
                  K_Condition_ArsenalGoesOn() ? "all but the weak monsters" : "anything", count,
                  keep);
        }

        reserve[a] = held;
        carry[a] = carried;
    }
}

// Whether the monster (by its place in this tic's list) is the one fighting
// another in the player's way, waited for still (BLOCK_WAIT); or waited for
// long enough, to be fought.
static boolean BlockerWaited(int index, boolean done)
{
    return monster_mobjs[index] == blocker_mo
        && (leveltime - blocker_since >= BLOCK_WAIT) == done;
}

// The hopeless monster to keep off (AVOID_PAST): awake, in sight - or the
// one kept off, seen within AVOID_LINGER - nearer than its kind's distance;
// or the one fighting another in the player's way, waited for (BLOCK_WAIT);
// the nearest; not the one passed, unless within CLOSE_REACH, nor one ammo
// is kept from for the level's boss (ForBoss: passed from the first, the
// user - "easy to avoid"; E3M8, kept off as any, the cacodemons and the
// baron were hidden from round corners up to 800 units off, the spider
// mastermind shooting the bot all the way), nor one about to be
// telefragged (Spared), nor one a crusher set going for kills (Crushed:
// MUJDOOM MAP03, the Cyberdemon in its pen kept off 187 units short of the
// line that crushes it, in the open, and the bot shot dead). One that
// cannot come at the player too: from where it stands it shoots (E3M8: the
// spider mastermind, 212 off, shot the bot dead as it picked up a rocket;
// E3M9: a switch worked in the cyberdemon's sight). -1 if none.
static int Avoided(void)
{
    int best = -1, i;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        boolean kept = battle && monster_mobjs[i] == avoid_mo;
        double keep = SDL_max(Kind(monster->type)->keep, KEEP_AWAY) + (kept ? AVOID_PAST : 0.0);

        if ((LeftAlone(i) || BlockerWaited(i, false)) && !Spared(i) && !Crushed(i)
         && monster->awake
         && monster->distance < keep
         && (monster->visible || (kept && leveltime - avoid_seen < AVOID_LINGER))
         && !(((monster_mobjs[i] == passed_mo && leveltime < passed_until)
               || ForBoss(monster))
              && monster->distance >= CLOSE_REACH)
         && (best < 0 || monster->distance < monsters[best].distance))
        {
            best = i;
        }
    }

    return best;
}

// Each tic: the hopeless monster kept off (Avoided), and for how long in
// all while fighting; after AVOID_MOST, passed.
static void UpdateAvoid(void)
{
    avoid = giants_spotted ? -1 : Avoided();

    if (avoid < 0 || !battle)
    {
        return;
    }

    if (monster_mobjs[avoid] != avoid_mo)
    {
        avoid_mo = monster_mobjs[avoid];
        avoid_tics = 0;
        avoid_seen = leveltime;
    }

    if (monsters[avoid].visible)
    {
        avoid_seen = leveltime;
    }

    if (++avoid_tics >= AVOID_MOST)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "passing the %s, %.0f units off - kept off %d s in all; "
              "the route goes on", monsters[avoid].name, monsters[avoid].distance,
              AVOID_MOST / TICRATE);
        passed_mo = avoid_mo;
        passed_until = leveltime + AVOID_SKIP;
        avoid_mo = NULL;
        avoid_tics = 0;
        avoid = Avoided();
    }
}

// Whether the monster (by its place in this tic's list) stands on the
// route's next `ahead` from the player, its box in the player's way.
static boolean OnRouteAhead(int index, k_vec2_t me, double ahead)
{
    const k_monster_t *monster = &monsters[index];
    const k_path_t *path = K_Nav_GetPath();
    const k_navstatus_t *nav = K_Nav_GetStatus();
    double reach = monster->radius + PLAYER_RADIUS, left = ahead;
    k_vec2_t a = me;
    int k;

    if (path == NULL || nav->state != K_NAV_DRIVING)
    {
        return false;
    }

    for (k = SDL_max(nav->target, 1); k < path->num_points && left > 0.0; ++k)
    {
        k_vec2_t b = path->points[k], nearest;
        double dx = b.x - a.x, dy = b.y - a.y;
        double length2 = dx * dx + dy * dy;
        double t = length2 > 1e-9 ? ((monster->at.x - a.x) * dx + (monster->at.y - a.y) * dy)
                                    / length2 : 0.0;

        t = SDL_max(0.0, SDL_min(1.0, t));
        nearest.x = a.x + dx * t;
        nearest.y = a.y + dy * t;

        if (Distance(monster->at, nearest) < reach)
        {
            return true;
        }

        left -= sqrt(length2);
        a = b;
    }

    return false;
}

// Each tic: the monster fighting another in the player's way (BLOCK_WAIT) -
// kept while it fights on, on the route within BLOCK_AHEAD; a new one met
// within CLOSE_REACH, on the route's next WAY_AHEAD - logged as it is met,
// and as its wait is over.
static void UpdateBlocker(k_vec2_t me)
{
    int found = -1, i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (!monsters[i].infighting)
        {
            continue;
        }

        if (monster_mobjs[i] == blocker_mo && OnRouteAhead(i, me, BLOCK_AHEAD))
        {
            found = i;
            break;
        }

        if (found < 0 && monster_mobjs[i] != blocker_mo && monsters[i].distance < CLOSE_REACH
         && OnRouteAhead(i, me, WAY_AHEAD))
        {
            found = i;
        }
    }

    if (found < 0)
    {
        blocker_mo = NULL;
        return;
    }

    if (monster_mobjs[found] != blocker_mo)
    {
        blocker_mo = monster_mobjs[found];
        blocker_since = leveltime;
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s, %.0f units off, fights the %s in the way - kept "
              "off up to %d s, to let it move", monsters[found].name, monsters[found].distance,
              Kind(blocker_mo->target->type)->name, BLOCK_WAIT / TICRATE);
    }
    else if (leveltime - blocker_since == BLOCK_WAIT)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s, %.0f units off, still in the way after %d s - %s",
              monsters[found].name, monsters[found].distance, BLOCK_WAIT / TICRATE,
              LeftAlone(found) ? "beyond what the player holds, kept off still"
                               : "fought, its fight broken off");
    }
}

static void ChooseTarget(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double facing = player->mo->angle * (2.0 * K_PI / 4294967296.0);
    double best_score = 0.0;
    boolean same, pain_near = false;
    int best = -1;
    int i;

    for (i = 0; i < num_monsters && !pain_near; ++i)
    {
        pain_near = monsters[i].type == MT_PAIN && monsters[i].shootable
                 && monsters[i].distance <= TARGET_REACH && !IgnoredTarget(i)
                 && !monsters[i].infighting;
    }

    // The way the aim goes: to the target, not the facing still turning to
    // it (TARGET_STICK).
    for (i = 0; i < num_monsters; ++i)
    {
        if (monster_mobjs[i] == target_mo)
        {
            facing = atan2(monsters[i].at.y - me.y, monsters[i].at.x - me.x);
        }
    }

    // Not one fighting another - but a boss chased (CHASE_LEFT), there is no
    // time to wait for who wins - nor one about to be telefragged.
    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double score, turn;

        if (!monster->shootable || monster->distance > TARGET_REACH
         || (!monster->awake && monster->distance > ASLEEP_REACH)
         || (!bold && FarAndDodgeable(monster, monster_mobjs[i])) || IgnoredTarget(i)
         || LeftAlone(i) || Spared(i)
         || (monster->infighting && !Chased(player, monster->type) && !BlockerWaited(i, true))
         || Crushed(i) || (minefield && !monster->awake))
        {
            continue;
        }

        // One that cannot come at the player: never asleep, nor one that
        // only bites, and less than one that can.
        if (!FoughtAsAny(i) && (!monster->awake || BitesOnly(monster->type)))
        {
            continue;
        }

        score = Kind(monster->type)->threat * (monster->awake ? 2.0 : 1.0)
              * (monster->attacking ? 1.5 : 1.0) * (1.0 + 384.0 / (monster->distance + 64.0));

        if (!FoughtAsAny(i))
        {
            score *= OUT_SHARE;
        }

        // Turning far round to it takes time.
        turn = Wrap(atan2(monster->at.y - me.y, monster->at.x - me.x) - facing);
        score *= 1.25 + 0.25 * cos(turn);

        // Finish what was started.
        if (monster_mobjs[i] == target_mo)
        {
            score *= TARGET_STICK;
        }

        score *= 1.0 + WOUNDED * (1.0 - (double) monster->health
                                        / SDL_max(monster_mobjs[i]->info->spawnhealth, 1));
        score *= 1.0 + SDL_min(K_Items_DropWorth(monster->type), DROP_MOST) / DROP_WORTH;

        if (monster->distance < CLOSE_REACH)
        {
            score *= CLOSE_FIRST;
        }

        if (monster->type == MT_SKULL && pain_near)
        {
            score *= SOUL_SHARE;
        }

        if (Chased(player, monster->type))
        {
            score *= CHASE_FIRST;
        }

        if (score > best_score)
        {
            best_score = score;
            best = i;
        }
    }

    // A volley on: the one its next rocket goes at (UpdateVolley), far and
    // dodgeable or not.
    if (volley && IndexOf(volley_aim) >= 0)
    {
        best = IndexOf(volley_aim);
    }

    same = best >= 0 && monster_mobjs[best] == target_mo;

    if (same)
    {
        k_vec2_t moved = { monsters[best].at.x - target_last.x,
                           monsters[best].at.y - target_last.y };

        if (fabs(moved.x) < TARGET_JUMP && fabs(moved.y) < TARGET_JUMP)
        {
            target_velocity.x = (target_velocity.x + moved.x) * 0.5;
            target_velocity.y = (target_velocity.y + moved.y) * 0.5;
        }
        else
        {
            target_velocity.x = target_velocity.y = 0.0;
        }

        if (monsters[best].health < target_health)
        {
            progress_tic = leveltime;
            misses = 0;
        }

        ++sighted;
    }
    else if (best >= 0)
    {
        if (monster_mobjs[best] != lost_mo || leveltime - lost_tic > REGAIN_TICS)
        {
            boolean only = !Reaches(best) && !monsters[best].hitscan && !comfy
                        && !FoughtFar(monsters[best].type);
            char why[96] = "";

            if (!FoughtAsAny(best) && RunPast(best))
            {
                M_snprintf(why, sizeof(why), ", cannot come at the player nor the way on - run "
                           "past (firepower %.0f%%)", FirepowerShare(best) * 100.0);
            }
            else if (!FoughtAsAny(best))
            {
                M_StringCopy(why, ", cannot come at the player", sizeof(why));
            }
            else if (only)
            {
                M_snprintf(why, sizeof(why), ", cannot come at the player, but %s (firepower %.0f%%)",
                           OnWay(best) ? "stands where the way goes on" : "in sight of the hold",
                           FirepowerShare(best) * 100.0);
            }

            K_Log(K_LOG_COMBAT, K_LOG_INFO, "target: the %s at (%.0f,%.0f), %.0f units%s%s",
                  monsters[best].name, monsters[best].at.x, monsters[best].at.y,
                  monsters[best].distance,
                  monsters[best].infighting ? ", fighting another, but in the way"
                  : monsters[best].awake ? "" : ", asleep", why);
            progress_tic = leveltime;
            misses = 0;
            out_shots = 0;
        }

        target_velocity.x = target_velocity.y = 0.0;
        sighted = 1;
    }
    else
    {
        sighted = 0;
    }

    if (best >= 0)
    {
        target_health = monsters[best].health;
    }

    if (target_mo != NULL && (best < 0 || monster_mobjs[best] != target_mo))
    {
        lost_mo = target_mo;
        lost_tic = leveltime;
    }

    status.target = best;
    target_mo = best >= 0 ? monster_mobjs[best] : NULL;

    if (best >= 0)
    {
        target_last = monsters[best].at;
        Track(me, &monsters[best], same);
    }
}

static void DropBarrel(void);

// The shots of the weapon still in the air at what is `distance` off, firing
// on: a projectile's flight over the tics between shots (MISS_SHOTS).
static int InFlight(const weapon_t *weapon, double distance)
{
    mobjtype_t type = weapon->weapon == wp_missile ? MT_ROCKET
                    : weapon->weapon == wp_plasma ? MT_PLASMA : MT_BFG;

    if (!weapon->flies)
    {
        return 0;
    }

    return (int) ceil(distance / ToMap(mobjinfo[type].speed) / weapon->tics);
}

// A shot fired at the target (the ammo went down) that did not hurt it;
// after MISS_SHOTS of them the target is left alone for a moment.
static void CountMisses(const player_t *player)
{
    ammotype_t ammo = weaponinfo[player->readyweapon].ammo;
    int now = ammo == am_noammo ? 0 : player->ammo[ammo];
    boolean fired = ammo == last_ammo_type && now < last_ammo;

    last_ammo_type = ammo;
    last_ammo = now;

    // Shots at a barrel are no misses at the target. One that took none of
    // its health is (a hitscan hit lands the tic it is fired); BARREL_MISSES
    // of them: left alone a while.
    if (barrel_mo != NULL)
    {
        const weapon_t *weapon = WeaponOf(player->readyweapon);
        k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
        int health = 0, flying = 0, i;

        for (i = 0; i < num_barrels; ++i)
        {
            if (barrels[i].mo == barrel_mo && barrels[i].live)
            {
                health = barrel_mo->health;
                flying = weapon != NULL ? InFlight(weapon, Distance(me, barrels[i].at)) : 0;
            }
        }

        // Nor one of the plasma rifle's still on its way.
        if (fired && health > 0 && health >= barrel_health
         && ++barrel_misses >= BARREL_MISSES + flying)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "the barrel at (%.0f,%.0f) seems out of reach of "
                  "the shots - %d without a hit; left alone for %d s", status.barrel_at.x,
                  status.barrel_at.y, barrel_misses, IGNORE_TICS / TICRATE);
            Ignore(barrel_mo, IGNORE_TICS, false);
            DropBarrel();
            return;
        }

        barrel_health = health;
        return;
    }

    if (status.target >= 0 && fired)
    {
        ++misses;

        // On the way past one that cannot come at the player: a shot or
        // two, then it is left alone, until it can.
        if (!FoughtAsAny(status.target) && ++out_shots >= OUT_SHOTS)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "leaving the %s alone for %d s - it cannot come "
                  "at the player; %d shots on the way", monsters[status.target].name,
                  IGNORE_TICS / TICRATE, out_shots);
            Ignore(target_mo, IGNORE_TICS, true);
            DropTarget();
            return;
        }
    }

    if (status.target >= 0 && WeaponOf(player->readyweapon) != NULL
     && misses >= MISS_SHOTS + InFlight(WeaponOf(player->readyweapon),
                                        monsters[status.target].distance))
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s seems out of reach of the shots - %d without "
              "a hit; left alone for %d s", monsters[status.target].name, misses,
              MISS_IGNORE_TICS / TICRATE);
        Ignore(target_mo, MISS_IGNORE_TICS, false);
        DropTarget();
    }
}

// Each tic: when the area was last not clear - a fight on, or an awake
// monster in sight within SNIPE_CLEAR.
static void UpdateClear(void)
{
    int i;

    for (i = 0; i < num_monsters && !battle; ++i)
    {
        if (monsters[i].visible && monsters[i].awake && monsters[i].distance < SNIPE_CLEAR)
        {
            break;
        }
    }

    if (battle || i < num_monsters)
    {
        unclear_tic = leveltime;
    }
}

// Whether a gun that fires neither rockets nor cells can fire - but the
// pistol, without `pistol`.
static boolean LowGun(const player_t *player, boolean pistol)
{
    int i;

    for (i = 0; i < arrlen(weapons); ++i)
    {
        if (weapons[i].reach <= 0.0 && !Reserved(&weapons[i])
         && (pistol || weapons[i].weapon != wp_pistol)
         && Selectable(player, &weapons[i]) && CanFire(player, &weapons[i]))
        {
            return true;
        }
    }

    return false;
}

// Whether a gun but the pistol that fires neither rockets nor cells - the
// shotguns, the chaingun - has CARRY_SPARE times its ammo's low mark.
static boolean SpareGun(const player_t *player)
{
    int i;

    for (i = 0; i < arrlen(weapons); ++i)
    {
        ammotype_t ammo = weaponinfo[weapons[i].weapon].ammo;

        if (weapons[i].reach <= 0.0 && !Reserved(&weapons[i]) && weapons[i].weapon != wp_pistol
         && ammo != am_noammo && Selectable(player, &weapons[i])
         && player->weaponowned[weapons[i].weapon]
         && player->ammo[ammo] >= CARRY_SPARE * K_Condition_AmmoLow(ammo))
        {
            return true;
        }
    }

    return false;
}

// Whether the rockets or cells the weapon fires are kept from this one: not
// tough, or not the level's boss (ForBoss), and those for the tough monsters
// (RESERVE_SHARE) while another gun can fire - the pistol too against a weak
// one - but for a fight the player is beset in (Beset); those for the levels
// ahead (CarryOf; from a weak one, all of them) while a gun but the pistol
// has ammo to spare (SpareGun), but for a fight the player is pressed in
// (UnderPressure). The carry counts what the next shot would leave: a BFG
// ball's 40 cells took 134 down to 94 (E3M3, at a lone cacodemon), so the
// BFG is kept below 160. Daring (DARING_HEALTH), rockets are kept from the
// weak monsters no more.
static boolean KeptFrom(const player_t *player, const weapon_t *weapon,
                        const k_monster_t *monster)
{
    ammotype_t ammo = weaponinfo[weapon->weapon].ammo;
    int spawn = SpawnHealth(monster->type);
    boolean carried = K_Condition_ArsenalGoesOn()
                   && (player->ammo[ammo] - weapon->shot < CarryOf(ammo)
                       || (spawn <= WEAK_HEALTH && !(ammo == am_misl && daring)));

    return Reserved(weapon) && (spawn < TOUGH_HEALTH || ForBoss(monster))
        && ((reserve[ammo] && !Beset() && LowGun(player, spawn <= WEAK_HEALTH))
            || (carried && !UnderPressure() && SpareGun(player)));
}

// Whether the kind makes a group worth a rocket or a BFG ball (GROUP_ROCKETS).
static boolean GroupKind(int type)
{
    return type == MT_POSSESSED || type == MT_SHOTGUY || type == MT_CHAINGUY
        || type == MT_TROOP || type == MT_WOLFSS;
}

// The group the target is one of (GROUP_ROCKETS), by their places in the
// list, the target first, up to max: of a group kind; for a rocket, the
// pack - within BUNCHED (BLAST with the launcher up) of the target or of
// another of it, so it is the same pack whichever of it is the target (E4M1:
// imps behind a grate, the target another every few tics, the launcher up
// for one and away for the next); for the BFG, in sight within BFG_REACH and
// the cone of its tracers. Returns how many, 0 if the target is of no group
// kind.
static int GroupOf(const player_t *player, const weapon_t *weapon,
                   const k_monster_t *target, boolean in_hand, int *members, int max)
{
    double x = ToMap(player->mo->x), y = ToMap(player->mo->y);
    double way = atan2(target->at.y - y, target->at.x - x);
    double reach = in_hand ? BLAST : BUNCHED;
    int count = 1, i, j, k;

    if (!GroupKind(target->type))
    {
        return 0;
    }

    members[0] = (int) (target - monsters);

    for (k = 0; k < count; ++k)
    {
        const k_monster_t *member = &monsters[members[k]];

        for (i = 0; i < num_monsters && count < max; ++i)
        {
            const k_monster_t *monster = &monsters[i];

            if (!GroupKind(monster->type)
             || (weapon->weapon == wp_missile
                 ? AxisDistance(monster->at, member->at) >= reach
                 : k > 0 || !monster->visible || monster->distance > BFG_REACH
                   || fabs(Wrap(atan2(monster->at.y - y, monster->at.x - x) - way)) > BFG_CONE))
            {
                continue;
            }

            for (j = 0; j < count && members[j] != i; ++j)
            {
            }

            if (j == count)
            {
                members[count++] = i;
            }
        }
    }

    return count;
}

// How many there are in the group the target is one of (GroupOf), if a shot
// of the weapon at it is a group shot (GROUP_ROCKETS, GROUP_BFG): the target
// within GROUP_REACH, no monster of another kind awake within GROUP_CLEAR,
// the rocket launcher or the BFG with the ammo held, none of it short for
// the level's boss; else 0.
static int GroupShot(const player_t *player, const weapon_t *weapon,
                     const k_monster_t *target, boolean in_hand)
{
    int members[MAX_GROUP];
    int count, i;

    if (weapon == NULL || !GroupKind(target->type) || target->distance > GROUP_REACH
     || ForBoss(target)
     || !(weapon->weapon == wp_missile ? player->ammo[am_misl] >= GROUP_ROCKETS_HELD
          : weapon->weapon == wp_bfg && player->ammo[am_cell] >= GROUP_CELLS))
    {
        return 0;
    }

    count = GroupOf(player, weapon, target, in_hand, members, MAX_GROUP);

    if (count < (weapon->weapon == wp_missile ? GROUP_ROCKETS : GROUP_BFG))
    {
        return 0;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (!GroupKind(monster->type) && monster->awake && !monster->infighting
         && Kind(monster->type)->cost > 0.0 && monster->distance < GROUP_CLEAR)
        {
            return 0;
        }
    }

    return count;
}

// What the blast of a rocket bursting at the target does to another
// monster, as often as the rocket lands there (hit, of 1): BLAST less its
// distance from the target - the larger of the x and y distances, less its
// radius - if it would see the burst (P_RadiusAttack); none to a Cyberdemon
// or a spider mastermind.
static double BlastOn(double hit, const k_monster_t *target, const k_monster_t *monster)
{
    double reach = BLAST - SDL_max(0.0, AxisDistance(monster->at, target->at) - monster->radius);

    if (hit <= 0.0 || reach <= 0.0 || monster->type == MT_CYBORG || monster->type == MT_SPIDER
     || !K_Sight_Check(target->at.x, target->at.y, target->z + target->height * 0.5,
                       monster->at.x, monster->at.y, monster->z, monster->z + monster->height))
    {
        return 0.0;
    }

    return hit * reach;
}

// What a group shot does a tic (Rating for all of them): the shot on the
// target, and on each other one of the group a rocket's blast (BlastOn), as
// often as the rocket lands (ShotDamage); or BFG_SPRAY of the tracers,
// whether the ball lands or not; no more than kills each and a half.
static double GroupRating(const player_t *player, const weapon_t *weapon,
                          const k_monster_t *target, boolean in_hand)
{
    double direct = ShotDamage(player, weapon, target->distance, target->radius, target);
    double total = SDL_min(direct, target->health * 1.5);
    int members[MAX_GROUP];
    int count = GroupOf(player, weapon, target, in_hand, members, MAX_GROUP);
    int k;

    for (k = 1; k < count; ++k)
    {
        const k_monster_t *monster = &monsters[members[k]];
        double share = weapon->weapon == wp_missile
                     ? BlastOn(direct / weapon->damage, target, monster) : BFG_SPRAY;

        total += SDL_min(share, monster->health * 1.5);
    }

    return total / weapon->tics;
}

// Whether the rockets or cells the weapon fires are kept from the monster
// (KeptFrom), but for a group shot at it (GroupShot).
static boolean Kept(const player_t *player, const weapon_t *weapon,
                    const k_monster_t *monster, boolean in_hand)
{
    return KeptFrom(player, weapon, monster) && GroupShot(player, weapon, monster, in_hand) == 0;
}

// Whether the monster can be one of a volley's pack (VOLLEY_PACK): awake,
// not fighting another, one that counts, within TARGET_REACH.
static boolean VolleyMember(const k_monster_t *monster)
{
    return monster->awake && !monster->infighting && Kind(monster->type)->cost > 0.0
        && monster->distance <= TARGET_REACH;
}

// Whether a volley's rocket can go at the monster (by its place in this
// tic's list): one of a pack (VolleyMember), in the shots' reach, a threat -
// one that can come at the player, a gunman, one where the route goes on to,
// one fought from afar (FoughtAsAny, but not for being comfy: with ammo
// plenty, packs behind Downtown's windows and up on its ledges, unable to
// come, were begun at and gone from sight before the launcher was up - Doom
// II MAP13, -karpidfa, 16 of 28 volleys, none of them a rocket's worth) -
// not given up on (IgnoredTarget), not hopeless (LeftAlone), not about to be
// telefragged (Spared).
static boolean VolleyAimable(int index)
{
    const k_monster_t *monster = &monsters[index];

    return VolleyMember(monster) && monster->shootable
        && (monster->hitscan || FoughtFar(monster->type) || OnWay(index) || Reaches(index))
        && !IgnoredTarget(index) && !LeftAlone(index) && !Spared(index) && !Crushed(index);
}

// The pack the monster (by its place in the list) is one of: those that can
// be (VolleyMember), each within VOLLEY_SPREAD of another as the blast
// measures it, chained; the monster first, up to max. Returns how many.
static int VolleyPack(int seed, int *members, int max)
{
    int count = 1, i, j, k;

    members[0] = seed;

    for (k = 0; k < count; ++k)
    {
        const k_monster_t *member = &monsters[members[k]];

        for (i = 0; i < num_monsters && count < max; ++i)
        {
            if (!VolleyMember(&monsters[i])
             || AxisDistance(monsters[i].at, member->at) >= VOLLEY_SPREAD)
            {
                continue;
            }

            for (j = 0; j < count && members[j] != i; ++j)
            {
            }

            if (j == count)
            {
                members[count++] = i;
            }
        }
    }

    return count;
}

// What a rocket at one of the pack (aim; members, by their places in the
// list) would do to it: the hit as often as it lands (ShotDamage;
// ROCKET_DIRECT against a Cyberdemon or a spider mastermind), and its blast
// on each other one (BlastOn); no more than kills each and a half. And how
// many of them it would catch.
static double VolleyDamage(const player_t *player, int aim, const int *members, int count,
                           int *caught)
{
    const weapon_t *weapon = WeaponOf(wp_missile);
    const k_monster_t *target = &monsters[aim];
    double direct = ShotDamage(player, weapon, target->distance, target->radius, target);
    double hit = direct / weapon->damage, total;
    int k;

    if (target->type == MT_CYBORG || target->type == MT_SPIDER)
    {
        direct = hit * ROCKET_DIRECT;
    }

    total = SDL_min(direct, target->health * 1.5);
    *caught = direct > 0.0;

    for (k = 0; k < count; ++k)
    {
        const k_monster_t *monster = &monsters[members[k]];
        double share;

        if (members[k] == aim)
        {
            continue;
        }

        share = BlastOn(hit, target, monster);

        if (share > 0.0)
        {
            total += SDL_min(share, monster->health * 1.5);
            ++*caught;
        }
    }

    return total;
}

// The one of the pack (by places in the list) a rocket would do the most
// at (VolleyDamage), of those it can go at (VolleyAimable); -1 if none.
// What it would do, and how many of them it would catch.
static int VolleyAim(const player_t *player, const int *members, int count, double *damage,
                     int *caught)
{
    int best = -1, k;

    *damage = 0.0;
    *caught = 0;

    for (k = 0; k < count; ++k)
    {
        double done;
        int got;

        if (!VolleyAimable(members[k]))
        {
            continue;
        }

        done = VolleyDamage(player, members[k], members, count, &got);

        if (best < 0 || done > *damage)
        {
            best = members[k];
            *damage = done;
            *caught = got;
        }
    }

    return best;
}

// The first monster awake within reach of the player that could come at it
// - not fighting another, one that counts, in sight or not - but one of the
// pack of the volley on (InVolley); -1 if none.
static int VolleyNear(double reach)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].awake && !monsters[i].infighting && Kind(monsters[i].type)->cost > 0.0
         && monsters[i].distance < reach && !InVolley(monster_mobjs[i]))
        {
            return i;
        }
    }

    return -1;
}

// The rockets a volley leaves: those kept for the levels ahead
// (CARRY_ROCKETS); at a pack with no tough monster in it, those kept for
// the tough ones (RESERVE_SHARE) too.
static int VolleyFloor(boolean tough)
{
    int floor = K_Condition_ArsenalGoesOn() ? CARRY_ROCKETS : 0;

    return tough ? floor : SDL_max(floor, reserve_rounds[am_misl]);
}

// Whether one of the pack (by places in the list) was in a volley's pack
// within VOLLEY_SKIP of its end - any volley's (MAX_VOLLEY_SKIP), not the
// last only: two packs took turns, three volleys in 4.5 s and no rocket
// (MAP13).
static boolean VolleySkipped(const int *members, int count)
{
    int j, k;

    for (k = 0; k < count; ++k)
    {
        for (j = 0; j < MAX_VOLLEY_SKIP; ++j)
        {
            if (volley_skip[j].mo == monster_mobjs[members[k]] && leveltime < volley_skip[j].until)
            {
                return true;
            }
        }
    }

    return false;
}

// The kinds in the pack (by places in the list), for the log: "imp",
// "imp and cacodemon", "imp, cacodemon and more".
static void VolleyKinds(const int *members, int count, char *list, int len)
{
    int kinds[3];
    int num_kinds = 0, j, k;

    list[0] = '\0';

    for (k = 0; k < count && num_kinds < arrlen(kinds); ++k)
    {
        for (j = 0; j < num_kinds && kinds[j] != monsters[members[k]].type; ++j)
        {
        }

        if (j == num_kinds)
        {
            kinds[num_kinds++] = monsters[members[k]].type;
        }
    }

    for (j = 0; j < SDL_min(num_kinds, 2); ++j)
    {
        M_snprintf(list + strlen(list), len - strlen(list), "%s%s",
                   j == 0 ? "" : num_kinds > 2 ? ", " : " and ", Kind(kinds[j])->name);
    }

    if (num_kinds > 2)
    {
        M_StringConcat(list, " and more", len);
    }
}

// Begun at the pack whose best rocket would do the most (VolleyAim), of
// those VOLLEY_PACK strong with rockets to spare for them (VolleyFloor),
// the best catching two at least, not skipped (VOLLEY_SKIP), not short for
// the level's boss (ForBoss); as many planned as its health takes.
static void BeginVolley(const player_t *player)
{
    int members[MAX_VOLLEY], chosen[MAX_VOLLEY];
    int num_chosen = 0, best_aim = -1, best_caught = 0, best_planned = 0, best_floor = 0;
    double best_damage = 0.0, best_health = 0.0, nearest = 0.0, furthest = 0.0;
    char kinds[64];
    int i, k;

    if (!CanFire(player, WeaponOf(wp_missile)) || escape || retreating || ducking || bfg_pending
     || K_Condition_Get()->health == K_NEED_CRITICAL)
    {
        return;
    }

    if (volley_in_capacity < num_monsters)
    {
        volley_in_capacity = monster_capacity;
        volley_in = realloc(volley_in, volley_in_capacity * sizeof(*volley_in));
    }

    memset(volley_in, 0, num_monsters * sizeof(*volley_in));

    for (i = 0; i < num_monsters; ++i)
    {
        boolean tough = false, boss = boss_spare >= 1.0;
        double health = 0.0, damage;
        int count, aim, caught, floor;

        if (volley_in[i] || !VolleyAimable(i))
        {
            continue;
        }

        count = VolleyPack(i, members, MAX_VOLLEY);

        for (k = 0; k < count; ++k)
        {
            const k_monster_t *monster = &monsters[members[k]];

            volley_in[members[k]] = true;
            health += monster->health;
            tough |= SpawnHealth(monster->type) >= TOUGH_HEALTH;
            boss |= !ForBoss(monster);
        }

        floor = VolleyFloor(tough);

        if (count < VOLLEY_PACK || !boss || player->ammo[am_misl] <= floor
         || VolleySkipped(members, count))
        {
            continue;
        }

        aim = VolleyAim(player, members, count, &damage, &caught);

        if (aim < 0 || caught < 2 || damage <= best_damage)
        {
            continue;
        }

        best_aim = aim;
        best_damage = damage;
        best_caught = caught;
        best_health = health;
        best_floor = floor;
        best_planned = SDL_min((int) ceil(health / damage), player->ammo[am_misl] - floor);
        num_chosen = count;
        memcpy(chosen, members, count * sizeof(*chosen));
    }

    if (best_aim < 0)
    {
        return;
    }

    volley = true;
    volley_count = num_chosen;
    volley_aim = monster_mobjs[best_aim];
    volley_planned = best_planned;
    volley_fired = 0;
    volley_each = best_damage;
    volley_floor = best_floor;
    volley_seen = leveltime;
    volley_since = leveltime;
    volley_shot = leveltime;
    volley_kills = player->killcount;
    ++volleys_made;
    nearest = furthest = monsters[chosen[0]].distance;

    for (k = 0; k < num_chosen; ++k)
    {
        volley_members[k] = monster_mobjs[chosen[k]];
        nearest = SDL_min(nearest, monsters[chosen[k]].distance);
        furthest = SDL_max(furthest, monsters[chosen[k]].distance);
    }

    VolleyKinds(chosen, num_chosen, kinds, sizeof(kinds));
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "rocket volley at a pack of %d (%s), %.0f-%.0f units off, "
          "%.0f health - %d rockets of %d to spare, %.0f each, %d caught", num_chosen, kinds,
          nearest, furthest, best_health, best_planned, player->ammo[am_misl] - best_floor,
          best_damage, best_caught);
}

// Over, for why: logged, its pack skipped for VOLLEY_SKIP.
static void EndVolley(const player_t *player, const char *why)
{
    int j, k;

    K_Log(K_LOG_COMBAT, K_LOG_INFO, "rocket volley over after %.1f s - %d of %d fired, %d "
          "killed; %s", (double) (leveltime - volley_since) / TICRATE, volley_fired,
          volley_planned, player->killcount - volley_kills, why);
    volley_killed += player->killcount - volley_kills;

    // Each of it in the slot ending first (VolleySkipped).
    for (k = 0; k < volley_count; ++k)
    {
        int slot = 0;

        for (j = 1; j < MAX_VOLLEY_SKIP; ++j)
        {
            if (volley_skip[j].until < volley_skip[slot].until)
            {
                slot = j;
            }
        }

        volley_skip[slot].mo = volley_members[k];
        volley_skip[slot].until = leveltime + VOLLEY_SKIP;
    }

    volley = false;
    volley_aim = NULL;
}

// Each tic, before the target is chosen: the rockets a volley on has fired
// (its ammo going down with the launcher up), its aim picked anew as each
// leaves, or as the one aimed at is gone or cannot be fired at; broken off
// as it should be (VOLLEY_PACK). None on: one looked for every VOLLEY_LOOK.
static void UpdateVolley(const player_t *player)
{
    int rockets = player->ammo[am_misl];
    boolean fired = volley && rockets < volley_rockets && player->readyweapon == wp_missile;
    int near = VolleyNear(volley ? VOLLEY_CLEAR : VOLLEY_START);
    int members[MAX_VOLLEY];
    int count = 0, close = -1, too_near = -1, aim, best, caught, i, k;
    double damage;
    char why[128];

    if (fired)
    {
        volley_fired += volley_rockets - rockets;
        volley_rounds += volley_rockets - rockets;
        volley_shot = leveltime;
    }

    volley_rockets = rockets;

    if (!volley)
    {
        if (near < 0 && leveltime % VOLLEY_LOOK == 0)
        {
            BeginVolley(player);
        }

        return;
    }

    // The pack as it is; the nearest of it within VOLLEY_CLEAR a rocket can
    // go at - the one aimed at already while it is so, or the aim would swing
    // between two coming - and one there too near for any (RocketMinTo; a
    // lost soul in sight, within SOUL_CLEAR: no rocket at all then, SoulNear).
    aim = IndexOf(volley_aim);

    for (k = 0; k < volley_count; ++k)
    {
        const k_monster_t *monster;

        i = IndexOf(volley_members[k]);

        if (i < 0)
        {
            continue;
        }

        members[count++] = i;
        monster = &monsters[i];

        if (!monster->awake || monster->infighting || monster->distance >= VOLLEY_CLEAR)
        {
            continue;
        }

        if (monster->distance - monster->radius - ROCKET_RADIUS < RocketMinTo(player, monster)
         || (monster->type == MT_SKULL && monster->visible && monster->distance < SOUL_CLEAR))
        {
            too_near = i;
        }
        else if (VolleyAimable(i)
              && (close < 0 || (close != aim
                                && (i == aim || monster->distance < monsters[close].distance))))
        {
            close = i;
        }
    }

    why[0] = '\0';

    if (aim >= 0 && VolleyAimable(aim))
    {
        volley_seen = leveltime;
    }

    if (volley_fired >= volley_planned)
    {
        M_snprintf(why, sizeof(why), "all fired");
    }
    else if (count == 0)
    {
        M_snprintf(why, sizeof(why), "the pack is dead");
    }
    else if (rockets <= volley_floor)
    {
        M_snprintf(why, sizeof(why), "down to the %d rockets kept", volley_floor);
    }
    else if (near >= 0)
    {
        M_snprintf(why, sizeof(why), "the %s came within %.0f units", monsters[near].name,
                   monsters[near].distance);
    }
    else if (too_near >= 0)
    {
        M_snprintf(why, sizeof(why), "the %s of the pack came too near for rockets, %.0f units "
                   "off", monsters[too_near].name, monsters[too_near].distance);
    }
    else if (K_Condition_Get()->health == K_NEED_CRITICAL)
    {
        M_snprintf(why, sizeof(why), "health CRITICAL");
    }
    else if (escape)
    {
        M_snprintf(why, sizeof(why), "%s", escape_why);
    }
    else if (retreating)
    {
        M_snprintf(why, sizeof(why), "retreating");
    }
    else if (leveltime - volley_shot >= VOLLEY_STALL)
    {
        M_snprintf(why, sizeof(why), "no rocket fired in %d s", VOLLEY_STALL / TICRATE);
    }
    else if (close >= 0)
    {
        // One of the pack running at the player: cleared first, the rest
        // after (the user: "clear it with a rocket ... and keep pushing
        // rockets into the rest of the pack").
        if (monster_mobjs[close] != volley_close)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s of the pack is coming, %.0f units off - the "
                  "volley's rockets at it first", monsters[close].name, monsters[close].distance);
        }

        volley_close = monster_mobjs[close];
        volley_aim = volley_close;
        volley_seen = leveltime;
    }
    else if (aim < 0 || fired || !VolleyAimable(aim))
    {
        // Whether the pack is still worth it is judged as a rocket leaves,
        // or the one aimed at dies: one gone from sight only hands the aim
        // on (MAP13: the best gone behind a wall, the next best's rocket
        // judged half as good, the volley over in 0.2 s).
        boolean judged = aim < 0 || fired;

        best = VolleyAim(player, members, count, &damage, &caught);

        if (best >= 0 && judged && count < 2)
        {
            M_snprintf(why, sizeof(why), "one of the pack left");
        }
        else if (best >= 0 && judged
              && (caught < 2 || damage < volley_each * VOLLEY_SPREAD_SHARE))
        {
            M_snprintf(why, sizeof(why), "the pack spread out - the best rocket would catch %d, "
                       "%.0f of the %.0f each was planned to", caught, damage, volley_each);
        }
        else if (best >= 0)
        {
            volley_aim = monster_mobjs[best];
            volley_seen = leveltime;
        }
        else if (leveltime - volley_seen >= VOLLEY_LOST)
        {
            M_snprintf(why, sizeof(why), "none of the pack to fire at");
        }
    }

    if (why[0] != '\0')
    {
        EndVolley(player, why);
    }
}

// Each tic: whether daring with rockets (DARING_HEALTH) - the health lying in
// reach counted while health is LOW: each health item the player may go
// out of its way for (k_items.h: reach), what it would give less what its
// guards would cost; logged as it begins and ends.
static void UpdateDaring(const player_t *player)
{
    const k_conditionstatus_t *condition = K_Condition_Get();
    int floor = VolleyFloor(false);
    double lying = 0.0;
    boolean was = daring;
    int i;

    if (condition->health == K_NEED_LOW)
    {
        for (i = 0; i < K_Items_Count(); ++i)
        {
            const k_item_t *item = K_Items_Get(i);

            if (item->kind == K_ITEM_HEALTH && item->present && item->reach > 0.0)
            {
                lying += SDL_max(0.0, item->worth - item->danger);
            }
        }
    }

    daring = player->weaponowned[wp_missile] && player->ammo[am_misl] > floor
          && (condition->health == K_NEED_OK
              || (condition->health == K_NEED_LOW && player->health + lying >= DARING_HEALTH));

    if (daring != was && player->weaponowned[wp_missile])
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s with rockets - %d in hand, %d kept; health %s (%d), "
              "%.0f more lying in reach", daring ? "daring" : "no longer daring",
              player->ammo[am_misl], floor, K_Condition_NeedName(condition->health),
              player->health, lying);
    }
}

// Whether the pistol is right for the target: far off with little health
// left, not closing in, the area clear a while; or nothing better can hurt
// it - rockets and cells kept from it aside.
static boolean PistolRight(const player_t *player, const k_monster_t *monster)
{
    weapontype_t in_hand = player->pendingweapon != wp_nochange ? player->pendingweapon
                                                                : player->readyweapon;
    int i;

    if (monster->distance >= (in_hand == wp_pistol ? SNIPE_KEEP : SNIPE_REACH)
     && monster->health <= SNIPE_HEALTH && !closing
     && leveltime - unclear_tic >= SNIPE_CALM)
    {
        return true;
    }

    for (i = 0; i < arrlen(weapons); ++i)
    {
        const weapon_t *weapon = &weapons[i];

        if (weapon->weapon != wp_pistol
         && !(weapon->weapon == wp_fist && !player->powers[pw_strength])
         && Selectable(player, weapon) && !Kept(player, weapon, monster, false)
         && ShotDamage(player, weapon, monster->distance, monster->radius, monster) > 0.0)
        {
            return false;
        }
    }

    return true;
}

// Whether another monster stands within BUNCHED of this one: a rocket's
// blast would get it too.
static boolean Bunched(const k_monster_t *monster)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (&monsters[i] != monster && Kind(monsters[i].type)->cost > 0.0
         && AxisDistance(monsters[i].at, monster->at) < BUNCHED)
        {
            return true;
        }
    }

    return false;
}

// Whether the monster is what the chainsaw is for (SAW_ALONE, Sawn).
static boolean SawFor(const player_t *player, const k_monster_t *monster)
{
    int i;

    if (BitesOnly(monster->type) || Sawn(player, monster))
    {
        return true;
    }

    if (monster->type != MT_HEAD && monster->type != MT_PAIN)
    {
        return false;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        if (&monsters[i] != monster && monsters[i].awake && monsters[i].distance < SAW_ALONE
         && Kind(monsters[i].type)->cost > 0.0)
        {
            return false;
        }
    }

    return true;
}

// Whether ammo for a weapon held lies in reach, to be fetched (k_items.h).
static boolean AmmoLying(void)
{
    int i;

    for (i = 0; i < K_Items_Count(); ++i)
    {
        const k_item_t *item = K_Items_Get(i);

        if (item->present && item->reach > 0.0 && item->worth > 0.0
         && (item->kind == K_ITEM_AMMO || item->kind == K_ITEM_WEAPON))
        {
            return true;
        }
    }

    return false;
}

// Whether melee is the last resort against the monster (LAST_HEALTH): one
// of the weakest, or a biter that has the player cornered (CORNER_*), and
// no gun held can hurt it from here.
static boolean MeleeLast(const player_t *player, const k_monster_t *monster)
{
    int i;

    if (SpawnHealth(monster->type) > LAST_HEALTH
     && !(monster_mobjs[monster - monsters] == cornered_mo && leveltime < cornered_until))
    {
        return false;
    }

    for (i = 0; i < arrlen(weapons); ++i)
    {
        if (weapons[i].reach <= 0.0 && Selectable(player, &weapons[i])
         && ShotDamage(player, &weapons[i], monster->distance, monster->radius, monster) > 0.0)
        {
            return false;
        }
    }

    return true;
}

// Whether melee is worth having up against the monster: the chainsaw
// against what it is for, the berserk fist against the weakest, any as the
// last resort (MeleeLast), in reach - well in (MELEE_IN) to be brought up,
// the chainsaw within MELEE_KEEP to be kept in hand - or else only when no
// other weapon can fire, and, for the bare fist, no ammo lies in reach.
static boolean MeleeWorth(const player_t *player, const weapon_t *weapon,
                          const k_monster_t *monster, boolean in_hand)
{
    double edge = monster->distance - monster->radius;
    double in = weapon->reach - (in_hand ? 0.0 : MELEE_IN);
    boolean punches = weapon->weapon == wp_fist && player->powers[pw_strength];
    int i;

    if (weapon->weapon == wp_chainsaw && SawFor(player, monster)
     && edge <= (in_hand ? MELEE_KEEP : in))
    {
        return true;
    }

    if (punches && (monster->type == MT_POSSESSED || monster->type == MT_TROOP) && edge <= in)
    {
        return true;
    }

    if (edge <= in && MeleeLast(player, monster))
    {
        return true;
    }

    for (i = 0; i < arrlen(weapons); ++i)
    {
        if (weapons[i].reach <= 0.0 && Selectable(player, &weapons[i])
         && CanFire(player, &weapons[i]))
        {
            return false;
        }
    }

    return weapon->weapon == wp_chainsaw || punches || !AmmoLying();
}

// Whether a gun but the rocket launcher can fire - but the pistol too,
// without `pistol`.
static boolean OtherGun(const player_t *player, boolean pistol)
{
    int i;

    for (i = 0; i < arrlen(weapons); ++i)
    {
        if (weapons[i].reach <= 0.0 && weapons[i].weapon != wp_missile
         && (pistol || weapons[i].weapon != wp_pistol)
         && Selectable(player, &weapons[i]) && CanFire(player, &weapons[i]))
        {
            return true;
        }
    }

    return false;
}

// A gun that fires on - the chaingun, the plasma rifle - with fewer than
// LOW_ROUNDS rounds left is running low (the user: "if chaingun has less
// than 8 ammo, not use it unless no other choice"; MUJDOOM MAP02: 13
// bullets at the start, spent on an imp and two zombiemen on the lift, the
// chaingun ran dry as the shotgun guys came, and the switch, nearly a
// second, cost 29 health). While a spare gun can fire (SpareFor), one
// running low rates LOW_SHARE: not brought up, and one in hand put away at
// once unless what it has left kills the target - the switch comes anyway
// when it runs dry, and then in the fight. Between fights, one in hand is
// put away for the spare (SpareSwitch), while nothing is shot at. So too,
// against a monster above the weak tier, a gun whose rounds in hand would
// not kill it (RoundDamage, from as far as the fight keeps it off): too few
// for it (the user, MUJDOOM MAP03: a baron fought with the chaingun brought
// up for the chaingunners beside it - 61 bullets, some 600 of its 1000
// health - the super shotgun and 50 shells in hand; died twice).
#define LOW_ROUNDS 8
#define LOW_SHARE 0.1

// The super shotgun is not brought up for a zombieman, a shotgun guy or an
// imp alone while a spare gun can fire: it rates FRY_SHARE then (the user:
// "NOT using it for like single imps, but happily use it for hell knights,
// cacos, etc. This should be a relaxed rule in order to avoid excessive
// weapons switches") - in hand, it is fired at them all the same; a group
// shot, a demon, a chaingunner (killed at a blow) are as before.
#define FRY_SHARE 0.5

// The two shotguns (the user, 2026-12-05: "the plain one for far targets and
// single weak ones, the double for close and tough ones"; till then the plain
// one was never brought up once the player had the super shotgun). Their key
// brings up the plain one only from the super shotgun in hand, the super
// shotgun from anything else (P_PlayerThink): one press either way between
// them, a switch like any other. They share the shells: the plain one is
// for the weakest (LAST_HEALTH at spawn or less - the double spends two
// shells on a zombieman, a shotgun guy or an imp, the plain one mostly one)
// and for anything PAIR_FAR off or more (a shell of the double, its pellets
// spread twice as wide, does less than half as much from 400 on); the double
// for anything tougher within PAIR_NEAR (100 a shell against 70). Where the
// target will be once the other is up (its run over SWITCH_RAISE, if it
// closes in); between the two, the one in hand stays - by what a shell does,
// a cacodemon drifting 250 to 400 off had the two up in turn, three
// switches in 6 s (MUJDOOM MAP03). Not within SWITCH_WAIT of the last
// switch, nor while the next shot of the one in hand should kill the target
// (an imp close is shot with the double in hand all the same); the plain one
// not with anything tougher awake within PAIR_FAR, the target or not. Between
// fights, quiet for SNIPE_CALM, the plain one is put away for the double,
// the one for what comes close unseen (PairSwitch).
#define PAIR_FAR 512.0
#define PAIR_NEAR 256.0

static boolean RunningLow(const player_t *player, const weapon_t *weapon)
{
    return (weapon->weapon == wp_chaingun || weapon->weapon == wp_plasma)
        && player->ammo[weaponinfo[weapon->weapon].ammo] < LOW_ROUNDS;
}

// A gun with ammo of its own, not running low, to use instead of the
// weapon: not the pistol (bullets as the chaingun), nor rockets or the BFG,
// kept for what they are for. The spare first in the order the engine
// itself brings guns up in (P_CheckAmmo); NULL if none.
static const weapon_t *SpareFor(const player_t *player, const weapon_t *weapon)
{
    static const weapontype_t order[] = { wp_plasma, wp_supershotgun, wp_chaingun, wp_shotgun };
    ammotype_t ammo = weaponinfo[weapon->weapon].ammo;
    int i;

    for (i = 0; i < arrlen(order); ++i)
    {
        const weapon_t *spare = WeaponOf(order[i]);

        if (spare != weapon && weaponinfo[spare->weapon].ammo != ammo
         && Selectable(player, spare) && CanFire(player, spare) && !RunningLow(player, spare))
        {
            return spare;
        }
    }

    return NULL;
}

// Whether rockets are for the monster: a tough one, or one bunched with
// others - not a lost soul.
static boolean RocketsFor(const k_monster_t *monster)
{
    return monster->type != MT_SKULL && (monster->health > ROCKET_HEALTH || Bunched(monster));
}

// How fast a kind runs at its chase, in map units a tic: its speed each
// A_Chase (P_Move), one a step of its see state.
static double ChaseSpeed(int type)
{
    const mobjinfo_t *info = &mobjinfo[type];
    int tics = info->seestate > S_NULL ? states[info->seestate].tics : 0;

    return tics > 0 ? (double) info->speed / tics : 0.0;
}

// Whether the rocket launcher has room to stay of use against the target if
// brought up (ROCKET_ROOM): the target that far beyond where rockets stop
// (ShotDamage) - and the more by its run at the player over the switch
// while it closes in (SWITCH_RAISE) - and no other awake monster that can
// come at the player within that of where they stop.
static boolean RocketRoom(const player_t *player, const k_monster_t *target)
{
    double gain = 1.0, run = 0.0;
    int i;

    if (target->distance > 1e-6)
    {
        gain = RateGain(player, (target->at.x - ToMap(player->mo->x)) / target->distance,
                        (target->at.y - ToMap(player->mo->y)) / target->distance);
    }

    if (status.target >= 0 && target == &monsters[status.target] && target->awake && closing)
    {
        run = ChaseSpeed(target->type) * SWITCH_RAISE;
    }

    if (target->distance - target->radius - ROCKET_RADIUS - run
        < RocketMinTo(player, target) / gain + ROCKET_ROOM)
    {
        return false;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (monster != target && monster->awake && Kind(monster->type)->cost > 0.0
         && monster->distance - monster->radius - ROCKET_RADIUS
            < RocketMinTo(player, monster) + ROCKET_ROOM
         && Reaches(i))
        {
            return false;
        }
    }

    return true;
}

// Rating, less for the last resorts: the pistol where it is not right, the
// bare fist always, any melee against a tough monster, rockets at one weak
// monster alone - any of the weak tier while daring (DARING_HEALTH) - none
// to bring them up while another gun can fire; none
// for rockets at a lost soul, nor to bring them up without room while
// another gun can fire (RocketRoom), nor for melee where it is not worth it
// (MeleeWorth), nor for rockets and cells kept for the tough monsters
// (KeptFrom), nor for a gun that would not kill one that is not weak in
// time (InTime: E2M8, the pistol brought up whenever the cyberdemon came too
// near for rockets, and put away as the player backed off - a switch each
// way, the fight going on without either), nor for a gun against one sawn
// (Sawn); more for the chainsaw against what it is for, and for a group shot
// what it does to all of them (GroupRating), whatever is kept; LOW_SHARE for
// a gun running low (RunningLow), or with too few rounds for one above the
// weak tier, while a spare can fire, FRY_SHARE to bring the super shotgun up
// for a weak one alone.
static double Preference(const player_t *player, const weapon_t *weapon,
                         const k_monster_t *monster, boolean pistol_right, boolean in_hand)
{
    double rating = Rating(player, weapon, monster);
    boolean group = rating > 0.0 && GroupShot(player, weapon, monster, in_hand) > 0;

    if (group)
    {
        rating = GroupRating(player, weapon, monster, in_hand);
    }

    if (rating > 0.0
     && ((KeptFrom(player, weapon, monster) && !group)
         || (weapon->reach <= 0.0 && Sawn(player, monster))
         || (weapon->reach <= 0.0 && SpawnHealth(monster->type) > WEAK_HEALTH
             && !InTime(weapon, monster))))
    {
        return 0.0;
    }

    if (weapon->weapon == wp_missile && !in_hand && rating > 0.0
     && !RocketRoom(player, monster) && OtherGun(player, true))
    {
        return 0.0;
    }

    if (RunningLow(player, weapon) && SpareFor(player, weapon) != NULL
     && (!in_hand
         || player->ammo[weaponinfo[weapon->weapon].ammo]
            * ShotDamage(player, weapon, monster->distance, monster->radius, monster)
            < monster->health))
    {
        rating *= LOW_SHARE;
    }
    else if (weapon->reach <= 0.0 && weapon->shot > 0 && SpawnHealth(monster->type) > WEAK_HEALTH
          && player->ammo[weaponinfo[weapon->weapon].ammo] * RoundDamage(weapon, monster)
             < monster->health
          && SpareFor(player, weapon) != NULL)
    {
        rating *= LOW_SHARE;
    }

    if (weapon->weapon == wp_supershotgun && !in_hand && !group
     && (monster->type == MT_POSSESSED || monster->type == MT_SHOTGUY
         || monster->type == MT_TROOP)
     && SpareFor(player, weapon) != NULL)
    {
        rating *= FRY_SHARE;
    }

    if (weapon->reach > 0.0 && !MeleeWorth(player, weapon, monster, in_hand))
    {
        rating = 0.0;
    }
    else if (weapon->weapon == wp_chainsaw && SawFor(player, monster))
    {
        rating *= SAW_GAIN;
    }
    else if (weapon->weapon == wp_pistol && !pistol_right)
    {
        rating *= PISTOL_SHARE;
    }
    else if (weapon->reach > 0.0
          && ((weapon->weapon == wp_fist && !player->powers[pw_strength])
              || monster->health > MELEE_HEALTH))
    {
        rating *= FIST_SHARE;
    }
    else if (weapon->weapon == wp_missile && monster->type == MT_SKULL)
    {
        rating = 0.0;
    }
    else if (weapon->weapon == wp_missile && !Bunched(monster) && !group
          && (monster->health <= ROCKET_HEALTH
              || (daring && SpawnHealth(monster->type) <= WEAK_HEALTH)))
    {
        rating *= in_hand || !OtherGun(player, true) ? ROCKET_SHARE : 0.0;
    }

    return rating;
}

// The other of the two shotguns, to bring up for the target in place of the
// one in hand (PAIR_FAR, PAIR_NEAR); NULL if none.
static const weapon_t *PairOther(const player_t *player, const k_monster_t *monster)
{
    const weapon_t *in_hand, *other;
    double distance = monster->distance;
    boolean weakest = SpawnHealth(monster->type) <= LAST_HEALTH;

    if (player->pendingweapon != wp_nochange
     || !player->weaponowned[wp_shotgun] || !player->weaponowned[wp_supershotgun]
     || (player->readyweapon != wp_shotgun && player->readyweapon != wp_supershotgun))
    {
        return NULL;
    }

    in_hand = WeaponOf(player->readyweapon);
    other = WeaponOf(player->readyweapon == wp_shotgun ? wp_supershotgun : wp_shotgun);

    if (!CanFire(player, in_hand)
     || ShotDamage(player, in_hand, monster->distance, monster->radius, monster) >= monster->health
     || Preference(player, other, monster, false, false) <= 0.0)
    {
        return NULL;
    }

    if (monster->awake && closing)
    {
        distance = SDL_max(monster->radius, distance - ChaseSpeed(monster->type) * SWITCH_RAISE);
    }

    if (other->weapon == wp_shotgun)
    {
        int i;

        for (i = 0; i < num_monsters; ++i)
        {
            const k_monster_t *near = &monsters[i];

            if (near->awake && SpawnHealth(near->type) > LAST_HEALTH
             && Kind(near->type)->cost > 0.0 && near->distance < PAIR_FAR && !Crushed(i))
            {
                return NULL;
            }
        }

        return weakest || distance >= PAIR_FAR ? other : NULL;
    }

    return !weakest && distance <= PAIR_NEAR ? other : NULL;
}

static void ChooseWeapon(const player_t *player)
{
    const k_monster_t *monster;
    const weapon_t *best = NULL, *current, *pair;
    double best_rating = 0.0, current_rating;
    boolean pistol_right;
    int i;

    wanted = -1;
    wanted_pair = false;
    can_hurt = false;
    status.weapon = NULL;
    status.sawing = false;

    if (status.target < 0)
    {
        return;
    }

    monster = &monsters[status.target];
    pistol_right = PistolRight(player, monster);
    current = WeaponOf(player->pendingweapon != wp_nochange ? player->pendingweapon
                                                           : player->readyweapon);

    // On a tie, a weapon that shoots over one that must be in reach (the
    // bare fist and the pistol, both last resorts, rate alike).
    for (i = 0; i < arrlen(weapons); ++i)
    {
        double rating = Selectable(player, &weapons[i])
                      ? Preference(player, &weapons[i], monster, pistol_right,
                                   &weapons[i] == current)
                      : 0.0;

        if (rating > best_rating
         || (rating > 0.0 && rating >= best_rating && best != NULL && best->reach > 0.0
             && weapons[i].reach <= 0.0))
        {
            best_rating = rating;
            best = &weapons[i];
        }
    }

    current_rating = current != NULL ? Preference(player, current, monster, pistol_right, true)
                                     : 0.0;
    can_hurt = best_rating > 0.0 || current_rating > 0.0
            || SpawnHealth(monster->type) > WEAK_HEALTH;

    // The chainsaw stays up while what it is for stays near, out of reach a
    // moment (MELEE_KEEP).
    if (current != NULL && current->weapon == wp_chainsaw && SawFor(player, monster)
     && monster->distance - monster->radius <= MELEE_KEEP)
    {
        best = current;
    }

    // And rockets in a fight against what they are for, too near for a
    // moment: the player backs off to fire them (ChooseMove), not put them
    // away - unless it comes within KEEP_AWAY, or they are kept from it.
    if (battle && current != NULL && current->weapon == wp_missile && CanFire(player, current)
     && RocketsFor(monster) && monster->distance >= KEEP_AWAY
     && !Kept(player, current, monster, true))
    {
        best = current;
    }

    // The chainsaw against one sawn, wherever it is: the player goes at it
    // (MeleeFor).
    if (Sawn(player, monster))
    {
        best = WeaponOf(wp_chainsaw);
    }

    if (best != NULL && best != current
     && (GroupShot(player, best, monster, false) > 0
         || !(current != NULL && current_rating > 0.0
              && ShotDamage(player, current, monster->distance, monster->radius, monster)
                 >= monster->health))
     && ((current_rating <= 0.0 && leveltime - last_switch >= SWITCH_TICS)
         || (best_rating > current_rating * SWITCH_GAIN
             && leveltime - last_switch
                >= ((current != NULL && current->weapon == wp_pistol && !pistol_right)
                    || best_rating >= current_rating * SWITCH_FAST_GAIN
                    ? SWITCH_TICS : SWITCH_WAIT))))
    {
        current = best;
    }

    // Between the two shotguns (PAIR_FAR, PAIR_NEAR).
    if (current != NULL && current->weapon == player->readyweapon
     && leveltime - last_switch >= SWITCH_WAIT && (pair = PairOther(player, monster)) != NULL)
    {
        current = pair;
        wanted_pair = true;
    }

    // A volley on, at the one its next rocket goes at: the rocket launcher,
    // whatever is kept from it or rates better (VOLLEY_PACK).
    if (volley && target_mo == volley_aim && CanFire(player, WeaponOf(wp_missile)))
    {
        current = WeaponOf(wp_missile);
        can_hurt = true;
    }

    if (current != NULL)
    {
        wanted = current->weapon;
        wanted_group = GroupShot(player, current, monster, current->weapon == player->readyweapon);
        status.weapon = current->name;
    }

    // The chainsaw chosen for the target, not left in hand for want of a
    // switch yet (the user: not the one the game brought up at its pickup,
    // nor carried on after the sweep).
    status.sawing = current != NULL && current == best && current->weapon == wp_chainsaw;
}

// The damage a shot of the weapon would do to a barrel: pistol and chaingun
// are tapped at it, so their first bullet goes straight.
static double BarrelShot(const player_t *player, const weapon_t *weapon, double distance)
{
    if (weapon == NULL || weapon->reach > 0.0 || weapon->weapon == wp_bfg
     || !CanFire(player, weapon))
    {
        return 0.0;
    }

    return weapon->taps ? weapon->damage : ShotDamage(player, weapon, distance, BARREL_RADIUS, NULL);
}

// Whether the weapon pops a barrel at the distance in BARREL_SHOTS shots.
static boolean CanPop(const player_t *player, const weapon_t *weapon, double distance)
{
    return BarrelShot(player, weapon, distance) * BARREL_SHOTS >= BARREL_HEALTH;
}

// A weapon the player has that pops the barrel, the cheapest ammo first;
// NULL if none.
static const weapon_t *PopWeapon(const player_t *player, double distance)
{
    static const weapontype_t order[] =
    {
        wp_pistol, wp_chaingun, wp_shotgun, wp_supershotgun, wp_plasma, wp_missile
    };
    int i;

    for (i = 0; i < arrlen(order); ++i)
    {
        const weapon_t *weapon = WeaponOf(order[i]);

        if (Selectable(player, weapon) && CanPop(player, weapon, distance))
        {
            return weapon;
        }
    }

    return NULL;
}

// Whether a monster stands in the line of fire to the barrel, before it:
// the shot (and the autoaim) would find the monster first (MAP02: three
// shots at a barrel behind a shotgun guy all hit the guy).
static boolean MonsterInTheWay(k_vec2_t me, const barrel_t *barrel)
{
    double distance = Distance(me, barrel->at);
    double ux, uy;
    int i;

    if (distance < 1.0)
    {
        return false;
    }

    ux = (barrel->at.x - me.x) / distance;
    uy = (barrel->at.y - me.y) / distance;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double along = (monster->at.x - me.x) * ux + (monster->at.y - me.y) * uy;
        double across = fabs((monster->at.y - me.y) * ux - (monster->at.x - me.x) * uy);

        if (along > 0.0 && along < distance - BARREL_RADIUS
         && across < monster->radius + BARREL_MARGIN)
        {
            return true;
        }
    }

    return false;
}

// Whether the barrel can be shot at from where the player is: live, its
// chain clear of the player, the shot reaching it with no monster in the
// way, not left alone.
static boolean BarrelInReach(const player_t *player, const barrel_t *barrel, k_vec2_t me)
{
    return barrel->live && !chain_near[barrel->chain] && !Ignored(barrel->mo)
        && Distance(me, barrel->at) <= TARGET_REACH
        && K_Sight_Aim(me.x, me.y, GunHeight(player->mo), barrel->at.x, barrel->at.y,
                       barrel->z, barrel->z + BARREL_HEIGHT)
        && !MonsterInTheWay(me, barrel);
}

static void AddName(char *list, int len, int *count, const char *name)
{
    if (*count < 2)
    {
        M_snprintf(list + strlen(list), len - strlen(list), "%sthe %s",
                   *count > 0 ? " and " : "", name);
    }
    else if (*count == 2)
    {
        M_StringConcat(list, " and more", len);
    }

    ++*count;
}

// What the barrel's blast is worth (BARREL_GAIN), and what it would do,
// for the log ("kill the zombieman, hurt the imp").
static double BlastWorth(const barrel_t *barrel, char *what, int what_len)
{
    char killed[64] = "", hurt[64] = "";
    int num_killed = 0, num_hurt = 0;
    double worth = 0.0;
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        const mobj_t *mo = monster_mobjs[i];
        double cost = Kind(monster->type)->cost;
        double reach, damage, share;

        if (cost <= 0.0 || monster->type == MT_CYBORG || monster->type == MT_SPIDER)
        {
            continue;
        }

        reach = SDL_max(0.0, AxisDistance(barrel->at, monster->at) - monster->radius);

        if (monster->awake && !monster->attacking)
        {
            reach += mo->info->speed * DRIFT_PER_SPEED;
        }

        damage = BLAST - reach;

        if (damage <= 0.0 || !K_Sight_Things(mo, barrel->mo))
        {
            continue;
        }

        share = SDL_min(1.0, damage / SDL_max(monster->health, 1));

        if (!monster->awake
         && fabs(Wrap(atan2(barrel->at.y - monster->at.y, barrel->at.x - monster->at.x)
                      - monster->angle)) > K_PI / 2.0)
        {
            share *= ASLEEP_AWAY;
        }

        worth += cost * share;

        if (damage >= monster->health)
        {
            AddName(killed, sizeof(killed), &num_killed, monster->name);
        }
        else
        {
            AddName(hurt, sizeof(hurt), &num_hurt, monster->name);
        }
    }

    M_snprintf(what, what_len, "%s%s%s%s%s", num_killed > 0 ? "kill " : "", killed,
               num_killed > 0 && num_hurt > 0 ? ", " : "", num_hurt > 0 ? "hurt " : "", hurt);
    return worth;
}

// What a shot at the target with the weapon in hand is worth, as a blast
// is (BlastWorth): its kind's cost times the share of its health it takes.
static double ShotWorth(const player_t *player)
{
    const weapon_t *weapon = WeaponOf(player->readyweapon);
    const k_monster_t *monster;

    if (status.target < 0 || weapon == NULL)
    {
        return 0.0;
    }

    monster = &monsters[status.target];
    return Kind(monster->type)->cost
         * SDL_min(1.0, ShotDamage(player, weapon, monster->distance, monster->radius, monster)
                        / SDL_max(monster->health, 1));
}

// Whether the route ahead passes within BLAST_SAFE of the barrel, and some
// live monster could see it (and so set it off as the player passes).
static boolean TrapBarrel(const barrel_t *barrel, k_vec2_t me)
{
    const k_path_t *path = K_Nav_GetPath();
    const k_navstatus_t *nav = K_Nav_GetStatus();
    double left = TRAP_AHEAD;
    boolean by_route = false;
    k_vec2_t a = me;
    int k, s, i;

    if (path == NULL || nav->state != K_NAV_DRIVING)
    {
        return false;
    }

    for (k = SDL_max(nav->target, 1); k < path->num_points && left > 0.0 && !by_route; ++k)
    {
        k_vec2_t b = path->points[k];
        double length = Distance(a, b);
        int steps = (int) (length / 16.0) + 1;

        for (s = 0; s <= steps && !by_route; ++s)
        {
            k_vec2_t point = { a.x + (b.x - a.x) * s / steps, a.y + (b.y - a.y) * s / steps };

            by_route = AxisDistance(point, barrel->at) < BLAST_SAFE;
        }

        left -= length;
        a = b;
    }

    for (i = 0; by_route && i < num_monsters; ++i)
    {
        if (Kind(monsters[i].type)->cost > 0.0
         && Distance(monsters[i].at, barrel->at) < TRAP_SEEN
         && K_Sight_Things(monster_mobjs[i], barrel->mo))
        {
            return true;
        }
    }

    return false;
}

static void DropBarrel(void)
{
    splash = false;
    splash_tic = -SPLASH_TICS;
    barrel_mo = NULL;
    barrel_target = -1;
    barrel_why = BARREL_NONE;
    barrel_misses = 0;
}

static void SetBarrel(int index, barrelwhy_t why, const char *reason)
{
    if (barrels[index].mo != barrel_mo || why != barrel_why)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "shooting the barrel at (%.0f,%.0f) - %s",
              barrels[index].at.x, barrels[index].at.y, reason);
        barrel_misses = 0;
        barrel_health = barrels[index].mo->health;
    }

    barrel_mo = barrels[index].mo;
    barrel_target = index;
    barrel_why = why;
    status.barrel_at = barrels[index].at;

    if (reason != barrel_reason)
    {
        M_StringCopy(barrel_reason, reason, sizeof(barrel_reason));
    }
}

// The route's point `ahead` on from the player, or where it ends.
static k_vec2_t RouteAhead(k_vec2_t me, double ahead)
{
    const k_path_t *path = K_Nav_GetPath();
    k_vec2_t a = me;
    int k;

    for (k = SDL_max(K_Nav_GetStatus()->target, 1); path != NULL && k < path->num_points; ++k)
    {
        k_vec2_t b = path->points[k];
        double length = Distance(a, b);

        if (length >= ahead)
        {
            a.x += (b.x - a.x) * ahead / length;
            a.y += (b.y - a.y) * ahead / length;
            return a;
        }

        ahead -= length;
        a = b;
    }

    return a;
}

// Each tic: whether there is a boss to run past (PAST_REACH, PAST_EXIT).
static void UpdatePast(const player_t *player)
{
    boolean was = leveltime < past_until;
    boolean leaving = exit_left >= 0.0 && exit_left <= PAST_EXIT;
    boolean armed = player->weaponowned[wp_bfg] && player->ammo[am_cell] >= PAST_CELLS;
    int i;

    if (K_Combat_Invulnerable())
    {
        past_until = 0;
        return;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        if (((monsters[i].type == MT_SPIDER && (leaving || !armed))
             || (monsters[i].type == MT_CYBORG && leaving))
         && monsters[i].type != needed && monsters[i].awake && monsters[i].visible
         && monsters[i].distance < PAST_REACH
         && monster_mobjs[i] != giants_mo[0] && monster_mobjs[i] != giants_mo[1])
        {
            if (!was && leaving)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s, %.0f units off, the exit %.0f on - run "
                      "past, not fought", monsters[i].name, monsters[i].distance, exit_left);
            }
            else if (!was)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s, %.0f units off - run past, not fought",
                      monsters[i].name, monsters[i].distance);
            }

            past_until = leveltime + PAST_LINGER;
            return;
        }
    }

    if (was && ((armed && !leaving) || needed == MT_SPIDER))
    {
        past_until = 0;
    }
}

// Each tic: whether the player is among barrels, to run on (MINE_BARRELS).
static void UpdateMinefield(k_vec2_t me)
{
    boolean was = minefield;
    k_vec2_t points[1 + (int) (MINE_AHEAD / 64.0)];
    int count = 0, i, k;

    if (K_Nav_GetPath() == NULL || K_Nav_GetStatus()->state != K_NAV_DRIVING)
    {
        minefield = false;
        return;
    }

    for (k = 0; k < arrlen(points); ++k)
    {
        points[k] = k == 0 ? me : RouteAhead(me, k * 64.0);
    }

    for (i = 0; i < num_barrels; ++i)
    {
        for (k = 0; k < arrlen(points); ++k)
        {
            if (AxisDistance(points[k], barrels[i].at) < BLAST_SAFE)
            {
                ++count;
                break;
            }
        }
    }

    if (count >= MINE_BARRELS)
    {
        mine_until = leveltime + MINE_TICS;
    }

    minefield = num_monsters > 0 && leveltime < mine_until;

    if (minefield && !escape)
    {
        escape = true;
        M_StringCopy(escape_why, "running on out of the barrels", sizeof(escape_why));
    }

    if (minefield != was)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, minefield ? "%d barrels here or on the way on - running "
              "on, no stop to fight" : "out of the barrels", count);
    }
}

// Whether to shoot a barrel rather than the target (the user, on
// Doom II MAP02's barrels): one the brain wants out of the way, when no
// monster is to be shot; one whose blast is worth more than a shot at the
// target; or a trap barrel by the route ahead, when nothing else is to be
// shot and it is cheap.
static void ChooseBarrel(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    const weapon_t *weapon = WeaponOf(player->readyweapon);
    double shot_worth = ShotWorth(player), best_worth = 0.0, current_worth = 0.0;
    char what[96], best_what[96] = "", current_what[96] = "", reason[96];
    boolean fighting = status.target >= 0 || battle;
    int current = -1, best = -1, i;

    for (i = 0; barrel_mo != NULL && i < num_barrels; ++i)
    {
        if (barrels[i].mo == barrel_mo)
        {
            current = i;
        }
    }

    if (barrel_mo != NULL && (current < 0 || !barrels[current].live))
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "the barrel at (%.0f,%.0f) is going off",
              status.barrel_at.x, status.barrel_at.y);
        DropBarrel();
        current = -1;
    }

    barrel_target = -1;

    // In the way (K_Combat_ShootBarrel): from where the brain sent the
    // player, with whatever weapon pops it. Held on to once found: each hit
    // pushes it a little (MAP23: two bullets pushed one off where the brain
    // saw it, and it was not shot again).
    if (blocking_wanted && status.target < 0)
    {
        if (current >= 0 && barrel_why == BARREL_BLOCKING
         && BarrelInReach(player, &barrels[current], me))
        {
            SetBarrel(current, BARREL_BLOCKING, barrel_reason);
            return;
        }

        for (i = 0; i < num_barrels; ++i)
        {
            if (barrels[i].live && AxisDistance(barrels[i].at, blocking_at) < BLOCKING_DRIFT
             && (best < 0 || Distance(barrels[i].at, blocking_at)
                             < Distance(barrels[best].at, blocking_at)))
            {
                best = i;
            }
        }

        if (best >= 0 && BarrelInReach(player, &barrels[best], me))
        {
            SetBarrel(best, BARREL_BLOCKING, "it is in the way");
            return;
        }

        best = -1;
    }

    if (minefield || player->pendingweapon != wp_nochange || weapon == NULL)
    {
        DropBarrel();
        return;
    }

    // Primed, near or by the route ahead: popped first, the nearest, if the
    // weapon in hand does it at one go.
    for (i = 0; i < num_barrels; ++i)
    {
        double distance = Distance(me, barrels[i].at);

        if (Primed(&barrels[i]) && BarrelShot(player, weapon, distance) >= barrels[i].health
         && (best < 0 || distance < Distance(me, barrels[best].at))
         && BarrelInReach(player, &barrels[i], me)
         && (distance < PRIMED_REACH || TrapBarrel(&barrels[i], me)))
        {
            best = i;
        }
    }

    if (best >= 0)
    {
        SetBarrel(best, BARREL_PRIMED, "it was hit already, and the next hit sets it off");
        return;
    }

    for (i = 0; i < num_barrels; ++i)
    {
        double chance = SDL_min(1.0, BarrelShot(player, weapon, Distance(me, barrels[i].at))
                                     / BARREL_HEALTH);
        double worth;

        // In a fight, only with a weapon that pops it at one go (the user:
        // with the pistol it takes two or three shots, the autoaim sends
        // some to the monsters, and things change before it goes off).
        if (chance * BARREL_SHOTS < 1.0 || (fighting && chance < 1.0)
         || !BarrelInReach(player, &barrels[i], me))
        {
            continue;
        }

        // Worth the odds that a shot pops it.
        worth = BlastWorth(&barrels[i], what, sizeof(what)) * chance;

        if (i == current && barrel_why == BARREL_WEAPON)
        {
            current_worth = worth;
            M_StringCopy(current_what, what, sizeof(current_what));
        }

        if (worth > best_worth)
        {
            best = i;
            best_worth = worth;
            M_StringCopy(best_what, what, sizeof(best_what));
        }
    }

    // Another barrel only when clearly better (MAP02: three barrels in a
    // tenth of a second, none of them shot).
    if (current_worth > 0.0 && best != current && best_worth < current_worth * BARREL_SWITCH)
    {
        best = current;
        best_worth = current_worth;
        M_StringCopy(best_what, current_what, sizeof(best_what));
    }

    // Kept while still worth the shot at the target.
    if (best >= 0 && best_worth >= BARREL_MIN
     && (best_worth > shot_worth * BARREL_GAIN
         || (best == current && barrel_why == BARREL_WEAPON && best_worth >= shot_worth)))
    {
        M_snprintf(reason, sizeof(reason), "its blast would %s", best_what);
        SetBarrel(best, BARREL_WEAPON, reason);
        return;
    }

    // A trap ahead: only when it is cheap.
    if (status.target >= 0 || battle || K_Condition_Get()->ammo != K_NEED_OK
     || weapon->reach > 0.0 || weapon->flies)
    {
        DropBarrel();
        return;
    }

    if (current >= 0 && barrel_why == BARREL_TRAP
     && BarrelInReach(player, &barrels[current], me)
     && CanPop(player, weapon, Distance(me, barrels[current].at))
     && (leveltime % TRAP_TICS != 0 || TrapBarrel(&barrels[current], me)))
    {
        SetBarrel(current, BARREL_TRAP, barrel_reason);
        return;
    }

    DropBarrel();

    if (leveltime % TRAP_TICS != 0)
    {
        return;
    }

    best = -1;

    for (i = 0; i < num_barrels; ++i)
    {
        double distance = Distance(me, barrels[i].at);

        if ((best < 0 || distance < Distance(me, barrels[best].at))
         && BarrelInReach(player, &barrels[i], me) && CanPop(player, weapon, distance)
         && TrapBarrel(&barrels[i], me))
        {
            best = i;
        }
    }

    if (best >= 0)
    {
        SetBarrel(best, BARREL_TRAP, "the way passes it, where monsters could set it off");
    }
}

// A cheap hash for the strafing's timing: Karp may not draw the game's
// random numbers, and the same game must give the same moves,
// but for salt (k_salt.h).
static unsigned int Hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// Whether a step to `at` puts the player's box under a crusher that runs
// (K_Graph_BoxUnderCrusher), from out from under every one: no fight's step,
// dodge or spot takes it there (MADDOOM's E3M6: fights in the gaps between
// four crushers 64 apart, the bot backing off from demons and crushed under
// the crusher behind, twice to death). From under one already, any step:
// it is on its way out.
static boolean IntoCrusher(k_vec2_t at)
{
    static int judged = -1;
    static boolean under;

    if (judged != gametic)
    {
        k_pose_t pose;
        k_vec2_t me;

        judged = gametic;
        under = false;

        if (K_Map_GetPlayer(&pose))
        {
            me.x = pose.x;
            me.y = pose.y;
            under = K_Graph_BoxUnderCrusher(me);
        }
    }

    return !under && K_Graph_BoxUnderCrusher(at);
}

// Riding a lift, out of the way of what flies at the player: no step off
// it (DodgeMissiles); its sector, -1 when not.
static int riding_sector = -1;

// Whether the player can step to a point: floor it can walk onto from the
// floor it stands on, clear of walls, solid things and monsters, not within
// `edge` of an edge it could slip off, and not a floor that hurts unless it
// stands on one already, nor under a crusher (IntoCrusher). Clear of the
// teleport lines too, but those it stands just behind
// (K_Graph_StepClearance: off a pad; stepping back over one from its front
// is Trips').
static boolean Steppable(k_vec2_t at, double floor, boolean hurts, double edge)
{
    const k_map_t *map = K_Map_Get();
    int cell = K_Map_CellAt(at.x, at.y);
    double cell_floor;
    int i;

    if (cell < 0 || K_Map_CellBlock(cell) >= 0 || IntoCrusher(at))
    {
        return false;
    }

    cell_floor = K_Map_CellFloor(cell);

    if (riding_sector >= 0 && map->subsectors[map->cells[cell].subsector].sector != riding_sector)
    {
        return false;
    }

    if (cell_floor > floor + MAX_CLIMB || cell_floor < floor - MAX_CLIMB
     || K_Graph_StepClearance(at, PLAYER_RADIUS + 1.0, standing_at) < PLAYER_RADIUS + 1.0
     || K_Graph_DropDistance(at, cell_floor, edge) < edge
     || (!hurts && K_Map_FloorDamage(map->subsectors[map->cells[cell].subsector].sector) > 0.0))
    {
        return false;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        if (Distance(at, monsters[i].at) < monsters[i].radius + PLAYER_RADIUS + 4.0)
        {
            return false;
        }
    }

    return true;
}

// While fighting: well away from edges.
static boolean Walkable(k_vec2_t at, double floor, boolean hurts)
{
    return Steppable(at, floor, hurts, EDGE_MARGIN);
}

// A way off an edge is followed (drop_steps, DropWay): any floor below is
// stepped on, a step up or a wall still holds the player.
static boolean drop_steps;

static boolean DropStep(k_vec2_t at, double floor)
{
    int cell = K_Map_CellAt(at.x, at.y);
    int i;

    if (cell < 0 || K_Map_CellBlock(cell) >= 0 || IntoCrusher(at)
     || K_Map_CellFloor(cell) > floor + MAX_CLIMB
     || K_Graph_StepClearance(at, PLAYER_RADIUS + 1.0, standing_at) < PLAYER_RADIUS + 1.0)
    {
        return false;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        if (Distance(at, monsters[i].at) < monsters[i].radius + PLAYER_RADIUS + 4.0)
        {
            return false;
        }
    }

    return true;
}

// Where moving at (vx, vy) takes the player over the next K_THREAT_TICS:
// from now, as nav would steer it (K_Nav_Simulate), facing face if not
// NULL; held where it could not step on (Steppable, every CHECK_TICS; off
// an edge, DropStep). Returns how many points it gave.
static int MovePath(k_vec2_t me, double vx, double vy, const double *face, double floor,
                    boolean hurts, double edge, k_vec2_t *path)
{
    k_vec2_t good = me;
    int tics = K_Nav_Simulate(vx, vy, face, K_THREAT_TICS, path);
    int t, k;

    for (t = CHECK_TICS - 1; t < tics && (vx != 0.0 || vy != 0.0); t += CHECK_TICS)
    {
        if (drop_steps ? !DropStep(path[t], floor) : !Steppable(path[t], floor, hurts, edge))
        {
            for (k = t - CHECK_TICS + 1; k < tics; ++k)
            {
                path[k] = good;
            }

            break;
        }

        good = path[t];
    }

    return tics;
}

// What moving at (vx, vy) would cost in health from what flies at the
// player or is about to (k_threat.h), along MovePath. hit, if not NULL,
// gets the costliest.
static double MoveCost(k_vec2_t me, double vx, double vy, const double *face, double floor,
                       boolean hurts, double edge, k_threathit_t *hit)
{
    k_vec2_t path[K_THREAT_TICS];
    int tics = MovePath(me, vx, vy, face, floor, hurts, edge, path);

    return K_Threat_PathCost(path, tics, floor, hit);
}

// The way taken: what it expects to meet, for the log (K_Threat_Expect).
static void ExpectMove(k_vec2_t me, double vx, double vy, const double *face, double floor,
                       boolean hurts, double edge)
{
    k_vec2_t path[K_THREAT_TICS];
    int tics = MovePath(me, vx, vy, face, floor, hurts, edge, path);

    K_Threat_Expect(path, tics, floor);
}

static boolean Trips(k_vec2_t a, k_vec2_t b);

// What a way's cost weighs (SOAK_COST).
static double Soaked(double cost)
{
    return cost + SOAK_EXCESS * SDL_max(0.0, cost - SOAK_COST);
}

// A way off an edge along (ux, uy) (DROP_LOOK): over the player's own floor
// - no trip, nothing in the way - to a floor more than a step below; where
// it lands, DROP_PAST past the edge, one that hurts no more than
// DROP_HURT_MOST a burn (32 tics). Returns what the drop costs (DROP_COST,
// the burns), -1 if there is no such way; *land gets where it lands. The way
// on from there is DropWayOn's.
static double DropWay(k_vec2_t me, double ux, double uy, double floor, k_vec2_t *land)
{
    const k_map_t *map = K_Map_Get();
    k_vec2_t last = me;
    double r;

    for (r = DROP_STEP; r <= DROP_LOOK; r += DROP_STEP)
    {
        k_vec2_t at = { me.x + ux * r, me.y + uy * r };
        int cell = K_Map_CellAt(at.x, at.y);
        double burn;

        if (cell < 0 || Trips(last, at) || !DropStep(at, floor))
        {
            return -1.0;
        }

        if (K_Map_CellFloor(cell) >= floor - MAX_CLIMB)
        {
            last = at;
            continue;
        }

        land->x = at.x + ux * DROP_PAST;
        land->y = at.y + uy * DROP_PAST;
        cell = K_Map_CellAt(land->x, land->y);

        if (cell < 0 || !DropStep(*land, floor))
        {
            return -1.0;
        }

        burn = K_Map_FloorDamage(map->subsectors[map->cells[cell].subsector].sector) * 32.0;
        return burn > DROP_HURT_MOST ? -1.0 : DROP_COST + DROP_BURNS * burn;
    }

    return -1.0;
}

// Whether there is a way on from where a drop lands to the route's end: no
// drop into a pit with no way out.
static boolean DropWayOn(k_vec2_t land)
{
    static k_path_t probe;
    const k_path_t *route = K_Nav_GetPath();

    if (route == NULL || route->num_points < 1)
    {
        return false;
    }

    K_Path_Find(&probe, land, -1, route->points[route->num_points - 1]);
    return probe.result == K_PATH_FOUND;
}

// The cheapest way off an edge (DropWay), moving at DODGE_SPEED: what it
// would take, soaked (Soaked), and the drop's own cost, against `beat`.
// Returns the way, -1 if none beats it or none has a way on (DropWayOn,
// looked at for the cheapest only); *cost gets its cost.
static int CheapestDrop(k_vec2_t me, const double *face, double floor, boolean hurts, double beat,
                        double *cost)
{
    k_vec2_t land, best_land = me;
    int best = -1, k;

    *cost = beat;

    for (k = 0; k < MOVE_WAYS; ++k)
    {
        double ux = cos(k * 2.0 * K_PI / MOVE_WAYS), uy = sin(k * 2.0 * K_PI / MOVE_WAYS);
        double drop = DropWay(me, ux, uy, floor, &land);

        if (drop < 0.0)
        {
            continue;
        }

        drop_steps = true;
        drop += Soaked(MoveCost(me, ux * DODGE_SPEED, uy * DODGE_SPEED, face, floor, hurts, 0.0,
                                NULL));
        drop_steps = false;

        if (drop < *cost)
        {
            *cost = drop;
            best = k;
            best_land = land;
        }
    }

    return best >= 0 && DropWayOn(best_land) ? best : -1;
}

// The drop taken, logged once a way.
static void LogDrop(int way, double stay, double drop)
{
    static int logged_tic = -100, logged_way = -1;

    if (way != logged_way || leveltime - logged_tic > TICRATE)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "dropping off the edge to dodge - staying up would take "
              "about %.0f, the drop %.0f", stay, drop);
    }

    logged_tic = leveltime;
    logged_way = way;
}

// This tic's exposers (EXPOSE_WEIGHT): the MAX_EXPOSERS costliest awake
// monsters in sight within EXPOSE_REACH, or out of sight within LURK_REACH
// and not fighting another, but the target and those that only bite.
static void UpdateExposers(void)
{
    int i, k;

    num_exposers = 0;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double cost = Kind(monster->type)->cost;

        if (i == status.target || !monster->awake || cost <= 0.0
         || monster->distance > (monster->visible ? EXPOSE_REACH : LURK_REACH)
         || (!monster->visible && monster->infighting) || BitesOnly(monster->type)
         || (num_exposers == MAX_EXPOSERS
             && cost <= Kind(monsters[exposers[num_exposers - 1]].type)->cost))
        {
            continue;
        }

        for (k = num_exposers < MAX_EXPOSERS ? num_exposers++ : num_exposers - 1;
             k > 0 && Kind(monsters[exposers[k - 1]].type)->cost < cost; --k)
        {
            exposers[k] = exposers[k - 1];
        }

        exposers[k] = i;
    }
}

// What the exposers that would see the player at a spot, on the floor at
// `floor`, cost.
static double Exposure(k_vec2_t at, double floor)
{
    double cost = 0.0;
    int i;

    for (i = 0; i < num_exposers; ++i)
    {
        const k_monster_t *monster = &monsters[exposers[i]];

        if (K_Sight_Check(monster->at.x, monster->at.y, monster->z + monster->height * 0.75,
                          at.x, at.y, floor, floor + PLAYER_HEIGHT))
        {
            cost += Kind(monster->type)->cost;
        }
    }

    return cost;
}

// Whether the weapon wanted is a melee one for the monster (MeleeWorth): the
// chainsaw against what it is for, the berserk fist against the weakest, any
// as the last resort (MeleeLast).
static boolean MeleeFor(const player_t *player, const k_monster_t *monster)
{
    return (wanted == wp_chainsaw && SawFor(player, monster))
        || (wanted == wp_fist && player->powers[pw_strength]
            && (monster->type == MT_POSSESSED || monster->type == MT_TROOP))
        || ((wanted == wp_fist || wanted == wp_chainsaw) && MeleeLast(player, monster));
}

// This tic's trips: the walk-over lines within reach of me that do
// something (crossed the wrong way: Trips).
static void FindTrips(k_vec2_t me, double reach)
{
    k_vec2_t min = { me.x - reach, me.y - reach };
    k_vec2_t max = { me.x + reach, me.y + reach };
    int found[256];
    int count = K_Graph_LinesNear(min, max, found, arrlen(found));
    int k;

    num_trips = 0;

    for (k = 0; k < count && num_trips < MAX_TRIPS; ++k)
    {
        if (K_Specials_WalkOver(K_Specials_LineSpecial(found[k])))
        {
            trips[num_trips++] = found[k];
        }
    }
}

// Whether a straight step from a to b crosses a trip: the player's centre
// goes over its line with the player's box on it (P_CrossSpecialLine) -
// but for one whose crossing, that way, leaves nothing changed for good
// (K_Specials_CrossHarmless: the user, E2M1: landed on the plasma rifle's
// teleporter pad, walls on two sides and the pad's teleport lines on the
// other two, crossed from behind - nothing - the bot stood on it, every
// step out a trip, and took two cacodemon balls it had seen coming; and a
// WR lift lowered while fighting comes back by itself).
static boolean Trips(k_vec2_t a, k_vec2_t b)
{
    const k_map_t *map = K_Map_Get();
    int k;

    for (k = 0; k < num_trips; ++k)
    {
        const k_line_t *line = &map->lines[trips[k]];
        double ex = line->v2.x - line->v1.x, ey = line->v2.y - line->v1.y;
        double length = sqrt(ex * ex + ey * ey);
        double sa = ex * (a.y - line->v1.y) - ey * (a.x - line->v1.x);
        double sb = ex * (b.y - line->v1.y) - ey * (b.x - line->v1.x);
        double t, along;

        // The front side is on the right of v1 to v2 (sa < 0).
        if (length < 1e-6 || sa * sb > 0.0 || sa == sb
         || K_Specials_CrossHarmless(K_Specials_LineSpecial(trips[k]), sa > 0.0))
        {
            continue;
        }

        // Where the step meets the line, along it from v1.
        t = sa / (sa - sb);
        along = ((a.x + (b.x - a.x) * t - line->v1.x) * ex
               + (a.y + (b.y - a.y) * t - line->v1.y) * ey) / length;

        if (along > -PLAYER_RADIUS && along < length + PLAYER_RADIUS)
        {
            return true;
        }
    }

    return false;
}

// The room to back off along the unit way (ux, uy) from MOVE_LOOK on, out to
// ROOM_REACH, as a share of that: floor to walk on, over no trip.
static double Room(k_vec2_t me, double ux, double uy, double floor, boolean hurts)
{
    k_vec2_t last = { me.x + ux * MOVE_LOOK, me.y + uy * MOVE_LOOK };
    double free = MOVE_LOOK, r;

    for (r = MOVE_LOOK + ROOM_STEP; r <= ROOM_REACH; r += ROOM_STEP)
    {
        k_vec2_t at = { me.x + ux * r, me.y + uy * r };

        if (!Walkable(at, floor, hurts) || Trips(last, at))
        {
            break;
        }

        last = at;
        free = r;
    }

    return (free - MOVE_LOOK) / (ROOM_REACH - MOVE_LOOK);
}

// The dead end search (DeadEnd): per cell, the search that last reached it,
// how far along, where it was come into; the cells to look at; and this
// tic's answers, by the cell gone into and the one come from.
#define DEAD_MEMO 16

static int *dead_seen;
static double *dead_distance;
static k_vec2_t *dead_entry;
static int *dead_open;
static int dead_capacity;
static int dead_search;

static struct
{
    int cell, from, tic;
    boolean dead;
} dead_memo[DEAD_MEMO];

static int dead_memo_next;

// Whether going from cell `from` into `cell`, entered at `entry`, the way
// leads only into a dead end (DEAD_END_*): no floor DEAD_END_REACH or more
// on reached without going back through `from`. With `hurts` false, not over
// a floor that hurts.
static boolean DeadEnd(int cell, int from, k_vec2_t entry, boolean hurts)
{
    const k_map_t *map = K_Map_Get();
    const k_graph_t *graph = K_Graph_Get();
    boolean dead = true;
    int num_open = 0, count = 0, i, k;

    if (cell < 0 || graph->generation != map->generation)
    {
        return false;
    }

    for (k = 0; k < DEAD_MEMO; ++k)
    {
        if (dead_memo[k].tic == leveltime && dead_memo[k].cell == cell
         && dead_memo[k].from == from)
        {
            return dead_memo[k].dead;
        }
    }

    if (dead_capacity < map->num_cells)
    {
        dead_capacity = map->num_cells;
        dead_seen = realloc(dead_seen, dead_capacity * sizeof(*dead_seen));
        dead_distance = realloc(dead_distance, dead_capacity * sizeof(*dead_distance));
        dead_entry = realloc(dead_entry, dead_capacity * sizeof(*dead_entry));
        dead_open = realloc(dead_open, dead_capacity * sizeof(*dead_open));
        memset(dead_seen, 0, dead_capacity * sizeof(*dead_seen));
    }

    ++dead_search;
    dead_seen[cell] = dead_search;
    dead_distance[cell] = 0.0;
    dead_entry[cell] = entry;
    dead_open[num_open++] = cell;

    if (from >= 0)
    {
        dead_seen[from] = dead_search;
        dead_distance[from] = -1.0;
    }

    while (num_open > 0 && dead)
    {
        const k_cell_t *c;
        k_vec2_t corner1, corner2;
        int nearest = 0, at;
        double far;

        if (++count > DEAD_END_CELLS)
        {
            dead = false;
            break;
        }

        for (i = 1; i < num_open; ++i)
        {
            if (dead_distance[dead_open[i]] < dead_distance[dead_open[nearest]])
            {
                nearest = i;
            }
        }

        at = dead_open[nearest];
        dead_open[nearest] = dead_open[--num_open];
        c = &map->cells[at];

        // The cell's farthest corner from where it was come into.
        corner1.x = c->min.x;
        corner1.y = c->max.y;
        corner2.x = c->max.x;
        corner2.y = c->min.y;
        far = SDL_max(SDL_max(Distance(dead_entry[at], c->min), Distance(dead_entry[at], c->max)),
                      SDL_max(Distance(dead_entry[at], corner1), Distance(dead_entry[at], corner2)));

        if (dead_distance[at] + far >= DEAD_END_REACH)
        {
            dead = false;
            break;
        }

        for (k = 0; k < graph->link_count[at]; ++k)
        {
            const k_link_t *link = &graph->links[graph->first_link[at] + k];
            const k_portal_t *portal = &graph->portals[link->portal];
            int next = link->neighbor;
            k_vec2_t mid = { (portal->a.x + portal->b.x) * 0.5, (portal->a.y + portal->b.y) * 0.5 };
            double distance;

            if (portal->jump >= 0 || portal->teleport_from >= 0
             || K_Graph_CanCross(link->portal, at) != K_CROSS_OPEN
             || (!hurts
                 && K_Map_FloorDamage(map->subsectors[map->cells[next].subsector].sector) > 0.0))
            {
                continue;
            }

            distance = dead_distance[at] + Distance(dead_entry[at], mid);

            if (dead_seen[next] == dead_search
             && (dead_distance[next] < 0.0 || distance >= dead_distance[next]))
            {
                continue;
            }

            if (dead_seen[next] != dead_search)
            {
                dead_open[num_open++] = next;
            }

            dead_seen[next] = dead_search;
            dead_distance[next] = distance;
            dead_entry[next] = mid;
        }
    }

    dead_memo[dead_memo_next].cell = cell;
    dead_memo[dead_memo_next].from = from;
    dead_memo[dead_memo_next].tic = leveltime;
    dead_memo[dead_memo_next].dead = dead;
    dead_memo_next = (dead_memo_next + 1) % DEAD_MEMO;
    return dead;
}

// Where the ray from me along the unit way (ux, uy) leaves cell `cell`
// through a crossing to another (cells are convex: once): the cell beyond,
// -1 if it leaves through a wall; *at the point, *along how far.
static int RayExit(int cell, k_vec2_t me, double ux, double uy, k_vec2_t *at, double *along)
{
    const k_graph_t *graph = K_Graph_Get();
    double best = 1e30;
    int found = -1, k;

    for (k = 0; k < graph->link_count[cell]; ++k)
    {
        const k_link_t *link = &graph->links[graph->first_link[cell] + k];
        const k_portal_t *portal = &graph->portals[link->portal];
        double ex = portal->b.x - portal->a.x, ey = portal->b.y - portal->a.y;
        double denom = ux * ey - uy * ex;
        double t, s;

        if (portal->jump >= 0 || fabs(denom) < 1e-9)
        {
            continue;
        }

        // me + t u = a + s e
        t = ((portal->a.x - me.x) * ey - (portal->a.y - me.y) * ex) / denom;
        s = ((portal->a.x - me.x) * uy - (portal->a.y - me.y) * ux) / denom;

        if (t > 0.0 && s >= 0.0 && s <= 1.0 && t < best)
        {
            best = t;
            found = link->neighbor;
        }
    }

    if (found >= 0)
    {
        at->x = me.x + ux * best;
        at->y = me.y + uy * best;
        *along = best;
    }

    return found;
}

static boolean BallClear(const player_t *player, k_vec2_t from, double facing,
                         const k_monster_t *monster, const weapon_t *weapon);

// Whether the shots of the gun wanted (or in hand) find the target from a
// spot: its line of fire, or for one that fires a ball, the ball's way
// (BallClear), as the trigger judges it (the user, E4M2: "holding a plasma
// against a baron, but not shooting constantly, just barely scratching the
// trigger" - on the sill of door 9, the baron in the corridor behind it,
// the balls' way grazed the corner of its opening, 48 wide, and the
// trigger was let go for each one; 40 units along the sill they got
// through).
static boolean ShotsFind(const player_t *player, k_vec2_t at, double gun,
                         const k_monster_t *target)
{
    const weapon_t *weapon = WeaponOf(wanted >= 0 ? wanted : player->readyweapon);

    if (weapon != NULL && weapon->flies)
    {
        return BallClear(player, at, atan2(target->at.y - at.y, target->at.x - at.x), target,
                         weapon);
    }

    return K_Sight_Aim(at.x, at.y, gun, target->at.x, target->at.y, target->z,
                       target->z + target->height);
}

// Where to move while fighting: each of MOVE_WAYS directions that can be
// walked, over no trip, scored by the side strafed to (and across the line
// of fire rather than along it), the distance from where the fight began
// (holding, from the spot held at, on a shorter leash: back off a door) -
// none while pressed - and the awake monsters nearer than they are kept off
// (KEEP_PUSH), which it backs away from, pressed toward the room to back
// off further, not into a dead end (DEAD_END_COST); keeping the target where
// the shots find it (ShotsFind; the
// user: strafing into a corridor and out, the bot looked to be peeking round
// the corner), and open floor before a passage; out of the sight of the other
// monsters that shoot (Exposure); and out of the way of projectiles
// (THREAT_WEIGHT). Round the monster by its place in the list: the target,
// or in a standoff the hopeless one kept off (AVOID_PAST), which is not
// shot at - out of its sight (an exposer) rather than in it.
static void ChooseMove(const player_t *player, int round, boolean standoff)
{
    static const double speeds[] = { STRAFE_SPEED, DODGE_SPEED };
    const k_monster_t *target = &monsters[round];
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double floor = ToMap(player->mo->floorz);
    double gun = GunHeight(player->mo);
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    boolean threats = K_Threat_Count() > 0;
    boolean chase = !standoff && Chased(player, target->type);
    boolean rockets = !standoff && !chase
                   && (wanted == wp_missile
                       || (RocketsFor(target) && CanFire(player, WeaponOf(wp_missile))
                           && !OtherGun(player, false)
                           && !KeptFrom(player, WeaponOf(wp_missile), target)
                           && !Sawn(player, target)));
    boolean melee = !standoff && MeleeFor(player, target)
                 && target->distance > WeaponOf(wanted)->reach - MELEE_IN;
    double tx = target->at.x - me.x, ty = target->at.y - me.y;
    double length = sqrt(tx * tx + ty * ty);
    double face = atan2(ty, tx);
    double sx, sy, best_score = -1e9, best_threat = 0.0;
    double pusher_keep[MAX_PUSHERS];
    int pushers[MAX_PUSHERS];
    int num_pushers = 0;
    boolean found = false;
    int k, i, s, slowest;

    // No nearer an edge than the player is already, as out of a fight
    // (DodgeWay): on a strip narrower than twice EDGE_MARGIN no way could
    // be walked at all, and the player stood in what flew at it (MUJDOOM
    // MAP01, the cacodemons' balls on a pillar).
    double edge = SDL_min(EDGE_MARGIN, K_Graph_DropDistance(me, floor, EDGE_MARGIN));
    k_vec2_t was = { 0.0, 0.0 };
    double was_speed = sqrt(move.x * move.x + move.y * move.y);
    int bfg_cone[MAX_BFG_CONE];
    int num_bfg_cone = BfgCone(me, bfg_cone, MAX_BFG_CONE);
    int start_cell = K_Map_CellAt(me.x, me.y), out_cell = -1;
    boolean dead_way = false;
    k_vec2_t dead_at = { 0.0, 0.0 }, out_at = { 0.0, 0.0 };

    // The way taken the tic before (MOVE_KEEP).
    if (moved_tic == leveltime - 1 && was_speed > 1e-6)
    {
        was.x = move.x / was_speed;
        was.y = move.y / was_speed;
    }

    moved_tic = leveltime;
    move.x = move.y = 0.0;
    press = 0.0;
    presser = -1;

    if (length < 1e-6)
    {
        return;
    }

    tx /= length;
    ty /= length;

    // Those it backs away from: awake, nearer than KEEP_AWAY, or than their
    // kind's own distance if they can come at the player - the target with
    // rockets wanted, than ROCKET_ROOM beyond where they stop - but not the
    // target of a melee weapon. The one deepest inside its own distance
    // presses the player.
    for (i = 0; i < num_monsters && num_pushers < MAX_PUSHERS; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double keep = Kind(monster->type)->keep;

        if (!monster->awake || monster->distance < 1e-6
         || (i == status.target && MeleeFor(player, monster)) || (i == round && chase))
        {
            continue;
        }

        if (keep <= KEEP_AWAY || monster->distance >= keep || !Reaches(i)
         || (peeking && monster->type != MT_CYBORG))
        {
            keep = KEEP_AWAY;
        }

        if (i == round && rockets)
        {
            keep = SDL_max(keep, RocketMinTo(player, monster) + monster->radius + ROCKET_RADIUS
                                 + ROCKET_ROOM);
        }

        if (monster->distance >= keep)
        {
            continue;
        }

        pushers[num_pushers] = i;
        pusher_keep[num_pushers++] = keep;

        if (keep > KEEP_AWAY && (keep - monster->distance) / KEEP_AWAY > press)
        {
            press = (keep - monster->distance) / KEEP_AWAY;
            presser = i;
        }
    }

    // Chasing, where the fight began moves along too: no leash after.
    if (chase)
    {
        anchor = me;
    }

    // Pressed: where the fight began moves along as the player backs off.
    if (presser >= 0)
    {
        pressed = true;
        anchor = me;

        if (monster_mobjs[presser] != pressed_mo)
        {
            pressed_mo = monster_mobjs[presser];
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "backing off from the %s, %.0f units off - kept "
                  "%.0f off", monsters[presser].name, monsters[presser].distance,
                  monsters[presser].distance + press * KEEP_AWAY);
        }
    }

    // Cornered by a biter (CORNER_*): pressed by it within CORNER_EDGE of its
    // front, CORNER_TICS on end; held while it stays within MELEE_KEEP.
    if (presser >= 0 && BitesOnly(monsters[presser].type)
     && monsters[presser].distance - monsters[presser].radius <= CORNER_EDGE)
    {
        if (++corner_tics >= CORNER_TICS)
        {
            boolean anew = monster_mobjs[presser] != cornered_mo || leveltime >= cornered_until;

            cornered_mo = monster_mobjs[presser];
            cornered_until = leveltime + CORNER_HOLD;

            if (anew && MeleeLast(player, &monsters[presser]))
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "cornered by the %s, %.0f units off - backing "
                      "off does not open the gap, and no gun held hurts it from here: the fist",
                      monsters[presser].name, monsters[presser].distance);
            }
        }
    }
    else
    {
        corner_tics = 0;
    }

    if (monster_mobjs[round] == cornered_mo && leveltime < cornered_until
     && target->distance - target->radius <= MELEE_KEEP)
    {
        cornered_until = leveltime + CORNER_HOLD;
    }

    // Pressed, the player backs off at full speed, not at a strafe's
    // (CORNER_*): at STRAFE_SPEED against a spectre's 5 a tic it hardly got
    // away.
    slowest = presser >= 0 ? 1 : 0;

    // Pressed in a dead end already: the way out through its mouth, while
    // the player is nearer that than what presses it (DEAD_END_*).
    if (pressed && start_cell >= 0)
    {
        const k_graph_t *graph = K_Graph_Get();

        for (k = 0; k < graph->link_count[start_cell] && out_cell < 0; ++k)
        {
            const k_link_t *link = &graph->links[graph->first_link[start_cell] + k];
            const k_portal_t *portal = &graph->portals[link->portal];
            k_vec2_t mid = { (portal->a.x + portal->b.x) * 0.5, (portal->a.y + portal->b.y) * 0.5 };

            if (portal->jump >= 0 || portal->teleport_from >= 0
             || K_Graph_CanCross(link->portal, start_cell) != K_CROSS_OPEN
             || !DeadEnd(start_cell, link->neighbor, mid, hurts))
            {
                continue;
            }

            for (i = 0; i < num_pushers
                        && Distance(monsters[pushers[i]].at, mid) > Distance(me, mid); ++i)
            {
            }

            if (i == num_pushers)
            {
                out_cell = link->neighbor;
                out_at = mid;
            }
        }

        if (out_cell >= 0 && monster_mobjs[presser] != out_logged_mo)
        {
            out_logged_mo = monster_mobjs[presser];
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "pressed by the %s in a dead end - out through "
                  "(%.0f,%.0f) first", monsters[presser].name, out_at.x, out_at.y);
        }
    }

    FindTrips(me, ROOM_REACH + PLAYER_RADIUS);

    if (--strafe_tics <= 0 && !threats)
    {
        strafe_dir = -strafe_dir;
        strafe_tics = STRAFE_MIN + Hash(K_Salt_Mix(leveltime)) % STRAFE_SPREAD;
    }

    // A new one to strafe round, the strafe goes on the way it went
    // (MOVE_KEEP).
    if (monster_mobjs[round] != strafe_mo && (-ty * was.x + tx * was.y) * strafe_dir < 0.0)
    {
        strafe_dir = -strafe_dir;
    }

    strafe_mo = monster_mobjs[round];

    // To the target's left, or its right.
    sx = -ty * strafe_dir;
    sy = tx * strafe_dir;

    for (k = 0; k < MOVE_WAYS; ++k)
    {
        double angle = k * 2.0 * K_PI / MOVE_WAYS;
        double ux = cos(angle), uy = sin(angle);
        k_vec2_t near = { me.x + ux * MOVE_LOOK * 0.5, me.y + uy * MOVE_LOOK * 0.5 };
        k_vec2_t far = { me.x + ux * MOVE_LOOK, me.y + uy * MOVE_LOOK };
        double score, from_anchor, speed = speeds[slowest], dodge = 0.0, threat = 0.0;

        if (!Steppable(near, floor, hurts, edge) || !Steppable(far, floor, hurts, edge)
         || Trips(me, far))
        {
            continue;
        }

        for (s = slowest; threats && s < arrlen(speeds); ++s)
        {
            double cost = MoveCost(me, ux * speeds[s], uy * speeds[s], &face, floor, hurts, edge,
                                   NULL);
            double here = -THREAT_WEIGHT * Soaked(cost) - (s > 0 ? SPRINT_COST : 0.0);

            if (s == slowest || here > dodge)
            {
                dodge = here;
                threat = cost;
                speed = speeds[s];
            }
        }

        score = ux * sx + uy * sy + 0.3 * (1.0 - fabs(ux * tx + uy * ty))
              + 0.3 * K_Graph_Clearance(far, OPEN_REACH) / OPEN_REACH
              + MOVE_KEEP * SDL_max(0.0, ux * was.x + uy * was.y);

        if (!standoff && !ShotsFind(player, far, gun, target))
        {
            score -= 1.5;
        }

        // The BFG's spray to come, whatever the target now: by the share of
        // what it would find lost from there.
        score -= BFG_HOLD * (1.0 - BfgKept(far, gun, bfg_cone, num_bfg_cone));

        if (chase)
        {
            score += target->distance > CHASE_NEAR ? CHASE_WEIGHT * (ux * tx + uy * ty) : 0.0;
        }
        else
        {
            score -= EXPOSE_WEIGHT * Exposure(far, floor);
        }

        if (pressed)
        {
            k_vec2_t exit;
            double along;
            int next = start_cell >= 0 ? RayExit(start_cell, me, ux, uy, &exit, &along) : -1;

            score += ROOM_WEIGHT * press * Room(me, ux, uy, floor, hurts);

            // Out of the dead end the player is in; else not into one
            // (DEAD_END_*).
            if (out_cell >= 0)
            {
                score -= next == out_cell ? 0.0 : DEAD_END_COST;
            }
            else if (next >= 0 && along <= ROOM_REACH && DeadEnd(next, start_cell, exit, hurts))
            {
                score -= DEAD_END_COST;
                dead_way = true;
                dead_at = exit;
            }
        }
        else if (!chase)
        {
            double leash = holding ? HOLD_LEASH : peeking ? COVER_LEASH : LEASH;

            from_anchor = Distance(far, holding ? hold_spot : peeking ? peek_spot : anchor);

            if (from_anchor > leash)
            {
                score -= (from_anchor - leash) / 32.0;
            }
        }

        for (i = 0; i < num_pushers; ++i)
        {
            const k_monster_t *monster = &monsters[pushers[i]];

            score -= KEEP_PUSH * (ux * (monster->at.x - me.x) + uy * (monster->at.y - me.y))
                   / monster->distance * (pusher_keep[i] - monster->distance) / KEEP_AWAY;
        }

        if (rockets)
        {
            score -= ROCKET_TOWARD * SDL_max(0.0, ux * tx + uy * ty);
        }

        if (melee)
        {
            score += MELEE_TOWARD * (ux * tx + uy * ty);
        }

        // Out of the blast of barrels the monsters' shots may set off, and
        // most of all of those already going off, or primed.
        for (i = 0; i < num_barrels; ++i)
        {
            double axis = AxisDistance(far, barrels[i].at);

            if (axis < BLAST_SAFE)
            {
                score -= (barrels[i].live && !Primed(&barrels[i]) ? BARREL_AWAY : DYING_AWAY)
                       * (BLAST_SAFE - axis) / BLAST_SAFE;
            }
        }

        score += dodge;

        if (score > best_score)
        {
            best_score = score;
            best_threat = threat;
            move.x = ux * speed;
            move.y = uy * speed;
            found = true;
        }
    }

    if (dead_way && presser >= 0 && monster_mobjs[presser] != dead_logged_mo)
    {
        dead_logged_mo = monster_mobjs[presser];
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "backing off from the %s - not into the dead end past "
              "(%.0f,%.0f)", monsters[presser].name, dead_at.x, dead_at.y);
    }

    // Hemmed in, the player stands. Every way taking more than SOAK_COST -
    // standing, if none can be walked: off an edge, if that weighs less
    // (DROP_*), whatever else the ways scored.
    if (threats && !found)
    {
        best_threat = MoveCost(me, 0.0, 0.0, &face, floor, hurts, edge, NULL);
    }

    if (threats && best_threat > SOAK_COST)
    {
        double drop_cost;
        int drop = CheapestDrop(me, &face, floor, hurts, Soaked(best_threat), &drop_cost);

        if (drop >= 0)
        {
            LogDrop(drop, Soaked(best_threat), drop_cost);
            move.x = cos(drop * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED;
            move.y = sin(drop * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED;
            found = true;
            drop_steps = true;
            ExpectMove(me, move.x, move.y, &face, floor, hurts, 0.0);
            drop_steps = false;
            return;
        }
    }

    if (threats)
    {
        ExpectMove(me, move.x, move.y, &face, floor, hurts, edge);
    }

    // Going the other way after all (a wall, a monster): strafe that way.
    if (found && move.x * sx + move.y * sy < 0.0)
    {
        strafe_dir = -strafe_dir;
        strafe_tics = STRAFE_MIN + Hash(K_Salt_Mix(leveltime)) % STRAFE_SPREAD;
    }
}

// The cheapest way out of what flies at the player or is about to
// (k_threat.h): going on at `velocity` (the route's way; zero, standing)
// against each of MOVE_WAYS ways at DODGE_SPEED (DODGE_MIN). With sidestep,
// only ways no more than 90 degrees off velocity, unless a hit going on
// could kill; over no trip, as fight steps (out of a fight too: a sidestep
// over a teleport line's front would send the player away). keep is the way
// stepped already, -1 if none. Returns the way, or -1 to go on as it is; hit
// gets the costliest hit going on, *on_way whether the way is a sidestep.
// The way returned is the one taken (Expect).
static int DodgeWay(const player_t *player, k_vec2_t velocity, boolean sidestep, int keep,
                    k_threathit_t *hit, boolean *on_way)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double floor = ToMap(player->mo->floorz);
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    double edge = SDL_min(EDGE_MARGIN, K_Graph_DropDistance(me, floor, EDGE_MARGIN));
    double speed = sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    k_vec2_t ahead = { 0.0, 0.0 };
    const double *face = NULL;
    double face_angle, best_cost;
    int k, i, best = -1;

    *on_way = false;

    if (status.target >= 0)
    {
        face_angle = atan2(monsters[status.target].at.y - me.y,
                           monsters[status.target].at.x - me.x);
        face = &face_angle;
    }

    if (speed > 1e-6)
    {
        ahead.x = velocity.x / speed;
        ahead.y = velocity.y / speed;
    }

    best_cost = MoveCost(me, velocity.x, velocity.y, face, floor, hurts, edge, hit);

    if (best_cost < DODGE_MIN)
    {
        ExpectMove(me, velocity.x, velocity.y, face, floor, hurts, edge);
        return -1;
    }

    *on_way = sidestep && !hit->lethal;
    best_cost -= keep >= 0 ? 0.0 : ROUTE_KEEP;
    FindTrips(me, MOVE_LOOK + PLAYER_RADIUS);

    for (k = 0; k < MOVE_WAYS; ++k)
    {
        double angle = k * 2.0 * K_PI / MOVE_WAYS;
        double ux = cos(angle), uy = sin(angle);
        double along = ux * ahead.x + uy * ahead.y;
        k_vec2_t near = { me.x + ux * MOVE_LOOK * 0.5, me.y + uy * MOVE_LOOK * 0.5 };
        k_vec2_t far = { me.x + ux * MOVE_LOOK, me.y + uy * MOVE_LOOK };
        double cost;

        if ((*on_way && along < 0.0) || !Steppable(near, floor, hurts, edge)
         || !Steppable(far, floor, hurts, edge) || Trips(me, far))
        {
            continue;
        }

        cost = MoveCost(me, ux * DODGE_SPEED, uy * DODGE_SPEED, face, floor, hurts, edge, NULL);

        if (*on_way)
        {
            cost += DETOUR_COST * (1.0 - along);
        }

        if (k == keep)
        {
            cost -= DODGE_KEEP;
        }

        for (i = 0; i < num_barrels; ++i)
        {
            double axis = AxisDistance(far, barrels[i].at);

            if (axis < BLAST_SAFE)
            {
                cost += (barrels[i].live && !Primed(&barrels[i]) ? BARREL_COST : DYING_COST)
                      * (BLAST_SAFE - axis) / BLAST_SAFE;
            }
        }

        if (cost < best_cost)
        {
            best_cost = cost;
            best = k;
        }
    }

    // Every way taking more than SOAK_COST: off an edge, if that weighs less
    // (DROP_*) - not from a spot two giants are set on each other from
    // (GIANT_LEVEL). The route waits; once down, it is planned again from there.
    if (best_cost > SOAK_COST && !giants_spotted && riding_sector < 0)
    {
        double drop_cost;
        int drop;

        FindTrips(me, DROP_LOOK + DROP_PAST + PLAYER_RADIUS);
        drop = CheapestDrop(me, face, floor, hurts, Soaked(best_cost), &drop_cost);

        if (drop >= 0)
        {
            LogDrop(drop, Soaked(best_cost), drop_cost);
            *on_way = false;
            drop_steps = true;
            ExpectMove(me, cos(drop * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED,
                       sin(drop * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED, face, floor, hurts, 0.0);
            drop_steps = false;
            return drop;
        }
    }

    if (best >= 0)
    {
        ExpectMove(me, cos(best * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED,
                   sin(best * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED, face, floor, hurts, edge);
    }
    else
    {
        ExpectMove(me, velocity.x, velocity.y, face, floor, hurts, edge);
    }

    return best;
}

// A target to stop for: one some weapon in hand can hurt, in sight for a
// while, awake and near enough to matter (asleep ones are targets only when
// close anyway), and one that can come at the player, a gunman, or comfy.
// And the one a volley's next rocket goes at, however far (VOLLEY_PACK).
static boolean WorthFighting(void)
{
    const k_monster_t *target;

    if (volley && status.target >= 0 && target_mo == volley_aim)
    {
        return true;
    }

    if (status.target < 0 || !can_hurt || sighted < SIGHTED_TICS)
    {
        return false;
    }

    target = &monsters[status.target];

    // Held short of a ledge (LEDGE_*), as far as those that see it count
    // (the user, MUJDOOM MAP02: held 6 s for a baron 700 off across the
    // nukage, not a shot fired - beyond BATTLE_REACH no fight began).
    return (!target->awake
            || target->distance <= (bold || FoughtFar(target->type) || ledge_holding
                                    ? TARGET_REACH : BATTLE_REACH))
        && FoughtAsAny(status.target);
}

static void StartBattle(const player_t *player)
{
    battle = true;
    status.battle = true;
    battle_since = leveltime;
    battle_kills = player->killcount;
    anchor.x = ToMap(player->mo->x);
    anchor.y = ToMap(player->mo->y);
    pressed_mo = NULL;
    progress_tic = leveltime;
    strafe_tics = STRAFE_MIN + Hash(K_Salt_Mix(leveltime)) % STRAFE_SPREAD;

    if (status.target >= 0)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "fighting the %s, %.0f units off - the route waits",
              monsters[status.target].name, monsters[status.target].distance);
    }
    else if (avoid >= 0)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "keeping off the %s, %.0f units off - %s; the route waits",
              monsters[avoid].name, monsters[avoid].distance,
              monster_mobjs[avoid] == blocker_mo && !LeftAlone(avoid)
              ? "it fights another in the way" : "beyond what the player holds");
    }
    else if (giants_spotted)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "two giants to set on each other - the route waits");
    }
    else
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "keeping the BFG ball's burst in sight for its spray - "
              "the route waits");
    }

    K_Nav_Pause(1);
}

// Over, or broken off for why (NULL if not).
static void EndBattle(const player_t *player, const char *why)
{
    battle = false;
    status.battle = false;
    move.x = move.y = 0.0;

    if (why != NULL)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "breaking off the fight after %.1f s, %d killed - %s",
              (double) (leveltime - battle_since) / TICRATE, player->killcount - battle_kills,
              why);
    }
    else
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "fight over after %.1f s, %d killed - back on the way",
              (double) (leveltime - battle_since) / TICRATE, player->killcount - battle_kills);
    }

    // Holding or ducking, the route waits on; walking warily, it waits a
    // while (WARY_WAIT) - not after a fight broken off, nor on a floor that
    // hurts, nor in the middle of working a door or a lift.
    if (why == NULL)
    {
        battle_over = leveltime;
        wary_waiting = wary && !K_Nav_Waiting()
                    && K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) <= 0.0;
    }

    if (!holding && !ducking && !wary_waiting)
    {
        K_Nav_Pause(0);
    }
}

// An island: the dry floor the player can walk to from its cell without
// stepping onto a floor that hurts, or down off a ledge (no fight's step
// does: Steppable), fits within ISLAND_SPAN either way, in ISLAND_CELLS
// cells at the most, and such a floor or drop lies round it - not a small
// room shut all round (E4M2: the sill of door 9, 64 wide between the
// nukage and a pit 136 down, and the corridor behind it over the west room;
// every way to step aside from the cacodemons' balls cost more, and the bot
// stood there and died, 3 runs of 6). Looked at again when the player's
// cell changes.
#define ISLAND_SPAN 192.0
#define ISLAND_CELLS 32

static boolean CellHurts(int cell)
{
    const k_map_t *map = K_Map_Get();

    return K_Map_FloorDamage(map->subsectors[map->cells[cell].subsector].sector) > 0.0;
}

static boolean OnIsland(int cell)
{
    static int last_cell = -1;
    static unsigned int last_generation;
    static boolean last_island;
    const k_map_t *map = K_Map_Get();
    const k_graph_t *graph = K_Graph_Get();
    int queue[ISLAND_CELLS];
    int head = 0, tail = 0, k, i;
    boolean rim = false, island = true;
    k_vec2_t min, max;

    if (cell == last_cell && map->generation == last_generation)
    {
        return last_island;
    }

    last_cell = cell;
    last_generation = map->generation;

    if (cell < 0 || cell >= map->num_cells || CellHurts(cell))
    {
        last_island = false;
        return false;
    }

    min = map->cells[cell].min;
    max = map->cells[cell].max;
    queue[tail++] = cell;

    while (head < tail && island)
    {
        int at = queue[head++];

        for (k = 0; k < graph->link_count[at] && island; ++k)
        {
            const k_link_t *link = &graph->links[graph->first_link[at] + k];
            const k_cell_t *next = &map->cells[link->neighbor];

            if (K_Graph_CanCross(link->portal, at) != K_CROSS_OPEN)
            {
                continue;
            }

            if (CellHurts(link->neighbor)
             || K_Map_CellFloor(link->neighbor) < K_Map_CellFloor(at) - MAX_CLIMB)
            {
                rim = true;
                continue;
            }

            for (i = 0; i < tail && queue[i] != link->neighbor; ++i)
            {
            }

            if (i < tail)
            {
                continue;
            }

            min.x = SDL_min(min.x, next->min.x);
            min.y = SDL_min(min.y, next->min.y);
            max.x = SDL_max(max.x, next->max.x);
            max.y = SDL_max(max.y, next->max.y);
            island = tail < ISLAND_CELLS && max.x - min.x <= ISLAND_SPAN
                  && max.y - min.y <= ISLAND_SPAN;

            if (island)
            {
                queue[tail++] = link->neighbor;
            }
        }
    }

    last_island = island && rim;
    return last_island;
}

static boolean RocketFlying(const player_t *player);
static int TicsUntil(const mobj_t *mo, actionf_v action);
static void UpdateSplash(const player_t *player, k_vec2_t me);

// Running on through barrels, or past a spider mastermind: whether an awake
// monster within MINE_BLOWS stands on the way on. One beside or behind is
// left there: turning on it for a third of a second and running on, over
// and over, backed the player into the barrels (Doom II MAP23, five hell
// knights round the teleporter's landing).
static boolean BlowsAhead(k_vec2_t me)
{
    k_vec2_t ahead = RouteAhead(me, MINE_BLOWS * 0.5);
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].awake && monsters[i].distance < MINE_BLOWS
         && Kind(monsters[i].type)->cost > 0.0
         && Distance(monsters[i].at, ahead) < monsters[i].distance)
        {
            return true;
        }
    }

    return false;
}

// Whether an awake monster is within reach: no run for an item (escape)
// turns away from it, it would only strike the player from behind.
static boolean BlowsNear(double reach)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].awake && monsters[i].distance < reach
         && Kind(monsters[i].type)->cost > 0.0)
        {
            return true;
        }
    }

    return false;
}

// No fight is fought on a floor that hurts (the user, Doom II MAP15: fights
// in the middle of large lava pits): none is begun there, and one going on
// is broken off at once; the route goes on, taking the player off it,
// shooting on the way. A fight begun on dry floor keeps off such floors
// (Steppable). Nor on an island (OnIsland) - the fight could not step off
// it (the user, E2M9: the soulsphere's pit, 128 across in a ring of slime
// in the middle of an open room; the fight begun there stayed there, the
// monsters coming from all sides, and "a skilled player would move aside
// and shoot from a distance"): the route takes the player off it too. A
// hopeless monster that presses (Avoided) is kept off as a fight is fought,
// with nothing to shoot (a standoff); and a BFG ball's spray to come keeps
// one on (BFG_HOLD).
static void UpdateBattle(const player_t *player)
{
    boolean burning = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    boolean island = !burning && OnIsland(K_Map_CellAt(ToMap(player->mo->x),
                                                       ToMap(player->mo->y)));
    boolean fight, flee;

    // Out of reach of the shots (behind bars, too high for the aim):
    // left alone for a while.
    if (battle && status.target >= 0 && leveltime - progress_tic > STALEMATE_TICS)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "leaving the %s alone for now - not hurt in %d s",
              monsters[status.target].name, STALEMATE_TICS / TICRATE);
        Ignore(target_mo, IGNORE_TICS, false);
        DropTarget();
    }

    // Going for health, CRITICAL, or dashing for a weapon or ammo: no fight
    // is started, and one going on is broken off at once; the player shoots
    // on the way. Not with an awake monster within CLOSE_REACH, in reach of
    // its blows - KEEP_AWAY once fighting, or it flips at the edge (E3M4: at
    // 39 health the bot broke off a fight with a demon 50 off for health
    // bonuses beside it, stuck on the demon, bitten down to 21). Nor with the
    // player's rocket on its way (ROCKET_RADIUS): the run could take it into
    // the burst.
    // Among barrels, only one in arm's reach, in the way, stops the player
    // (MINE_BARRELS).
    flee = escape
        && !(minefield || leveltime < past_until
             ? BlowsAhead((k_vec2_t) { ToMap(player->mo->x), ToMap(player->mo->y) })
             : BlowsNear(battle ? KEEP_AWAY : CLOSE_REACH))
        && !(battle && RocketFlying(player));
    fight = (WorthFighting() || avoid >= 0 || bfg_pending || giants_spotted) && !flee && !burning
         && !island;
    calm = fight ? 0 : calm + 1;

    if (!battle && fight && K_Nav_CanPause())
    {
        StartBattle(player);
    }
    else if (battle && (flee || burning || island))
    {
        EndBattle(player, flee ? escape_why
                        : burning ? "the floor hurts, going on to dry floor"
                        : "a floor that hurts or a drop all round, going on off it");
    }
    else if (battle && calm >= BATTLE_CALM && leveltime >= pack_lurk_until)
    {
        EndBattle(player, NULL);
    }

    pressed = false;
    presser = -1;
    press = 0.0;

    // Nothing to shoot for now (a monster ducked out of sight): standing,
    // or out of the way of what it fired (DodgeWay).
    if (battle && status.target >= 0)
    {
        ChooseMove(player, status.target, false);
        battle_way = -1;
    }
    else if (battle && avoid >= 0)
    {
        ChooseMove(player, avoid, true);
        battle_way = -1;
    }
    else if (battle && K_Threat_Count() > 0)
    {
        k_vec2_t still = { 0.0, 0.0 };
        k_threathit_t hit;
        boolean on_way;

        battle_way = DodgeWay(player, still, false, battle_way, &hit, &on_way);
        move.x = battle_way >= 0 ? cos(battle_way * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED : 0.0;
        move.y = battle_way >= 0 ? sin(battle_way * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED : 0.0;
    }
    else
    {
        move.x = move.y = 0.0;
        battle_way = -1;
    }
}

// Room for the searches through the cells (CoverByCells, FindRetreat).
static void GrowCover(int cells)
{
    if (cover_capacity < cells)
    {
        cover_capacity = cells;
        cover_distance = realloc(cover_distance, cover_capacity * sizeof(*cover_distance));
        cover_entry = realloc(cover_entry, cover_capacity * sizeof(*cover_entry));
        cover_from = realloc(cover_from, cover_capacity * sizeof(*cover_from));
        cover_hops = realloc(cover_hops, cover_capacity * sizeof(*cover_hops));
        cover_open = realloc(cover_open, cover_capacity * sizeof(*cover_open));
    }
}

// Whether a point is clear of the awake monsters near (RETREAT_CLEAR): no
// nearer to any than RETREAT_CLEAR, or than the player is.
static boolean RetreatClear(k_vec2_t at, const int *near, int num_near)
{
    int i;

    for (i = 0; i < num_near; ++i)
    {
        const k_monster_t *monster = &monsters[near[i]];

        if (Distance(at, monster->at) < SDL_min(monster->distance, RETREAT_CLEAR))
        {
            return false;
        }
    }

    return true;
}

// Whether a spot to hide or fight from keeps clear of every live monster
// that fights, awake or not, whether it can come at the player or not: no
// nearer to any than RETREAT_CLEAR, or than the player is (the user's
// MUJDOOM MAP02, the hall of alcoves: hiding from spectres and cacodemons,
// the bot ran into an alcove with a cacodemon 70 off the spot, and died in
// the dead end, in 2 runs of 4).
static boolean ClearOfAll(k_vec2_t at)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (Kind(monster->type)->cost > 0.0
         && Distance(at, monster->at) < SDL_min(monster->distance, RETREAT_CLEAR))
        {
            return false;
        }
    }

    return true;
}

// Whether no live monster that fights, awake or asleep, within HIDE_NEAR of
// a spot to hide at sees the player there: one asleep wakes at the first
// shot, and the hide is a dead end with it (MUJDOOM MAP02 again: the
// alcoves' cacodemons, 128 off the spot at their far ends, in 3 runs of 6).
#define HIDE_NEAR 256.0

static boolean UnseenNear(k_vec2_t at, double floor)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (Kind(monster->type)->cost > 0.0 && Distance(at, monster->at) < HIDE_NEAR
         && K_Sight_Check(monster->at.x, monster->at.y, monster->z + monster->height * 0.75,
                          at.x, at.y, floor, floor + PLAYER_HEIGHT))
        {
            return false;
        }
    }

    return true;
}

// Where a way crosses a portal: its middle, clear of the monsters near
// (RetreatClear); or else, of RETREAT_SAMPLES points along it kept
// RETREAT_INSET off its ends, the clear one nearest the middle - the way
// kept off the walls and edges beside it as far as it can be (E4M1: taken
// at the end nearest the way, the way hugged a pit's edge, and a hide from
// a baron went onto the nukage); false if none is clear.
static boolean CrossAt(const k_portal_t *portal, const int *near, int num_near, k_vec2_t *at)
{
    double length = Distance(portal->a, portal->b);
    double inset = length > 2.0 * RETREAT_INSET ? RETREAT_INSET / length : 0.5;
    double best = 1e30;
    int s;

    at->x = (portal->a.x + portal->b.x) * 0.5;
    at->y = (portal->a.y + portal->b.y) * 0.5;

    if (RetreatClear(*at, near, num_near))
    {
        return true;
    }

    for (s = 0; s < RETREAT_SAMPLES; ++s)
    {
        double t = inset + (1.0 - 2.0 * inset) * s / (RETREAT_SAMPLES - 1);
        k_vec2_t point = { portal->a.x + (portal->b.x - portal->a.x) * t,
                           portal->a.y + (portal->b.y - portal->a.y) * t };

        if (fabs(t - 0.5) < best && RetreatClear(point, near, num_near))
        {
            best = fabs(t - 0.5);
            *at = point;
        }
    }

    return best < 1e30;
}

// Whether a spot is out of the sight of the monster (by its place in the
// list), or with `from_pack` of every one in the pack (MAX_PACK).
static boolean HiddenAt(int away, boolean from_pack, k_vec2_t at, double floor)
{
    int k;

    for (k = 0; k < (from_pack ? num_pack : 1); ++k)
    {
        const k_monster_t *from = &monsters[from_pack ? pack[k] : away];

        if (K_Sight_Check(from->at.x, from->at.y, from->z + from->height * 0.75, at.x, at.y,
                          floor, floor + PLAYER_HEIGHT))
        {
            return false;
        }
    }

    return true;
}

// Where to retreat to from a monster (by its place in the list): open floor
// (RETREAT_OPEN), or with `hide` a spot out of its sight (HIDE_REACH) - out
// of the sight of the whole pack with `from_pack` - the nearest cell's
// middle, walked to through open crossings (each at its point clear of the
// monsters that can come, CrossAt), none on a floor that hurts unless the
// player stands on one, nor by any monster (ClearOfAll), a hide's in sight
// of none near (UnseenNear), nor in a dead end (DeadEnd); the way there, the
// spot last.
static boolean FindRetreat(const player_t *player, int away, boolean hide, boolean from_pack,
                           k_vec2_t *points, int *num_points)
{
    const k_map_t *map = K_Map_Get();
    const k_graph_t *graph = K_Graph_Get();
    const k_monster_t *from = &monsters[away];
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    double reach = from_pack ? PACK_HIDE_REACH : hide ? HIDE_REACH : RETREAT_REACH;
    int start = K_Map_CellAt(me.x, me.y);
    int near[MAX_PUSHERS];
    int num_open = 0, num_near = 0, best = -1, cell, k, i;
    double best_score = 1e30;

    for (i = 0; i < num_monsters && num_near < MAX_PUSHERS; ++i)
    {
        if (monsters[i].awake && Kind(monsters[i].type)->cost > 0.0
         && monsters[i].distance < reach + RETREAT_CLEAR && Reaches(i))
        {
            near[num_near++] = i;
        }
    }

    if (start < 0 || graph->generation != map->generation)
    {
        return false;
    }

    GrowCover(map->num_cells);

    for (i = 0; i < map->num_cells; ++i)
    {
        cover_distance[i] = 1e30;
    }

    cover_distance[start] = 0.0;
    cover_entry[start] = me;
    cover_from[start] = -1;
    cover_open[num_open++] = start;

    while (num_open > 0)
    {
        int nearest = 0;
        const k_cell_t *c;
        double length;

        for (i = 1; i < num_open; ++i)
        {
            if (cover_distance[cover_open[i]] < cover_distance[cover_open[nearest]])
            {
                nearest = i;
            }
        }

        cell = cover_open[nearest];
        cover_open[nearest] = cover_open[--num_open];

        // No further one scores less than the best: its way is longer.
        if (cover_distance[cell] > reach || cover_distance[cell] > best_score)
        {
            break;
        }

        c = &map->cells[cell];
        length = cover_distance[cell] + Distance(cover_entry[cell], c->centroid);

        if (cell != start && length <= reach
         && (hide || Distance(c->centroid, from->at) >= from->distance + RETREAT_GAIN))
        {
            double floor = K_Map_CellFloor(cell);

            if (Steppable(c->centroid, floor, hurts, EDGE_MARGIN)
             && RetreatClear(c->centroid, near, num_near) && ClearOfAll(c->centroid)
             && (hide ? HiddenAt(away, from_pack, c->centroid, floor)
                        && UnseenNear(c->centroid, floor)
                      : K_Graph_Clearance(c->centroid, RETREAT_OPEN) >= RETREAT_OPEN))
            {
                double score = length + DUCK_SEEN * Exposure(c->centroid, floor);

                // Not in a dead end (DEAD_END_*): what presses follows.
                if (score < best_score
                 && !DeadEnd(cell, cover_from[cell], cover_entry[cell], hurts))
                {
                    best_score = score;
                    best = cell;
                }
            }
        }

        for (k = 0; k < graph->link_count[cell]; ++k)
        {
            const k_link_t *link = &graph->links[graph->first_link[cell] + k];
            const k_portal_t *portal = &graph->portals[link->portal];
            int next = link->neighbor;
            k_vec2_t entry;
            double distance;

            if (portal->jump >= 0 || !CrossAt(portal, near, num_near, &entry))
            {
                continue;
            }

            distance = cover_distance[cell] + Distance(cover_entry[cell], entry);

            if (distance >= cover_distance[next]
             || K_Graph_CanCross(link->portal, cell) != K_CROSS_OPEN
             || (!hurts && K_Map_FloorDamage(map->subsectors[map->cells[next].subsector].sector)
                           > 0.0))
            {
                continue;
            }

            if (cover_distance[next] >= 1e30)
            {
                cover_open[num_open++] = next;
            }

            cover_distance[next] = distance;
            cover_entry[next] = entry;
            cover_from[next] = cell;
        }
    }

    if (best < 0)
    {
        return false;
    }

    // The way back from the cell to the player's, then turned round.
    *num_points = 0;
    points[(*num_points)++] = map->cells[best].centroid;

    for (cell = best; cover_from[cell] >= 0 && *num_points < RETREAT_POINTS;
         cell = cover_from[cell])
    {
        points[(*num_points)++] = cover_entry[cell];
    }

    for (i = 0; i < *num_points / 2; ++i)
    {
        k_vec2_t swap = points[i];

        points[i] = points[*num_points - 1 - i];
        points[*num_points - 1 - i] = swap;
    }

    return true;
}

static void StopRetreat(const char *why)
{
    const mobj_t *mo = players[consoleplayer].mo;

    retreating = false;
    retreat_again = leveltime + RETREAT_AGAIN;
    hard_pressed = 0;
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "retreat over after %.1f s - %s",
          (double) (leveltime - retreat_since) / TICRATE, why);

    // Hidden from the pack: waiting for it here, the fight leashed to the
    // spot (PACK_LURK).
    if (retreat_pack)
    {
        pack_again = leveltime + PACK_AGAIN;

        if (battle && mo != NULL)
        {
            anchor.x = ToMap(mo->x);
            anchor.y = ToMap(mo->y);
            pack_lurk_until = leveltime + PACK_LURK;
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "waiting up to %d s for the pack to come round the "
                  "corner", PACK_LURK / TICRATE);
        }
    }
}

// Retreating to open floor when pressed hard (RETREAT_AFTER), or out of the
// sight of a hopeless monster kept off that sees the player (HIDE_REACH), or
// of the pack, outmatched with no cover in reach (PACK_LURK): begun, over,
// and the step along the way there, instead of the fight's own move -
// unless something flying would hit it.
static void UpdateRetreat(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    boolean standoff = battle && status.target < 0 && avoid >= 0;
    k_vec2_t to;
    double dx, dy, distance;

    hard_pressed = battle && presser >= 0 && press >= RETREAT_PRESS
                && !BitesOnly(monsters[presser].type)
                && K_Graph_Clearance(me, RETREAT_OPEN) < RETREAT_OPEN ? hard_pressed + 1 : 0;
    seen_tics = standoff && monsters[avoid].visible ? seen_tics + 1 : 0;
    pack_exposed = battle && outmatched && !peeking && !holding && status.target >= 0
                && num_pack > 0 ? pack_exposed + 1 : 0;

    if (retreating)
    {
        retreat_calm = (retreat_pack ? num_pack > 0 : retreat_hide ? seen_tics > 0 : presser >= 0)
                     ? 0 : retreat_calm + 1;

        if (!battle)
        {
            StopRetreat("the fight is over");
        }
        else if (K_Combat_Invulnerable())
        {
            StopRetreat("invulnerable");
        }
        else if (Distance(me, retreat_points[retreat_num_points - 1]) < RETREAT_NEAR)
        {
            StopRetreat(retreat_pack ? "out of the pack's sight"
                        : retreat_hide ? "out of its sight" : "on open floor");
        }
        else if (retreat_calm >= RETREAT_CALM)
        {
            StopRetreat(retreat_pack ? "out of the pack's sight"
                        : retreat_hide ? "out of its sight" : "nothing presses now");
        }
        else if (leveltime - retreat_since >= RETREAT_MOST)
        {
            StopRetreat("retreated long enough");
        }
    }
    else if (leveltime >= retreat_again && !bfg_pending && !K_Combat_Invulnerable()
          && (seen_tics >= RETREAT_AFTER || hard_pressed >= RETREAT_AFTER
              || (pack_exposed >= RETREAT_AFTER && leveltime >= pack_again)))
    {
        boolean hide = seen_tics >= RETREAT_AFTER;
        boolean from_pack = !hide && pack_exposed >= RETREAT_AFTER && leveltime >= pack_again;
        int away = hide ? avoid : from_pack ? status.target : presser;
        boolean found = FindRetreat(player, away, hide || from_pack, from_pack, retreat_points,
                                    &retreat_num_points);

        // No spot out of its sight, or the pack's: logged once for that
        // monster (the pack's: for the target), and looked for again in a
        // while; to open floor meanwhile, if pressed hard.
        if (!found && (hide || from_pack) && monster_mobjs[away] != hide_none_mo)
        {
            hide_none_mo = monster_mobjs[away];
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "no spot out of the %s's sight within %.0f - %s",
                  from_pack ? "pack" : monsters[away].name,
                  from_pack ? PACK_HIDE_REACH : HIDE_REACH,
                  from_pack ? "fought where the player is" : "kept off where the player is");
        }

        if (!found && from_pack)
        {
            pack_again = leveltime + RETREAT_LOOK;
            from_pack = false;
            away = presser;
            found = hard_pressed >= RETREAT_AFTER
                 && FindRetreat(player, away, false, false, retreat_points, &retreat_num_points);
        }

        if (found)
        {
            k_vec2_t spot = retreat_points[retreat_num_points - 1];

            retreating = true;
            retreat_hide = hide || from_pack;
            retreat_pack = from_pack;
            retreat_next = 0;
            retreat_since = leveltime;
            retreat_calm = 0;

            if (from_pack)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "hiding from the pack - %d monsters, no cover in "
                      "reach - to a spot out of their sight at (%.0f,%.0f), %.0f units%s",
                      num_pack, spot.x, spot.y, Distance(me, spot),
                      retreat_num_points > 1 ? ", round a corner" : "");
            }
            else
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s the %s, %.0f units off - to %s at (%.0f,%.0f), "
                      "%.0f units%s", hide ? "hiding from" : "retreating from", monsters[away].name,
                      monsters[away].distance, hide ? "a spot out of its sight" : "open floor",
                      spot.x, spot.y, Distance(me, spot),
                      retreat_num_points > 1 ? ", round a corner" : "");
            }
        }
        else if (hide || hard_pressed >= RETREAT_AFTER)
        {
            retreat_again = leveltime + RETREAT_LOOK;
        }
    }

    if (!retreating)
    {
        return;
    }

    while (retreat_next < retreat_num_points - 1
        && Distance(me, retreat_points[retreat_next]) < DUCK_WAYPOINT)
    {
        ++retreat_next;
    }

    to = retreat_points[retreat_next];
    dx = to.x - me.x;
    dy = to.y - me.y;
    distance = sqrt(dx * dx + dy * dy);

    if (distance > 1e-6)
    {
        double floor = ToMap(player->mo->floorz);
        boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
        double vx = dx / distance * DODGE_SPEED, vy = dy / distance * DODGE_SPEED;
        double face = 0.0;

        if (status.target >= 0)
        {
            face = atan2(monsters[status.target].at.y - me.y, monsters[status.target].at.x - me.x);
        }

        if (K_Threat_Count() == 0
         || MoveCost(me, vx, vy, status.target >= 0 ? &face : NULL, floor, hurts, EDGE_MARGIN,
                     NULL) < DODGE_MIN)
        {
            move.x = vx;
            move.y = vy;
        }
    }
}

// The nearest shot barrel about to go off whose blast could reach the
// player (a dead barrel is a quarter of its height), or -1.
static int PendingBlast(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double eye = ToMap(player->mo->z) + ToMap(player->mo->height) * 0.75;
    int best = -1, i;

    for (i = 0; i < num_barrels; ++i)
    {
        if (!barrels[i].live && AxisDistance(me, barrels[i].at) < BLAST_SAFE
         && (best < 0 || AxisDistance(me, barrels[i].at) < AxisDistance(me, barrels[best].at))
         && K_Sight_Check(me.x, me.y, eye, barrels[i].at.x, barrels[i].at.y, barrels[i].z,
                          barrels[i].z + BLAST_HEIGHT))
        {
            best = i;
        }
    }

    return best;
}

// The nearest primed barrel whose blast could reach the player, that an
// awake monster can see, not stepped away from for PRIMED_DODGE_TICS
// already; or -1.
static int PrimedNear(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double eye = ToMap(player->mo->z) + ToMap(player->mo->height) * 0.75;
    int best = -1, i, k;

    for (i = 0; i < num_barrels; ++i)
    {
        if (!Primed(&barrels[i]) || AxisDistance(me, barrels[i].at) >= BLAST_SAFE
         || (barrels[i].mo == primed_mo && primed_tics >= PRIMED_DODGE_TICS)
         || (best >= 0 && AxisDistance(me, barrels[i].at) >= AxisDistance(me, barrels[best].at))
         || !K_Sight_Check(me.x, me.y, eye, barrels[i].at.x, barrels[i].at.y, barrels[i].z,
                           barrels[i].z + BLAST_HEIGHT))
        {
            continue;
        }

        for (k = 0; k < num_monsters; ++k)
        {
            if (monsters[k].awake && Kind(monsters[k].type)->cost > 0.0
             && Distance(monsters[k].at, barrels[i].at) < TRAP_SEEN
             && K_Sight_Things(monster_mobjs[k], barrels[i].mo))
            {
                best = i;
                break;
            }
        }
    }

    return best;
}

// The monster that hurt the player in the last BLOW_HOLD tics from within
// BLOW_REACH (BLOW_SAFE once stepping away from it) where the shots cannot
// find it; else the nearest one there, awake, in sight, not fighting
// another, whose blows would reach the player (WayClear) - and once
// stepping away from one, that one while it is within BLOW_SAFE and the
// shots cannot find it (Doom II MAP06: a spectre in and out of sight, or
// of reach, the step away begun and over ten times in 0.7 s); or -1, and
// while blows are left to the route (BLOW_NOWHERE).
static int BlowFrom(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double reach = dodging_blow ? BLOW_SAFE : BLOW_REACH;
    int best = -1, i;

    if (leveltime < nowhere_until)
    {
        return -1;
    }

    if (dodging_blow)
    {
        i = IndexOf(blow_mo);

        if (i >= 0 && !monsters[i].shootable && monsters[i].distance < BLOW_SAFE)
        {
            return i;
        }
    }

    if (leveltime - hurt_tic <= BLOW_HOLD)
    {
        i = IndexOf(player->attacker);

        if (i >= 0 && !monsters[i].shootable && monsters[i].distance < reach)
        {
            return i;
        }
    }

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (monster->awake && monster->visible && !monster->shootable && !monster->infighting
         && monster->distance < reach && monster_mobjs[i]->info->meleestate != S_NULL
         && (best < 0 || monster->distance < monsters[best].distance)
         && WayClear(monster, monster_mobjs[i], me, true))
        {
            best = i;
        }
    }

    return best;
}

static void StopDodge(void)
{
    if (dodging)
    {
        dodging = false;
        dodging_blow = false;
        dodging_primed = false;
        dodging_missile = false;
        move.x = move.y = 0.0;

        if (!holding && !ducking && !wary_waiting)
        {
            K_Nav_Pause(0);
        }
    }
}

static void StopMissileDodge(void)
{
    if (dodging_missile)
    {
        StopDodge();
    }
}

// Out of a fight, out of the way of what flies at the player or is about
// to (k_threat.h): the way the route takes it, or standing, against the
// others (DodgeWay). Riding a lift, about on it, the ride going on (Doom II
// MAP20: stood still on one 256 by 128, the Cyberdemon's rockets took 1115
// health in 30 runs).
static void DodgeMissiles(const player_t *player)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    boolean walking = nav->state == K_NAV_DRIVING && !K_Nav_Waiting() && K_Nav_CanPause()
                   && path != NULL && nav->target < path->num_points && !holding && !ducking
                   && !wary_waiting;
    boolean riding = K_Nav_Waiting() && nav->action == K_ACTION_RIDE && !holding && !ducking;
    boolean standing = !walking && (K_Nav_CanPause()
                                    || (K_Nav_Waiting()
                                        && (riding || nav->action != K_ACTION_RIDE)));
    k_vec2_t velocity = { 0.0, 0.0 };
    k_threathit_t hit;
    boolean on_way;
    int best;

    if (K_Threat_Count() == 0 || (!walking && !standing))
    {
        StopMissileDodge();
        return;
    }

    if (walking && Distance(me, path->points[nav->target]) > 1e-6)
    {
        double length = Distance(me, path->points[nav->target]);

        velocity.x = (path->points[nav->target].x - me.x) / length * K_Nav_Tuning()->max_speed;
        velocity.y = (path->points[nav->target].y - me.y) / length * K_Nav_Tuning()->max_speed;
    }

    riding_sector = riding ? (int) (player->mo->subsector->sector - sectors) : -1;
    best = DodgeWay(player, velocity, walking, dodging_missile ? missile_way : -1, &hit, &on_way);
    on_way |= riding;
    riding_sector = -1;

    if (best < 0)
    {
        StopMissileDodge();
        return;
    }

    if (!dodging_missile || missile_on_way != on_way)
    {
        if (on_way)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "sidestepping the %s - %s",
                  hit.name != NULL ? hit.name : "projectile",
                  riding ? "on the lift still" : "on the way still");
        }
        else
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "stepping out of the way of the %s%s - the route "
                  "waits", hit.name != NULL ? hit.name : "projectile",
                  hit.lethal ? ", a hit could kill" : "");
        }

        status.dodges += !dodging_missile;

        if (!dodging_missile)
        {
            FireOnHold(hit.by, hit.mo, me);
        }
    }

    dodging = true;
    dodging_missile = true;
    missile_way = best;
    missile_on_way = on_way;
    K_Nav_Pause(!on_way);
    move.x = cos(best * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED;
    move.y = sin(best * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED;
}

// Out of a fight, away from a blast about to go off (or a primed barrel a
// monster can see), or from blows the shots cannot answer: the route waits
// while the player steps the walkable
// way that gets furthest from it - over no trip (Trips), but from a blast
// about to go off. A blow is stepped away from even at a door
// or lift (the action is begun again after), but only if some way is
// walkable: a lift going down rides on. In battle the strafing keeps away
// from barrels (ChooseMove). With none of these, out of the way of
// projectiles (DodgeMissiles).
static void UpdateDodge(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double floor = ToMap(player->mo->floorz);
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    double edge = SDL_min(EDGE_MARGIN, K_Graph_DropDistance(me, floor, EDGE_MARGIN));
    int blast, primed, blow;
    k_vec2_t from, way = { 0.0, 0.0 };
    double best = -1.0;
    int k;

    if (battle)
    {
        dodging = false;
        dodging_blow = false;
        dodging_primed = false;
        dodging_missile = false;
        return;
    }

    blast = PendingBlast(player);
    primed = blast < 0 && !minefield ? PrimedNear(player) : -1;

    // Among barrels: on, but not nearer to one going off - where the player
    // is when it does is what counts (MINE_RUN).
    if (blast >= 0 && minefield)
    {
        double off = AxisDistance(me, barrels[blast].at);
        int tics = SDL_max(TicsUntil(barrels[blast].mo, (actionf_v) A_Explode), 0);

        if (AxisDistance(RouteAhead(me, MOVE_LOOK), barrels[blast].at) >= off
         || AxisDistance(RouteAhead(me, tics * MINE_RUN), barrels[blast].at)
            >= SDL_min(BLAST_SAFE, off + tics * MINE_TURN))
        {
            blast = -1;
        }
    }

    blow = blast < 0 && primed < 0 ? BlowFrom(player) : -1;

    if (blast < 0 && primed < 0 && blow < 0)
    {
        if (!dodging_missile)
        {
            StopDodge();
        }

        DodgeMissiles(player);
        return;
    }

    if (!dodging && !K_Nav_CanPause() && !(blow >= 0 && K_Nav_Waiting()))
    {
        return;
    }

    // A primed barrel: stepped away from as one going off, for a while.
    if (primed >= 0)
    {
        if (barrels[primed].mo != primed_mo)
        {
            primed_mo = barrels[primed].mo;
            primed_tics = 0;
        }

        ++primed_tics;
        blast = primed;
    }

    from = blast >= 0 ? barrels[blast].at : monsters[blow].at;
    blow_mo = blast >= 0 ? NULL : monster_mobjs[blow];
    FindTrips(me, MOVE_LOOK + PLAYER_RADIUS);

    for (k = 0; k < MOVE_WAYS; ++k)
    {
        double angle = k * 2.0 * K_PI / MOVE_WAYS;
        double ux = cos(angle), uy = sin(angle);
        k_vec2_t near = { me.x + ux * MOVE_LOOK * 0.5, me.y + uy * MOVE_LOOK * 0.5 };
        k_vec2_t far = { me.x + ux * MOVE_LOOK, me.y + uy * MOVE_LOOK };
        double away = blast >= 0 ? AxisDistance(far, from) : Distance(far, from);

        if (away > best && Steppable(near, floor, hurts, edge)
         && Steppable(far, floor, hurts, edge)
         && ((blast >= 0 && primed < 0) || !Trips(me, far)))
        {
            best = away;
            way.x = ux;
            way.y = uy;
        }
    }

    if ((blast < 0 || primed >= 0) && best < 0.0)
    {
        if (blast < 0)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "no way to step away from the %s, %.0f units off - "
                  "on along the route for %.0f s", monsters[blow].name, monsters[blow].distance,
                  (double) BLOW_NOWHERE / TICRATE);
            nowhere_until = leveltime + BLOW_NOWHERE;
        }

        StopDodge();
        return;
    }

    // A blow: no way further from it, or stepped away from long enough.
    if (blast < 0 && (best < Distance(me, from) + BLOW_GAIN
                      || (dodging && dodging_blow && leveltime - blow_since >= BLOW_MOST)))
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "%s the %s, %.0f units off - on along the route for %.0f s",
              best < Distance(me, from) + BLOW_GAIN ? "no way further from"
                                                    : "stepped away long enough from",
              monsters[blow].name, monsters[blow].distance, (double) BLOW_NOWHERE / TICRATE);
        nowhere_until = leveltime + BLOW_NOWHERE;
        StopDodge();
        return;
    }

    if (!dodging || dodging_missile || dodging_blow != (blast < 0)
     || dodging_primed != (primed >= 0))
    {
        if (primed >= 0)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "stepping away from the barrel at (%.0f,%.0f) - "
                  "hit already, a monster in sight of it; the route waits", from.x, from.y);
        }
        else if (blast >= 0)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "stepping away from the barrel at (%.0f,%.0f) "
                  "about to go off - the route waits", from.x, from.y);
        }
        else
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "stepping away from the %s at (%.0f,%.0f), "
                  "%.0f units off - %s where the shots cannot find it; the route waits",
                  monsters[blow].name, from.x, from.y, monsters[blow].distance,
                  monster_mobjs[blow] == player->attacker && leveltime - hurt_tic <= BLOW_HOLD
                  ? "it hurts the player" : "its blows would reach the player");
        }

        dodging = true;
        dodging_blow = blast < 0;
        dodging_primed = primed >= 0;
        dodging_missile = false;
        blow_since = leveltime;
        K_Nav_Pause(1);
    }

    move.x = way.x * DODGE_SPEED;
    move.y = way.y * DODGE_SPEED;
}

// What is at stake in an area for holding: the monsters inside it, those
// that could come out (k_area.h: inside, the asleep at half). Not those
// elsewhere that could see into it: waiting does not bring them (E1M8: a
// hold short of an empty area, 66 of danger from monsters away from it).
// Nor those left alone as hopeless (LeftAlone), never fought: waiting only
// lets them come, creeping walks up to them, and a run for an item through
// their area is a run past them (the user, E2M8: the pistol only, the
// rocket launcher's way through the Cyberdemon's area - held short of it
// three times, "letting them come", the run "fought for, not run for",
// and then crept in at 3 a tic, into a rocket).
static double AreaRisk(int area)
{
    double risk = K_Area_Get()->areas[area].inside;
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (LeftAlone(i) && Kind(monsters[i].type)->cost > 0.0
         && K_Area_Of(K_Map_CellAt(monsters[i].at.x, monsters[i].at.y)) == area)
        {
            risk -= Kind(monsters[i].type)->cost * (monsters[i].awake ? 1.0 : 0.5);
        }
    }

    return risk;
}

// Whether a boss - the Cyberdemon, the spider mastermind - is alive inside
// the area, awake or not.
static boolean BossInside(int area)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if ((monsters[i].type == MT_CYBORG || monsters[i].type == MT_SPIDER)
         && monsters[i].health > 0
         && K_Area_Of(K_Map_CellAt(monsters[i].at.x, monsters[i].at.y)) == area)
        {
            return true;
        }
    }

    return false;
}

// Where the route ahead goes into an area that is not safe, with HOLD_RISK
// at stake, within `reach` along it from me, no lift before it that is not
// down, through a narrow way - a door or lift, a narrow opening, not just on
// over open floor (K_Area_OpenFloor) - passing over area `except`, and with
// `only` not -1 over all others: the area, the point it goes in at, and that
// point's index; -1 if none. *shut tells whether a door before it is shut,
// or closing; one rising, or open at the top, is as good as open. None at or
// past an area with a boss inside (BossInside; the user, E2M8: "never creep
// toward a boss" - held short of the Cyberdemon's area three times, crept
// in, and stood in its rockets): no hold brings it to a door, and its fight
// has spots of its own.
static int UnsafeAhead(k_vec2_t me, double reach, int except, int only, k_vec2_t *at,
                       int *point, boolean *shut)
{
    const k_map_t *map = K_Map_Get();
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    const k_areamap_t *areas = K_Area_Get();
    k_vec2_t from = me;
    double along = 0.0;
    int i, k, was = -1, crossed;
    boolean narrow = false;

    *shut = false;

    if (path == NULL || nav->state != K_NAV_DRIVING)
    {
        return -1;
    }

    crossed = SDL_max(nav->route_cell, 0);

    // Leg i runs from point i in route cell leg_cells[i].
    for (i = SDL_max(nav->target, 1); i < path->num_points - 1; ++i)
    {
        int r = path->leg_cells[i];
        int area = K_Area_Of(path->cells[r]);

        along += Distance(from, path->points[i]);
        from = path->points[i];

        if (along > reach)
        {
            return -1;
        }

        // The crossings on to it from the player's route cell: portal k
        // leads from route cell k to k + 1.
        for (k = crossed; k < r && k < path->num_cells - 1; ++k)
        {
            narrow |= !K_Area_OpenFloor(path->portals[k]);
        }

        crossed = SDL_max(crossed, r);

        if (area < 0 || r == was)
        {
            continue;
        }

        was = r;

        if (BossInside(area))
        {
            return -1;
        }

        if (areas->areas[area].passage)
        {
            k_crossing_t crossing = r > 0
                                  ? K_Graph_CanCross(path->portals[r - 1], path->cells[r - 1])
                                  : K_CROSS_OPEN;

            if (crossing == K_CROSS_DOOR)
            {
                k_mover_t mover = K_Graph_SectorMover(
                    map->subsectors[map->cells[path->cells[r]].subsector].sector);

                *shut |= mover != K_MOVER_UP && mover != K_MOVER_WAITING;
            }
            else if (crossing != K_CROSS_OPEN)
            {
                return -1;
            }

            continue;
        }

        if (narrow && area != except && (only < 0 || area == only)
         && !K_Area_Safe(area) && AreaRisk(area) >= HOLD_RISK
         && !(area == hold_skip_area && leveltime < hold_skip_until))
        {
            *at = path->points[i];
            *point = i;
            return area;
        }
    }

    return -1;
}

// Whether the floor at a point hurts.
static boolean FloorHurts(k_vec2_t at)
{
    const k_map_t *map = K_Map_Get();
    int cell = K_Map_CellAt(at.x, at.y);

    return cell >= 0
        && K_Map_FloorDamage(map->subsectors[map->cells[cell].subsector].sector) > 0.0;
}

// Where to stand while holding: HOLD_BACK short of route point `point`
// along the route, further back out of a door's or lift's cells (up to
// HOLD_BACK_MOST); past the route's start, straight on back away from the
// way in, as far as the player could stand, in HOLD_STEP steps (Doom II
// MAP14: a route planned at the blue door had the spot 16 units off it).
// *ahead gets the first route point on from the spot. Returns false if the
// player could not stand there - or with `hurts` false, not without a floor
// that hurts.
static boolean HoldSpot(int point, double floor, boolean hurts, k_vec2_t *spot, int *ahead)
{
    const k_path_t *path = K_Nav_GetPath();
    const k_areamap_t *areas = K_Area_Get();
    k_vec2_t at = path->points[point];
    double left = HOLD_BACK, back = 0.0, dx, dy, length;
    int i = point;

    while (i > 0)
    {
        k_vec2_t before = path->points[i - 1];
        double length = Distance(at, before);
        int area;

        if (length < left)
        {
            left -= length;
            back += length;
            at = before;
            --i;
            continue;
        }

        at.x += (before.x - at.x) * left / SDL_max(length, 1e-6);
        at.y += (before.y - at.y) * left / SDL_max(length, 1e-6);
        back += left;
        area = K_Area_Of(K_Map_CellAt(at.x, at.y));

        if (area < 0 || !areas->areas[area].passage || back >= HOLD_BACK_MOST)
        {
            break;
        }

        left = 32.0;
    }

    dx = at.x - path->points[point].x;
    dy = at.y - path->points[point].y;
    length = sqrt(dx * dx + dy * dy);

    while (i == 0 && length > 1e-6 && back < HOLD_BACK_MOST)
    {
        int area = K_Area_Of(K_Map_CellAt(at.x, at.y));
        k_vec2_t next = { at.x + dx / length * HOLD_STEP, at.y + dy / length * HOLD_STEP };

        if ((left <= 0.0 && area >= 0 && !areas->areas[area].passage)
         || !Steppable(next, floor, hurts, EDGE_MARGIN))
        {
            break;
        }

        at = next;
        left -= HOLD_STEP;
        back += HOLD_STEP;
    }

    *spot = at;
    *ahead = i;
    return Steppable(at, floor, hurts, EDGE_MARGIN);
}

// Whether creeping stops short of route point k: the leg to it is no walk
// (a jump, a teleport), or crosses what no slow step should: a crossing
// that is not open but for a door (a jump, a crusher), or a walk-over line
// that does something (the user: creeping into a jump, and failing it;
// E2M4: crept over line 1113, which set the yellow key's crusher going,
// and caught under it).
static boolean CreepStops(const k_path_t *path, int k)
{
    int r;

    if (path->legs[k - 1] != K_LEG_WALK)
    {
        return true;
    }

    for (r = path->leg_cells[k - 1]; r < path->leg_cells[k] && r < path->num_cells - 1; ++r)
    {
        const k_portal_t *portal = &K_Graph_Get()->portals[path->portals[r]];
        k_crossing_t crossing = K_Graph_CanCross(path->portals[r], path->cells[r]);

        if ((crossing != K_CROSS_OPEN && crossing != K_CROSS_DOOR)
         || (portal->line >= 0 && K_Specials_WalkOver(K_Specials_LineSpecial(portal->line))))
        {
            return true;
        }
    }

    return false;
}

// The way creeping goes (creep_points): from the spot along the route from
// route point `ahead`, the first on from it, past route point `point` to
// CREEP_PAST beyond it, where it ends (returned) - round the corners the
// route turns there (E1M3: straight from the spot to the end, the spot
// crept through a corner's walls, the player stood against them, too far
// from it to creep on, until HOLD_MOST was up) - and CREEP_SHORT short of
// where it stops (CreepStops).
static k_vec2_t CreepWay(k_vec2_t spot, int ahead, int point)
{
    const k_path_t *path = K_Nav_GetPath();
    k_vec2_t at = spot;
    double past = -1.0;     // left past `point`, once there
    int k;

    creep_num_points = 0;
    creep_next = 0;

    for (k = ahead; k < path->num_points && creep_num_points < CREEP_POINTS; ++k)
    {
        k_vec2_t next = path->points[k];
        double length = Distance(at, next);

        if (k > 0 && CreepStops(path, k))
        {
            double back = SDL_min(CREEP_SHORT, length);

            next.x += (at.x - next.x) * back / SDL_max(length, 1e-6);
            next.y += (at.y - next.y) * back / SDL_max(length, 1e-6);
            creep_points[creep_num_points++] = next;
            break;
        }

        if (past >= 0.0 && length >= past)
        {
            at.x += (next.x - at.x) * past / SDL_max(length, 1e-6);
            at.y += (next.y - at.y) * past / SDL_max(length, 1e-6);
            creep_points[creep_num_points++] = at;
            break;
        }

        if (past >= 0.0)
        {
            past -= length;
        }

        at = next;
        creep_points[creep_num_points++] = at;

        if (k == point)
        {
            past = CREEP_PAST;
        }
    }

    return creep_num_points > 0 ? creep_points[creep_num_points - 1] : spot;
}

// What is left of the creeping: from the spot along its way to the end.
static double CreepLeft(void)
{
    k_vec2_t at = hold_spot;
    double left = 0.0;
    int i;

    for (i = creep_next; i < creep_num_points; ++i)
    {
        left += Distance(at, creep_points[i]);
        at = creep_points[i];
    }

    return left;
}

// Where the player looks while holding with nothing to shoot: the way in,
// the first point of the creeping's way CREEP_LOOK on from the spot - round
// a corner, the corner - else its end.
static k_vec2_t CreepLook(void)
{
    int i;

    for (i = creep_next; i < creep_num_points; ++i)
    {
        if (Distance(hold_spot, creep_points[i]) >= CREEP_LOOK)
        {
            return creep_points[i];
        }
    }

    return hold_end;
}

static void StopHold(const char *why)
{
    if (!holding)
    {
        return;
    }

    holding = false;
    status.holding = false;

    if (why != NULL)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "on into area %d after holding %.1f s - %s", hold_area,
              (double) (leveltime - hold_since) / TICRATE, why);
    }

    if (!battle && !dodging && !ducking)
    {
        move.x = move.y = 0.0;
        K_Nav_Pause(0);
    }
}

// Holding short of an area that is not safe (HOLD_AHEAD): begun, kept or
// over; and, out of a fight and dodging, back to the spot.
static void UpdateHold(const player_t *player)
{
    const k_areamap_t *areas = K_Area_Get();
    double floor = ToMap(player->mo->floorz);
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) }, at = me, spot;
    int here = K_Area_Of(K_Map_CellAt(me.x, me.y));
    int area = -1, point = -1, ahead = -1;
    boolean shut = false;

    // Begun from an area with no monsters inside, whatever those ahead see
    // of it, in a fight or not (Doom II MAP14: begun from a safe area only,
    // none began at a door with monsters behind it - shut, it was opened
    // first; opening, the nav was busy; open, they saw the player's area),
    // a door on the way pressed and rising, the player backing off as it
    // opens; kept whatever the monsters it let come make of it, wherever
    // the fight takes the player meanwhile - from the spot, which stands
    // further back than where the hold began, or creeps on (MAP02: a hold
    // begun 500 off the way in was over the next tic as more than
    // HOLD_AHEAD from the spot, and begun again, tic after tic) - its own
    // area judged only, not another before it on the way (Doom II MAP14: a
    // shotgun guy stepping to and fro over the border of the area before it
    // swapped holds between the two, 190 units apart, every few tics).
    // Never short of where a telefrag lands, nor begun invulnerable.
    if (holding && !escape)
    {
        area = UnsafeAhead(hold_spot, HOLD_AHEAD + HOLD_BACK_MOST + CREEP_PAST,
                           telefrag_on ? telefrag_area : -1, hold_area, &at, &point, &shut);
    }
    else if (!holding && !escape && !bold && here >= 0
          && (areas->areas[here].monsters == 0 || areas->areas[here].passage)
          && !dodging && K_Nav_CanPause() && !OnIsland(K_Map_CellAt(me.x, me.y))
          && (!K_Nav_Waiting() || K_Nav_GetStatus()->action == K_ACTION_DOOR))
    {
        area = UnsafeAhead(me, HOLD_START, telefrag_on ? telefrag_area : -1, -1, &at, &point,
                           &shut);
    }

    if (holding)
    {
        double left = CreepLeft();

        // A far target, or one that cannot come, shot at on the way, holds
        // no creeping up - once judged (SIGHTED_TICS); the player at the
        // spot (MAP04: the spot crept off before the player got to it).
        hold_quiet = !battle && Distance(me, hold_spot) < HOLD_AT
                  && (status.target < 0 || (sighted >= SIGHTED_TICS && !WorthFighting()))
                   ? hold_quiet + 1 : 0;

        // Coming no nearer to the spot, out of a fight (HOLD_STALL).
        if (battle || dodging || ducking || Distance(me, hold_spot) < HOLD_AT)
        {
            hold_nearest = 1.0e9;
            hold_stall = 0;
        }
        else if (Distance(me, hold_spot) < hold_nearest - 1.0)
        {
            hold_nearest = Distance(me, hold_spot);
            hold_stall = 0;
        }
        else
        {
            ++hold_stall;
        }

        if (area != hold_area)
        {
            StopHold(BossInside(hold_area) ? "a boss inside, never held short of"
                     : K_Area_Safe(hold_area) || AreaRisk(hold_area) < HOLD_RISK
                     ? "it is safe now" : escape ? escape_why : "the way changed");
        }
        else if (shut)
        {
            hold_shut_area = hold_area;
            hold_shut_since = hold_since;
            hold_shut_until = leveltime + HOLD_SKIP;
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "holding short of area %d, the door shut after %.1f s "
                  "- opening it again, to hold again", hold_area,
                  (double) (leveltime - hold_since) / TICRATE);
            StopHold(NULL);
        }
        else if ((left < 1.0 && hold_quiet >= CREEP_WAIT) || leveltime - hold_since >= HOLD_MOST
              || hold_stall >= HOLD_STALL || hold_fire >= HOLD_FIRE)
        {
            hold_skip_area = hold_area;
            hold_skip_until = leveltime + HOLD_SKIP;
            StopHold(hold_fire >= HOLD_FIRE ? "under fire from monsters waiting does not bring "
                                              "(outside it, or that cannot come)"
                     : hold_stall >= HOLD_STALL ? "the spot is out of reach"
                     : left < 1.0 ? "crept in, nothing came, nothing worth fighting"
                     : "held long enough");
        }
        else if (hold_quiet >= CREEP_WAIT)
        {
            // Creeping on along its way, slowly - never onto a floor that
            // hurts: the creeping ends short of it, and the route crosses
            // it.
            double step = CREEP_SPEED;
            k_vec2_t next = hold_spot;
            int k = creep_next;

            while (k < creep_num_points && step > 0.0)
            {
                double length = Distance(next, creep_points[k]);

                if (length <= step)
                {
                    step -= length;
                    next = creep_points[k++];
                }
                else
                {
                    next.x += (creep_points[k].x - next.x) * step / length;
                    next.y += (creep_points[k].y - next.y) * step / length;
                    step = 0.0;
                }
            }

            if (!hold_crept)
            {
                hold_crept = true;
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "nothing worth fighting for %.1f s - creeping on "
                      "into area %d", (double) CREEP_WAIT / TICRATE, hold_area);
            }

            if (FloorHurts(next))
            {
                hold_end = hold_spot;
                creep_next = creep_num_points;
            }
            else
            {
                hold_spot = next;
                creep_next = k;
            }
        }
    }
    else if (area >= 0 && !shut && HoldSpot(point, floor, false, &spot, &ahead))
    {
        holding = true;
        status.holding = true;
        hold_area = area;
        hold_spot = spot;
        hold_end = CreepWay(spot, ahead, point);
        hold_since = area == hold_shut_area && leveltime < hold_shut_until
                   ? hold_shut_since : leveltime;
        hold_quiet = 0;
        hold_crept = false;
        hold_fire = 0;
        hold_fire_what = NULL;
        hold_nearest = 1.0e9;
        hold_stall = 0;
        hold_shut_area = -1;
        K_Nav_Pause(1);
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "holding at (%.0f,%.0f), short of area %d - %d monsters "
              "inside (%d awake), danger %.0f: letting them come", spot.x, spot.y, area,
              areas->areas[area].monsters, areas->areas[area].awake, areas->areas[area].danger);
    }

    status.hold_area = holding ? hold_area : -1;
    status.hold_spot = hold_spot;
    status.hold_end = hold_end;
    status.creeping = holding && hold_quiet >= CREEP_WAIT && CreepLeft() >= 1.0;

    if (holding && !battle && !dodging)
    {
        double dx = hold_spot.x - me.x, dy = hold_spot.y - me.y;
        double distance = sqrt(dx * dx + dy * dy);
        double speed = SDL_min(HOLD_SPEED, distance * HOLD_GAIN);

        move.x = distance > HOLD_NEAR ? dx / distance * speed : 0.0;
        move.y = distance > HOLD_NEAR ? dy / distance * speed : 0.0;
    }
}

// A ledge on the route ahead (LEDGE_*): within `start` of me along the
// route, LEDGE_LENGTH long or more, walked legs only, the player's own spot
// with room to step aside. Its points, every LEDGE_STEP, and their floors go
// to `samples`, `floors` (up to LEDGE_SAMPLES); returns how many, 0 if none.
static int FindLedge(k_vec2_t me, double floor, double start, k_vec2_t *samples, double *floors)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    k_vec2_t from = me;
    double along = 0.0, begun = -1.0;
    int num_samples = 0, i;

    if (path == NULL || nav->state != K_NAV_DRIVING
     || K_Graph_DropDistance(me, floor, LEDGE_NARROW) < LEDGE_NARROW)
    {
        return 0;
    }

    for (i = SDL_max(nav->target, 1); i < path->num_points && along < LEDGE_LOOK; ++i)
    {
        k_vec2_t to = path->points[i];
        double length = Distance(from, to), d;

        if (path->legs[i - 1] != K_LEG_WALK)
        {
            break;
        }

        for (d = LEDGE_STEP - fmod(along, LEDGE_STEP); d <= length && along + d < LEDGE_LOOK;
             d += LEDGE_STEP)
        {
            k_vec2_t p = { from.x + (to.x - from.x) * d / SDL_max(length, 1e-6),
                           from.y + (to.y - from.y) * d / SDL_max(length, 1e-6) };
            int cell = K_Map_CellAt(p.x, p.y);
            double f = cell >= 0 ? K_Map_CellFloor(cell) : floor;
            boolean narrow = cell >= 0 && K_Graph_DropDistance(p, f, LEDGE_NARROW) < LEDGE_NARROW;

            if (narrow && begun < 0.0)
            {
                if (along + d > start)
                {
                    return 0;
                }

                begun = along + d;
            }

            if (begun >= 0.0 && !narrow)
            {
                break;
            }

            if (begun >= 0.0 && num_samples < LEDGE_SAMPLES)
            {
                samples[num_samples] = p;
                floors[num_samples++] = f;
            }
        }

        if (begun >= 0.0 && d <= length)
        {
            break;
        }

        along += length;
        from = to;
    }

    return begun >= 0.0 && (num_samples - 1) * LEDGE_STEP >= LEDGE_LENGTH ? num_samples : 0;
}

// What the awake monsters that shoot and see a ledge's first, middle or last
// point would cost (their fights').
static double LedgeRisk(const k_vec2_t *samples, const double *floors, int num_samples)
{
    double risk = 0.0;
    int i, k;

    for (i = 0; i < num_monsters && num_samples > 0; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double eye = monster->z + monster->height * 0.75;

        if (!monster->awake || monster->infighting || BitesOnly(monster->type)
         || Kind(monster->type)->cost <= 0.0 || monster->distance > TARGET_REACH)
        {
            continue;
        }

        for (k = 0; k < 3; ++k)
        {
            int s = k == 0 ? 0 : k == 1 ? num_samples / 2 : num_samples - 1;

            if (K_Sight_Check(monster->at.x, monster->at.y, eye, samples[s].x, samples[s].y,
                              floors[s], floors[s] + PLAYER_HEIGHT))
            {
                risk += Kind(monster->type)->cost;
                break;
            }
        }
    }

    return risk;
}

// How far a point is from the segment a-b.
static double SegmentDistance(k_vec2_t a, k_vec2_t b, k_vec2_t p)
{
    double dx = b.x - a.x, dy = b.y - a.y;
    double length2 = dx * dx + dy * dy;
    double t = length2 > 1e-12 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / length2 : 0.0;
    k_vec2_t on;

    t = SDL_max(0.0, SDL_min(t, 1.0));
    on.x = a.x + dx * t;
    on.y = a.y + dy * t;
    return Distance(on, p);
}

// Whether the route still goes over the ledge held short of: a leg ahead,
// within LEDGE_START + LEDGE_LOOK along it, passing within LEDGE_STEP of
// where it begins.
static boolean RouteOverLedge(k_vec2_t me)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    k_vec2_t from = me;
    double along = 0.0;
    int i;

    if (path == NULL || nav->state != K_NAV_DRIVING)
    {
        return false;
    }

    for (i = SDL_max(nav->target, 1); i < path->num_points && along < LEDGE_START + LEDGE_LOOK;
         ++i)
    {
        if (SegmentDistance(from, path->points[i], ledge_at) < LEDGE_STEP)
        {
            return true;
        }

        along += Distance(from, path->points[i]);
        from = path->points[i];
    }

    return false;
}

static void StopLedgeHold(const char *why, int skip_tics)
{
    if (!ledge_holding)
    {
        return;
    }

    ledge_holding = false;
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "onto the narrow way at (%.0f,%.0f) after holding %.1f s - %s",
          ledge_at.x, ledge_at.y, (double) (leveltime - ledge_since) / TICRATE, why);
    ledge_stopped = leveltime;

    // A shorter skip leaves a longer one standing (the way changing for a
    // moment wiped out the HOLD_SKIP of a ledge held long enough).
    if (leveltime + skip_tics > ledge_skip_until)
    {
        ledge_skip_at = ledge_at;
        ledge_skip_until = leveltime + skip_tics;
    }

    if (!battle && !dodging && !ducking && !holding && !wary_waiting)
    {
        move.x = move.y = 0.0;
        K_Nav_Pause(0);
    }
}

// Holding short of a ledge (LEDGE_*): begun, kept or over; standing, out of
// a fight and dodging. The ledge's points found as it begins are looked at
// till it is over, wherever the fight takes the player meanwhile: judged
// again from where the player stood, the hold was over and begun again
// tic after tic (MUJDOOM MAP02, 23 times in a run).
static void UpdateLedgeHold(const player_t *player)
{
    static k_vec2_t samples[LEDGE_SAMPLES];
    static double floors[LEDGE_SAMPLES];
    static int num_samples;
    double floor = ToMap(player->mo->floorz);
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    k_vec2_t found[LEDGE_SAMPLES];
    double found_floors[LEDGE_SAMPLES];
    double risk;
    boolean again;
    int count;

    if (ledge_holding)
    {
        risk = LedgeRisk(samples, floors, num_samples);
        ledge_clear = risk < LEDGE_RISK ? ledge_clear + 1 : 0;

        if (escape || holding)
        {
            StopLedgeHold(escape ? escape_why : "holding short of an area", 0);
        }
        else if (!battle && !dodging && !ducking && !RouteOverLedge(me))
        {
            StopLedgeHold("the way changed", 0);
        }
        else if (ledge_clear >= LEDGE_CLEAR)
        {
            StopLedgeHold("no monster that shoots sees it now", LEDGE_AGAIN);
        }
        else if (leveltime - ledge_since >= LEDGE_MOST)
        {
            StopLedgeHold("held long enough", HOLD_SKIP);
        }
        else if (ledge_health - player->health >= LEDGE_HURT)
        {
            StopLedgeHold("under fire, holding here does not answer it", HOLD_SKIP);
        }
        else if (!battle && !dodging && !ducking)
        {
            move.x = move.y = 0.0;
        }

        return;
    }

    if (holding || escape || bold || dodging || ducking || !K_Nav_CanPause() || K_Nav_Waiting())
    {
        return;
    }

    count = FindLedge(me, floor, LEDGE_START, found, found_floors);

    if (count == 0
     || (leveltime < ledge_skip_until && Distance(found[0], ledge_skip_at) < LEDGE_SKIP)
     || (risk = LedgeRisk(found, found_floors, count)) < LEDGE_RISK)
    {
        return;
    }

    again = leveltime - ledge_stopped < HOLD_SKIP && Distance(found[0], ledge_at) < LEDGE_SKIP;

    if (again && (leveltime - ledge_since >= LEDGE_MOST
               || ledge_health - player->health >= LEDGE_HURT))
    {
        return;
    }

    memcpy(samples, found, count * sizeof(*samples));
    memcpy(floors, found_floors, count * sizeof(*floors));
    num_samples = count;
    ledge_holding = true;
    ledge_at = found[0];
    ledge_clear = 0;
    K_Nav_Pause(1);

    if (!again)
    {
        ledge_since = leveltime;
        ledge_health = player->health;
    }

    if (!battle)
    {
        move.x = move.y = 0.0;
    }

    K_Log(K_LOG_COMBAT, K_LOG_INFO, "holding short of the narrow way at (%.0f,%.0f)%s - monsters "
          "that shoot see it (danger %.0f): fighting them from here first", ledge_at.x,
          ledge_at.y, again ? " again" : "", risk);
}

// Whether an awake monster that shoots, in sight within TARGET_REACH and
// not fighting another, sees the player out of a fight: walking warily, no
// creeping nor standing in its fire (the user, MUJDOOM MAP02: creeping along
// the ledges over the nukage, the baron across the pit shooting, its back
// to it, hit; then facing it, creeping on, not a shot fired).
static boolean ShotAt(void)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (monster->awake && monster->visible && !monster->infighting
         && monster->distance <= TARGET_REACH && Kind(monster->type)->cost > 0.0
         && !BitesOnly(monster->type))
        {
            return true;
        }
    }

    return false;
}

// Whether the monster (by its place in this tic's list) is one the way on
// is walked warily for (WARY_*): awake, above the weak tier, within
// WARY_REACH, where the route goes on (OnWay); not fighting another, left
// alone as hopeless, spared for a telefrag, nor a boss.
static boolean WaryOf(int i)
{
    const k_monster_t *monster = &monsters[i];

    return monster->awake && !monster->infighting && Kind(monster->type)->cost > 0.0
        && SpawnHealth(monster->type) > WEAK_HEALTH && monster->distance <= WARY_REACH
        && OnWay(i) && !LeftAlone(i) && !Spared(i) && !Crushed(i)
        && monster->type != MT_CYBORG && monster->type != MT_SPIDER;
}

// The awake monsters near where the route goes on (WARY_*): what their
// fights would cost; *count gets how many, *nearest the nearest (by its
// place in this tic's list, -1 if none).
static double WaryRisk(int *count, int *nearest)
{
    double risk = 0.0;
    int i;

    *count = 0;
    *nearest = -1;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double cost = Kind(monster->type)->cost;

        if (!WaryOf(i))
        {
            continue;
        }

        risk += cost;
        ++*count;

        if (*nearest < 0 || monster->distance < monsters[*nearest].distance)
        {
            *nearest = i;
        }
    }

    return risk;
}

// Where the player looks standing after a fight, walking warily: the
// route's first point CREEP_LOOK off or more on from the one it heads for,
// else its last.
static k_vec2_t WaryLook(void)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    int i;

    if (path == NULL || path->num_points <= 0)
    {
        return standing_at;
    }

    for (i = SDL_max(nav->target, 0); i < path->num_points; ++i)
    {
        if (Distance(standing_at, path->points[i]) >= CREEP_LOOK)
        {
            return path->points[i];
        }
    }

    return path->points[path->num_points - 1];
}

static void StopWary(const char *why)
{
    if (!wary)
    {
        return;
    }

    wary = false;
    K_Nav_Creep(0.0);
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "walking as usual after %.1f s warily - %s",
          (double) (leveltime - wary_since) / TICRATE, why);

    if (wary_waiting)
    {
        wary_waiting = false;

        if (!battle && !dodging && !ducking && !holding && !ledge_holding)
        {
            move.x = move.y = 0.0;
            K_Nav_Pause(0);
        }
    }
}

// Walking warily (WARY_*): begun, kept or over; standing after a fight, and
// the route walked no faster than creeping.
static void UpdateWary(const player_t *player)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    boolean can = !escape && !hurry && !bold && !holding && !ledge_holding
               && leveltime >= wary_skip_until;
    // Between goals, with no route for a moment, as it was.
    boolean routed = nav->state == K_NAV_DRIVING && K_Nav_GetPath() != NULL;
    boolean shot_at = !battle && ShotAt();
    int nearest = -1;

    if (can && routed)
    {
        wary_risk = WaryRisk(&wary_count, &nearest);
    }
    else if (!can)
    {
        wary_risk = 0.0;
        wary_count = 0;
    }

    if (player->killcount != wary_kills)
    {
        wary_kills = player->killcount;
        wary_tics = 0;
    }

    if (wary && !can)
    {
        StopWary(escape ? escape_why : hurry ? "passing a mover before it goes back"
                 : bold ? "invulnerable" : "holding short of the way on");
    }
    else if (wary && routed && wary_risk < WARY_RISK)
    {
        StopWary("no awake monsters near the way on now");
    }
    else if (wary && routed && wary_tics >= WARY_MOST)
    {
        wary_skip_until = leveltime + HOLD_SKIP;
        StopWary("nothing killed for a while - those near may never come, nor be seen");
    }
    else if (!wary && can && routed && !battle && wary_risk >= WARY_RISK)
    {
        const k_monster_t *monster = &monsters[nearest];

        wary = true;
        wary_since = leveltime;
        wary_tics = 0;
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "walking warily - %d awake near the way on (danger %.0f), "
              "the nearest the %s, %.0f off%s", wary_count, wary_risk, monster->name,
              monster->distance, monster->visible ? ", in sight" : ", out of sight");

        // A fight just over: standing first, as EndBattle would have had it
        // stand.
        if (leveltime - battle_over < WARY_WAIT && !dodging && !ducking && !shot_at
         && K_Nav_CanPause() && !K_Nav_Waiting() && !FloorHurts(standing_at))
        {
            wary_waiting = true;
            move.x = move.y = 0.0;
            K_Nav_Pause(1);
        }
    }

    if (wary_waiting && !battle && !shot_at && leveltime == battle_over)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "standing %d s first, facing the way on - those awake "
              "near it may come", WARY_WAIT / TICRATE);
    }

    // Standing after a fight a while (EndBattle), not in one, nor in the
    // fire of one not fought.
    if (battle || !wary)
    {
        wary_waiting = false;
    }
    else if (wary_waiting && (leveltime - battle_over >= WARY_WAIT || shot_at))
    {
        wary_waiting = false;

        if (!dodging && !ducking)
        {
            move.x = move.y = 0.0;
            K_Nav_Pause(0);
        }
    }
    else if (wary_waiting && !dodging && !ducking)
    {
        move.x = move.y = 0.0;
    }

    if (wary && !battle)
    {
        ++wary_tics;
    }

    K_Nav_Creep(wary && !shot_at ? WARY_SPEED : 0.0);
    status.wary = wary && (wary_waiting || !shot_at);
    status.wary_waiting = wary_waiting;
}

// What a duck is out of the sight of (DUCK_REPLAN): a monster winding up
// its blow, or a homing missile.
typedef struct
{
    const mobj_t *mo;
    const char *name;       // "arch-vile", "revenant missile"
    const char *blow;       // "flame"
    k_vec2_t at;
    double eye;
    int tics;               // until its blow lands (or might)
    boolean missile;
    k_vec2_t toward;        // a missile: it turns after the player, here
    double speed;           // at this speed
} duckfrom_t;

// Tics until the monster's states next run `action`, from where it is now
// (the current state's action has run already); -1 if not within its next
// 32 states, or past one that lasts for ever.
static int TicsUntil(const mobj_t *mo, actionf_v action)
{
    int tics = mo->tics, steps;
    int s = mo->state->nextstate;

    for (steps = 0; steps < 32 && s > S_NULL && tics >= 0; ++steps)
    {
        if (states[s].action.acv == action)
        {
            return tics;
        }

        if (states[s].tics < 0)
        {
            return -1;
        }

        tics += states[s].tics;
        s = states[s].nextstate;
    }

    return -1;
}

// The most pressing blow to duck from, if any: a monster in sight winding
// up a blow at the player, a stream going on (it may land once more before
// the monster loses sight: DUCK_STREAM to get away), a Cyberdemon's next
// rocket, or a homing missile coming within DUCK_MISSILE_REACH.
static boolean DuckThreat(const player_t *player, duckfrom_t *from)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    boolean found = false;
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        const mobj_t *mo = monster_mobjs[i];
        boolean stream = mo->type == MT_BABY || mo->type == MT_SPIDER;
        int tics;

        // As the monster sees (A_VileAttack, A_SpidRefire), not as the
        // player does (Doom II MAP14: riding a lift, the player did not see
        // the vile that saw it, and took the flame unducked).
        if (mo->target != player->mo || mo->state == NULL || !attack_states[mo->state - states]
         || (mo->type != MT_VILE && mo->type != MT_BABY && mo->type != MT_SPIDER
             && mo->type != MT_CYBORG)
         || ((mo->type == MT_SPIDER || mo->type == MT_CYBORG) && escape
             && leveltime < past_until)
         || monsters[i].distance > SIGHT_REACH || !K_Sight_Things(mo, player->mo))
        {
            continue;
        }

        tics = TicsUntil(mo, mo->type == MT_VILE ? (actionf_v) A_VileAttack
                           : mo->type == MT_BABY ? (actionf_v) A_BspiAttack
                           : mo->type == MT_CYBORG ? (actionf_v) A_CyberAttack
                           : (actionf_v) A_SPosAttack);

        if (tics < 0)
        {
            continue;
        }

        if (mo->type == MT_CYBORG)
        {
            tics += (int) (monsters[i].distance / ROCKET_SPEED);

            if (player->powers[pw_invulnerability] > tics || LeftAlone(i) || retreating)
            {
                continue;
            }
        }
        else if (stream && mo->state != &states[mo->info->missilestate])
        {
            tics = SDL_max(tics, DUCK_STREAM);
        }

        if (!found || tics < from->tics)
        {
            found = true;
            from->mo = mo;
            from->name = monsters[i].name;
            from->blow = mo->type == MT_VILE ? "flame" : mo->type == MT_BABY ? "plasma"
                       : mo->type == MT_CYBORG ? "rocket" : "bullets";
            from->at = monsters[i].at;
            from->eye = monsters[i].z + monsters[i].height * 0.75;
            from->tics = tics;
            from->missile = false;
        }
    }

    for (i = 0; i < num_projectiles; ++i)
    {
        const k_projectile_t *projectile = &projectiles[i];
        double dx = me.x - projectile->at.x, dy = me.y - projectile->at.y;
        double distance = sqrt(dx * dx + dy * dy);
        double speed = sqrt(projectile->velocity.x * projectile->velocity.x
                            + projectile->velocity.y * projectile->velocity.y);
        int tics;

        if (!K_Threat_Homes(projectile_mobjs[i], player->mo) || distance > DUCK_MISSILE_REACH
         || speed < 1e-6 || dx * projectile->velocity.x + dy * projectile->velocity.y <= 0.0)
        {
            continue;
        }

        tics = (int) (distance / speed);

        if (!found || tics < from->tics)
        {
            found = true;
            from->mo = projectile_mobjs[i];
            from->name = projectile->name;
            from->blow = "hit";
            from->at = projectile->at;
            from->eye = ToMap(projectile_mobjs[i]->z) + ToMap(projectile_mobjs[i]->height) * 0.5;
            from->tics = tics;
            from->missile = true;
            from->toward = me;
            from->speed = speed;
        }
    }

    return found;
}

// How far the player gets in `tics` from standing, strafing (DUCK_THRUST,
// DUCK_FRICTION), up to DUCK_TRAVEL_TICS.
static double TravelDistance(int tics)
{
    static double covered[DUCK_TRAVEL_TICS + 1];
    static boolean made;

    if (!made)
    {
        double speed = 0.0;
        int t;

        for (t = 1; t <= DUCK_TRAVEL_TICS; ++t)
        {
            speed = speed * DUCK_FRICTION + DUCK_THRUST;
            covered[t] = covered[t - 1] + speed;
        }

        made = true;
    }

    return covered[SDL_max(0, SDL_min(tics, DUCK_TRAVEL_TICS))];
}

// The tics until the player stands `distance` off by way of `corners`
// corners: the commands already sent, then getting there from standing.
static int TravelTics(double distance, int corners)
{
    int t = 0;

    while (t < DUCK_TRAVEL_TICS && TravelDistance(t) < distance)
    {
        ++t;
    }

    return t + DUCK_LATENCY + DUCK_CORNER * corners;
}

// Whether a spot on the floor at `floor` is out of its sight `reach` tics
// on - a missile's from where it will be then, on its way to where the
// player is now, short of it (Doom II MAP06: judged from where it would
// fly on straight, no cover was ever found from a missile turning after
// the player in the open).
static boolean DuckHidden(const duckfrom_t *from, k_vec2_t at, double floor, int reach)
{
    k_vec2_t eye = from->at;

    if (from->missile)
    {
        double dx = from->toward.x - from->at.x, dy = from->toward.y - from->at.y;
        double distance = sqrt(dx * dx + dy * dy);
        double flown = SDL_min(from->speed * reach, SDL_max(distance - 2.0 * PLAYER_RADIUS, 0.0));

        eye.x += dx / SDL_max(distance, 1e-6) * flown;
        eye.y += dy / SDL_max(distance, 1e-6) * flown;
    }

    return !K_Sight_Check(eye.x, eye.y, from->eye, at.x, at.y, floor, floor + PLAYER_HEIGHT);
}

// With no spot along the rays (DUCK_GRAPH_REACH): the nearest cell whose
// middle is out of its sight, walked to in time through open crossings,
// none on a floor that hurts unless the player stands on one; the way
// there (the portals' middles, the cell's middle last), and when.
static boolean CoverByCells(const player_t *player, const duckfrom_t *from, k_vec2_t *points,
                            int *num_points, int *spot_tics)
{
    const k_map_t *map = K_Map_Get();
    const k_graph_t *graph = K_Graph_Get();
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    double reach = SDL_min(DUCK_GRAPH_REACH, TravelDistance(from->tics - DUCK_LATENCY));
    int start = K_Map_CellAt(me.x, me.y);
    int num_open = 0, best = -1, best_tics = 0, cell, k, i;
    double best_score = 1e30;

    if (start < 0 || reach <= 0.0 || graph->generation != map->generation)
    {
        return false;
    }

    GrowCover(map->num_cells);

    for (i = 0; i < map->num_cells; ++i)
    {
        cover_distance[i] = 1e30;
    }

    cover_distance[start] = 0.0;
    cover_entry[start] = me;
    cover_from[start] = -1;
    cover_hops[start] = 0;
    cover_open[num_open++] = start;

    while (num_open > 0)
    {
        int nearest = 0;
        const k_cell_t *c;
        double length;

        for (i = 1; i < num_open; ++i)
        {
            if (cover_distance[cover_open[i]] < cover_distance[cover_open[nearest]])
            {
                nearest = i;
            }
        }

        cell = cover_open[nearest];
        cover_open[nearest] = cover_open[--num_open];

        if (cover_distance[cell] > reach)
        {
            break;
        }

        c = &map->cells[cell];
        length = cover_distance[cell] + Distance(cover_entry[cell], c->centroid);

        if (cell != start && length <= reach)
        {
            double floor = K_Map_CellFloor(cell);
            int tics = TravelTics(length, cover_hops[cell]);

            if (tics <= from->tics && Steppable(c->centroid, floor, hurts, EDGE_MARGIN)
             && DuckHidden(from, c->centroid, floor, tics))
            {
                double score = length + DUCK_SEEN * Exposure(c->centroid, floor);

                if (score < best_score)
                {
                    best_score = score;
                    best = cell;
                    best_tics = tics;
                }
            }
        }

        for (k = 0; k < graph->link_count[cell]; ++k)
        {
            const k_link_t *link = &graph->links[graph->first_link[cell] + k];
            const k_portal_t *portal = &graph->portals[link->portal];
            int next = link->neighbor;
            k_vec2_t middle = { (portal->a.x + portal->b.x) * 0.5, (portal->a.y + portal->b.y) * 0.5 };
            double distance = cover_distance[cell] + Distance(cover_entry[cell], middle);

            if (distance >= cover_distance[next] || portal->jump >= 0
             || K_Graph_CanCross(link->portal, cell) != K_CROSS_OPEN
             || (!hurts && K_Map_FloorDamage(map->subsectors[map->cells[next].subsector].sector)
                           > 0.0))
            {
                continue;
            }

            if (cover_distance[next] >= 1e30)
            {
                cover_open[num_open++] = next;
            }

            cover_distance[next] = distance;
            cover_entry[next] = middle;
            cover_from[next] = cell;
            cover_hops[next] = cover_hops[cell] + 1;
        }
    }

    if (best < 0)
    {
        return false;
    }

    // The way back from the cell to the player's, then turned round.
    *num_points = 0;
    points[(*num_points)++] = map->cells[best].centroid;

    for (cell = best; cover_from[cell] >= 0 && *num_points < DUCK_POINTS; cell = cover_from[cell])
    {
        points[(*num_points)++] = cover_entry[cell];
    }

    for (i = 0; i < *num_points / 2; ++i)
    {
        k_vec2_t swap = points[i];

        points[i] = points[*num_points - 1 - i];
        points[*num_points - 1 - i] = swap;
    }

    *spot_tics = best_tics;
    return true;
}

// The nearest spot out of its sight the player gets to in time
// (DUCK_REPLAN), the way there (the spot last), and when. Along each ray
// the first spot out of sight, a step or two deeper if still out of sight
// and in time; with none, by way of the cells (CoverByCells).
static boolean FindDuckSpot(const player_t *player, const duckfrom_t *from, k_vec2_t *points,
                            int *num_points, int *spot_tics)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double floor = ToMap(player->mo->floorz);
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    double face = atan2(from->at.y - me.y, from->at.x - me.x);
    double best = 1e30;
    int k, step;

    for (k = 0; k < MOVE_WAYS; ++k)
    {
        double angle = k * 2.0 * K_PI / MOVE_WAYS;
        double ux = cos(angle), uy = sin(angle);
        double step_floor = floor;
        int steps = (int) (DUCK_REACH / DUCK_STEP), ring = (int) (DUCK_RING / DUCK_STEP);
        int found = -1, found_tics = 0;
        double found_floor = floor;

        for (step = 1; step <= steps; ++step)
        {
            k_vec2_t at = { me.x + ux * DUCK_STEP * step, me.y + uy * DUCK_STEP * step };
            int cell = K_Map_CellAt(at.x, at.y);
            int tics = TravelTics(DUCK_STEP * step, 0);

            if (cell < 0 || tics > from->tics || !Steppable(at, step_floor, hurts, EDGE_MARGIN))
            {
                break;
            }

            step_floor = K_Map_CellFloor(cell);

            // Deeper in cover, a step or two on.
            if (found >= 0)
            {
                if (step > found + 2 || !DuckHidden(from, at, step_floor, tics))
                {
                    break;
                }

                found = step;
                found_tics = tics;
                found_floor = step_floor;
                continue;
            }

            if (step % ring == 0 && DuckHidden(from, at, step_floor, tics))
            {
                found = step;
                found_tics = tics;
                found_floor = step_floor;
            }
        }

        if (found >= 0)
        {
            k_vec2_t at = { me.x + ux * DUCK_STEP * found, me.y + uy * DUCK_STEP * found };
            double score = DUCK_STEP * found
                         + DUCK_HIT * MoveCost(me, ux * DUCK_SPEED, uy * DUCK_SPEED, &face, floor,
                                               hurts, EDGE_MARGIN, NULL)
                         + DUCK_SEEN * Exposure(at, found_floor);

            if (score < best)
            {
                best = score;
                points[0] = at;
                *num_points = 1;
                *spot_tics = found_tics;
            }
        }
    }

    return best < 1e30 || CoverByCells(player, from, points, num_points, spot_tics);
}

// Whether the blow is ducked from with the BFG's spray to come (BFG_SUFFER):
// an arch-vile's flame; the spider mastermind's bullets from beyond
// BFG_SUFFER; one whose worst hit - a missile's 8 times its damage, a
// Cyberdemon's rocket with its burst, the spider's three bullets - less the
// armour's share, could kill.
static boolean DuckDespiteBfg(const player_t *player, const duckfrom_t *from)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    int type = from->mo->type;
    double worst = from->missile ? 8.0 * mobjinfo[type].damage
                 : type == MT_BABY ? 8.0 * mobjinfo[MT_ARACHPLAZ].damage
                 : type == MT_CYBORG ? 8.0 * mobjinfo[MT_ROCKET].damage + BLAST
                 : type == MT_SPIDER ? 3.0 * 15.0 : 0.0;

    if (type == MT_VILE || (type == MT_SPIDER && Distance(me, from->at) > BFG_SUFFER))
    {
        return true;
    }

    if (player->armortype)
    {
        worst -= SDL_min(floor(worst / (player->armortype == 1 ? 3.0 : 2.0)),
                         (double) player->armorpoints);
    }

    return worst >= player->health;
}

static void StopDuck(const char *why)
{
    if (!ducking)
    {
        return;
    }

    ducking = false;
    status.ducking = false;
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "out of the %s's sight for %.1f s - %s", duck_what,
          (double) (leveltime - duck_since) / TICRATE, why);

    if (!battle && !dodging && !holding && !wary_waiting)
    {
        move.x = move.y = 0.0;
        K_Nav_Pause(0);
    }
}

// Ducking out of sight of a blow coming (DUCK_REPLAN): the spot looked for,
// begun, kept, moved (a new blow, or the spot seen now), or over; and the
// step along the way there.
static void UpdateDuck(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    k_vec2_t points[DUCK_POINTS];
    duckfrom_t from;
    boolean coming = DuckThreat(player, &from);
    int num_points, tics;

    duck_soon = false;
    bfg_duck_soon = false;

    if (!coming)
    {
        duck_none_from = NULL;
        plan_from = NULL;
    }

    if (ducking)
    {
        k_vec2_t spot = duck_points[duck_num_points - 1];
        int cell = K_Map_CellAt(spot.x, spot.y);
        double spot_floor = cell >= 0 ? K_Map_CellFloor(cell) : ToMap(player->mo->floorz);

        duck_calm = coming ? 0 : duck_calm + 1;

        if (duck_calm >= DUCK_LINGER)
        {
            StopDuck("the blow is past");
        }
        else if (leveltime - duck_since >= DUCK_MOST)
        {
            StopDuck("ducked long enough");
        }
        else if (coming && (from.mo != duck_from || !DuckHidden(&from, spot, spot_floor, 0))
              && FindDuckSpot(player, &from, points, &num_points, &tics))
        {
            memcpy(duck_points, points, num_points * sizeof(*points));
            duck_num_points = num_points;
            duck_next = 0;
            duck_from = from.mo;
            M_StringCopy(duck_what, from.name, sizeof(duck_what));
        }
    }
    else if (coming && bfg_pending && !DuckDespiteBfg(player, &from))
    {
        // Committed to the BFG's spray (BFG_SUFFER): the fight steps out of
        // the way of it instead.
        if (from.mo != bfg_stay_from)
        {
            bfg_stay_from = from.mo;
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "the BFG's spray to come - not ducking from the %s "
                  "(%s in %d tics), dodging instead", from.name, from.blow, from.tics);
        }
    }
    else if (coming && (K_Nav_CanPause() || battle || holding))
    {
        if (from.mo != plan_from || leveltime - plan_tic >= DUCK_REPLAN)
        {
            plan_from = from.mo;
            plan_tic = leveltime;
            plan_found = FindDuckSpot(player, &from, points, &num_points, &plan_tics);
        }

        // No rocket pressed now leaves before the duck takes the player
        // behind the wall it would meet (K_Combat_Fire); nor a BFG ball, with
        // a duck due within its wind-up that its spray would not hold off
        // (DuckDespiteBfg).
        duck_soon = plan_found
                 && from.tics <= plan_tics + DUCK_SLACK + WeaponOf(wp_missile)->lead;
        bfg_duck_soon = plan_found && from.tics <= plan_tics + DUCK_SLACK + WeaponOf(wp_bfg)->lead
                     && DuckDespiteBfg(player, &from);

        // Shooting on till the time left is the time to get there; then
        // from here (the fight has moved the player since).
        if (plan_found && from.tics <= plan_tics + DUCK_SLACK
         && FindDuckSpot(player, &from, points, &num_points, &tics))
        {
            k_vec2_t spot = points[num_points - 1];

            ducking = true;
            memcpy(duck_points, points, num_points * sizeof(*points));
            duck_num_points = num_points;
            duck_next = 0;
            duck_from = from.mo;
            duck_since = leveltime;
            duck_calm = 0;
            plan_from = NULL;
            M_StringCopy(duck_what, from.name, sizeof(duck_what));
            K_Nav_Pause(1);
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "ducking out of the %s's sight (%s in %d tics), %.0f "
                  "units to (%.0f,%.0f)%s", from.name, from.blow, from.tics, Distance(me, spot),
                  spot.x, spot.y, num_points > 1 ? ", round a corner" : "");
        }
        else if (!plan_found && from.tics <= DUCK_LATENCY + DUCK_SLACK
              && from.mo != duck_none_from)
        {
            duck_none_from = from.mo;
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "no cover from the %s in reach (%s in %d tics)",
                  from.name, from.blow, from.tics);
        }
    }

    status.ducking = ducking;

    if (ducking)
    {
        status.duck_spot = duck_points[duck_num_points - 1];
    }

    if (ducking)
    {
        k_vec2_t to;
        double dx, dy, distance, speed;

        while (duck_next < duck_num_points - 1
            && Distance(me, duck_points[duck_next]) < DUCK_WAYPOINT)
        {
            ++duck_next;
        }

        to = duck_points[duck_next];
        dx = to.x - me.x;
        dy = to.y - me.y;
        distance = sqrt(dx * dx + dy * dy);
        speed = duck_next < duck_num_points - 1 ? DUCK_SPEED
              : SDL_min(DUCK_SPEED, distance * DUCK_GAIN);
        move.x = distance > DUCK_NEAR ? dx / distance * speed : 0.0;
        move.y = distance > DUCK_NEAR ? dy / distance * speed : 0.0;
    }
}

// Whether the gun at a spot on the floor at `floor` sees the monster.
static boolean PeekSees(const k_monster_t *monster, k_vec2_t at, double floor)
{
    return K_Sight_Aim(at.x, at.y, floor + PLAYER_HEIGHT * 0.5 + 8.0, monster->at.x,
                       monster->at.y, monster->z, monster->z + monster->height);
}

// The spot to fight the monster (by its place in this tic's list) from
// (COVER_REACH): along each ray the first spot out of its sight, and the
// last before it, within COVER_GAP, that the gun sees it from - the
// player's own spot too; the nearest, spots other monsters see counting
// further off, neither it nor the cover by a monster (ClearOfAll). The
// cover beside it gets `hide`.
static boolean FindPeek(const player_t *player, int index, k_vec2_t *spot, k_vec2_t *hide)
{
    const k_monster_t *target = &monsters[index];
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    double floor = ToMap(player->mo->floorz);
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    boolean sees = PeekSees(target, me, floor);
    double best = 1e30;
    duckfrom_t from;
    int k, step;

    memset(&from, 0, sizeof(from));
    from.mo = monster_mobjs[index];
    from.at = target->at;
    from.eye = target->z + target->height * 0.75;

    for (k = 0; k < MOVE_WAYS; ++k)
    {
        double angle = k * 2.0 * K_PI / MOVE_WAYS;
        double ux = cos(angle), uy = sin(angle);
        double step_floor = floor, seen_floor = floor;
        int steps = (int) (COVER_REACH / COVER_STEP), seen = sees ? 0 : -1;

        for (step = 1; step <= steps; ++step)
        {
            k_vec2_t at = { me.x + ux * COVER_STEP * step, me.y + uy * COVER_STEP * step };
            int cell = K_Map_CellAt(at.x, at.y);

            if (cell < 0 || !Steppable(at, step_floor, hurts, EDGE_MARGIN))
            {
                break;
            }

            step_floor = K_Map_CellFloor(cell);

            if (DuckHidden(&from, at, step_floor, 0))
            {
                if (seen >= 0 && (step - seen) * COVER_STEP <= COVER_GAP)
                {
                    k_vec2_t peek = { me.x + ux * COVER_STEP * seen,
                                      me.y + uy * COVER_STEP * seen };
                    double score = COVER_STEP * seen + DUCK_SEEN * Exposure(peek, seen_floor);

                    if (score < best && ClearOfAll(peek) && ClearOfAll(at))
                    {
                        best = score;
                        *spot = peek;
                        *hide = at;
                    }
                }

                break;
            }

            if (PeekSees(target, at, step_floor))
            {
                seen = step;
                seen_floor = step_floor;
            }
        }
    }

    return best < 1e30;
}

// Each tic: whether the player is outmatched (OUTMATCH_SHARE), logged as it
// begins and ends.
static void UpdateOutmatched(void)
{
    double means = K_Combat_Means();
    double cost = 0.0;
    int count = 0, i, k;

    num_pack = 0;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];

        if (!monster->awake || !monster->visible || monster->infighting
         || monster->distance > HARD_REACH || Kind(monster->type)->cost <= 0.0
         || (BitesOnly(monster->type) && !Reaches(i)))
        {
            continue;
        }

        cost += Kind(monster->type)->cost;
        ++count;

        // The costliest kept, for hiding from (MAX_PACK).
        if (num_pack == MAX_PACK
         && Kind(monster->type)->cost <= Kind(monsters[pack[num_pack - 1]].type)->cost)
        {
            continue;
        }

        for (k = num_pack < MAX_PACK ? num_pack++ : num_pack - 1;
             k > 0 && Kind(monsters[pack[k - 1]].type)->cost < Kind(monster->type)->cost; --k)
        {
            pack[k] = pack[k - 1];
        }

        pack[k] = i;
    }

    if (cost > OUTMATCH_SHARE * means || (outmatched && cost >= OUTMATCH_LEAVE * means))
    {
        if (!outmatched)
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "outmatched - %d monsters on the player, their fights "
                  "%.0f of health against %.0f of health and armour: fought from beside cover",
                  count, cost, means);
        }

        outmatched = true;
        outmatched_seen = leveltime;
    }
    else if (outmatched && leveltime - outmatched_seen > OUTMATCH_LINGER)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "no longer outmatched - %d monsters on the player, %.0f "
              "against %.0f, for %d s", count, cost, means, OUTMATCH_LINGER / TICRATE);
        outmatched = false;
    }
}

// Each tic: the spot fought from, beside cover from the target
// (COVER_REACH) - a target whose blows are ducked from, or any while
// outmatched (OUTMATCH_SHARE), not while holding,
// retreating or chasing it; kept while it still sees the target and the
// cover is still out of its sight, looked at every COVER_REPLAN; logged as
// one is found for a target, or none.
static void UpdatePeek(const player_t *player)
{
    const k_monster_t *target;
    const mobj_t *mo;
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    k_vec2_t spot, hide;
    boolean found;

    if (!battle || status.target < 0 || holding || retreating || K_Combat_Invulnerable())
    {
        peeking = false;
        peek_mo = NULL;
        return;
    }

    // The BFG's spray to come (BFG_SUFFER): the spot fought from stays as it
    // is (MAP13: a new one 224 off, run to, the burst lost from sight).
    if (bfg_pending)
    {
        return;
    }

    target = &monsters[status.target];
    mo = monster_mobjs[status.target];

    if ((target->type != MT_VILE && target->type != MT_BABY && target->type != MT_SPIDER
         && target->type != MT_CYBORG && !outmatched)
     || Chased(player, target->type))
    {
        peeking = false;
        peek_mo = NULL;
        return;
    }

    if (mo == peek_mo && leveltime - peek_tic < COVER_REPLAN)
    {
        return;
    }

    if (peeking && mo == peek_mo)
    {
        duckfrom_t from;
        int cell = K_Map_CellAt(peek_spot.x, peek_spot.y);
        int hide_cell = K_Map_CellAt(peek_hide.x, peek_hide.y);

        memset(&from, 0, sizeof(from));
        from.mo = mo;
        from.at = target->at;
        from.eye = target->z + target->height * 0.75;

        if (cell >= 0 && hide_cell >= 0 && PeekSees(target, peek_spot, K_Map_CellFloor(cell))
         && DuckHidden(&from, peek_hide, K_Map_CellFloor(hide_cell), 0))
        {
            peek_tic = leveltime;
            return;
        }
    }

    found = FindPeek(player, status.target, &spot, &hide);

    if (found && (!peeking || mo != peek_mo))
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "fighting the %s from beside cover - at (%.0f,%.0f), %.0f "
              "units off; out of its sight at (%.0f,%.0f)", target->name, spot.x, spot.y,
              Distance(me, spot), hide.x, hide.y);
    }
    else if (!found && mo != peek_none_mo)
    {
        peek_none_mo = mo;
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "no cover from the %s within %.0f - fought from where "
              "the player is", target->name, COVER_REACH);
    }

    peeking = found;
    peek_mo = mo;
    peek_tic = leveltime;

    if (found)
    {
        peek_spot = spot;
        peek_hide = hide;
    }
}

// Whether one of the pair fights the other.
static boolean GiantFights(const mobj_t *mo, const mobj_t *other)
{
    return mo->target == other && other->health > 0;
}

// Whether two monsters (by their places in this tic's list) are a pair
// (GIANT_*).
static boolean GiantPair(int i, int k)
{
    const k_monster_t *a = &monsters[i], *b = &monsters[k];

    return Kind(a->type)->cost >= HARD_ONE && Kind(b->type)->cost >= HARD_ONE
        && a->type != b->type && a->type != MT_VILE && b->type != MT_VILE
        && a->health > 0 && b->health > 0
        && a->distance <= GIANT_REACH && b->distance <= GIANT_REACH
        && (a->visible || b->visible) && K_Sight_Things(monster_mobjs[i], monster_mobjs[k]);
}

static void DropGiants(const char *why, int skip_tics)
{
    if (giants_mo[0] == NULL)
    {
        return;
    }

    K_Log(K_LOG_COMBAT, K_LOG_INFO, "the two giants are fought as any again - %s", why);
    giants_mo[0] = giants_mo[1] = NULL;
    giants_spotted = false;
    num_giant_spots = 0;
    giants_skip_until = leveltime + skip_tics;
}

// How far off, in degrees, a spot is from the line of one of the pair
// through the other, seen from the one.
static double GiantsOff(const k_monster_t *from, const k_monster_t *other, k_vec2_t at)
{
    return fabs(Wrap(atan2(at.y - from->at.y, at.x - from->at.x)
                     - atan2(other->at.y - from->at.y, other->at.x - from->at.x)))
         * 180.0 / K_PI;
}

// What a spot on the floor at `floor` is worth more to stand at than one
// with this much less to walk to: to bait the pair, where the shots of one
// that is awake, or will be, go through the other (GIANT_*), 1e30 if nowhere
// near; once they fight, out of the way of their shots, and far from both.
static double GiantsCost(const k_monster_t *const *two, k_vec2_t at, double floor)
{
    double best = giants_fighting ? 0.0 : 1e30;
    int k;

    for (k = 0; k < 2; ++k)
    {
        const k_monster_t *from = two[k], *other = two[1 - k];
        double off = GiantsOff(from, other, at);
        double away = Distance(at, from->at), between = Distance(from->at, other->at);
        boolean seen = K_Sight_Check(from->at.x, from->at.y, from->z + from->height * 0.75, at.x,
                                     at.y, floor, floor + PLAYER_HEIGHT);

        if (giants_fighting)
        {
            best += seen ? GIANT_SEEN : 0.0;
            best += seen && off < GIANT_CLEAR ? GIANT_LINE : 0.0;
            best += SDL_max(0.0, GIANT_NEAR - away) * GIANT_CLOSE;
        }
        else if ((from->awake || !other->awake) && seen && away > between
              && Distance(at, other->at) >= GIANT_LEAST
              && floor >= SDL_max(from->z, other->z) - GIANT_LEVEL)
        {
            double wide = atan2(other->radius, SDL_max(between, 1.0)) * 180.0 / K_PI
                        + (from->hitscan ? GIANT_SPREAD : 0.0);
            double gun = from->z + (from->hitscan ? from->height * 0.5 + 8.0 : 32.0);
            double height = gun + (floor + PLAYER_HEIGHT * 0.5 - gun) * between / away;
            double cost = off * GIANT_DEGREE + (from->hitscan ? 0.0 : GIANT_ROCKETS)
                        + SDL_max(0.0, GIANT_NEAR - Distance(at, other->at)) * GIANT_CLOSE;

            if (off <= wide && height > other->z && height < other->z + other->height)
            {
                best = SDL_min(best, cost);
            }
        }
    }

    return best;
}

// Keeps a spot no walk leads to among the best for the brain to go to
// (GIANT_APART), by what it costs.
static void OfferGiantSpot(k_vec2_t at, double cost)
{
    int k;

    for (k = 0; k < num_giant_spots && Distance(giant_spots[k], at) >= GIANT_APART; ++k)
    {
    }

    if (k == num_giant_spots && num_giant_spots < MAX_GIANT_SPOTS)
    {
        ++num_giant_spots;
    }
    else if (k == num_giant_spots || giant_costs[k] <= cost)
    {
        if (k < num_giant_spots || giant_costs[--k] <= cost)
        {
            return;
        }
    }

    for (; k > 0 && giant_costs[k - 1] > cost; --k)
    {
        giant_spots[k] = giant_spots[k - 1];
        giant_costs[k] = giant_costs[k - 1];
    }

    giant_spots[k] = at;
    giant_costs[k] = cost;
}

// The spot to stand at with the pair (GiantsCost), the nearest to walk to
// counting most, through open crossings, over no floor that hurts unless
// the player stands on one; the way there. With none, those for the brain.
static boolean FindGiantsSpot(const player_t *player, const k_monster_t *const *two)
{
    const k_map_t *map = K_Map_Get();
    const k_graph_t *graph = K_Graph_Get();
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    boolean hurts = K_Map_FloorDamage((int) (player->mo->subsector->sector - sectors)) > 0.0;
    int start = K_Map_CellAt(me.x, me.y), best = -1, num_open = 0, cell, i, k, a, d;
    double best_score = GiantsCost(two, me, ToMap(player->mo->floorz));
    k_vec2_t best_at = me;

    num_giant_spots = 0;

    if (start < 0 || graph->generation != map->generation)
    {
        return false;
    }

    GrowCover(map->num_cells);

    for (i = 0; i < map->num_cells; ++i)
    {
        cover_distance[i] = 1e30;
    }

    cover_distance[start] = 0.0;
    cover_entry[start] = me;
    cover_from[start] = -1;
    cover_open[num_open++] = start;

    while (num_open > 0)
    {
        int nearest = 0;

        for (i = 1; i < num_open; ++i)
        {
            if (cover_distance[cover_open[i]] < cover_distance[cover_open[nearest]])
            {
                nearest = i;
            }
        }

        cell = cover_open[nearest];
        cover_open[nearest] = cover_open[--num_open];

        for (k = 0; k < graph->link_count[cell]; ++k)
        {
            const k_link_t *link = &graph->links[graph->first_link[cell] + k];
            const k_portal_t *portal = &graph->portals[link->portal];
            int next = link->neighbor;
            k_vec2_t entry;
            double distance;

            if (portal->jump >= 0 || portal->teleport_from >= 0
             || !CrossAt(portal, NULL, 0, &entry))
            {
                continue;
            }

            distance = cover_distance[cell] + Distance(cover_entry[cell], entry);

            // Nor down where there is no way back up.
            if (distance >= cover_distance[next] || distance > GIANT_WALK
             || K_Graph_CanCross(link->portal, cell) != K_CROSS_OPEN
             || K_Map_CellFloor(next) < K_Map_CellFloor(cell) - MAX_CLIMB
             || (!hurts && CellHurts(next)))
            {
                continue;
            }

            if (cover_distance[next] >= 1e30)
            {
                cover_open[num_open++] = next;
            }

            cover_distance[next] = distance;
            cover_entry[next] = entry;
            cover_from[next] = cell;
        }
    }

    // All round each of the two, out to GIANT_REACH.
    for (k = 0; k < 2; ++k)
    {
        for (a = 0; a < GIANT_ANGLES; ++a)
        {
            double angle = a * 2.0 * K_PI / GIANT_ANGLES;

            for (d = 1; d * GIANT_STEP <= GIANT_REACH; ++d)
            {
                k_vec2_t at = { two[k]->at.x + cos(angle) * GIANT_STEP * d,
                                two[k]->at.y + sin(angle) * GIANT_STEP * d };
                double floor, walk, score;

                cell = K_Map_CellAt(at.x, at.y);

                if (cell < 0)
                {
                    continue;
                }

                floor = K_Map_CellFloor(cell);

                if (cover_distance[cell] >= 1e30)
                {
                    if (best_score >= 1e30 && !CellHurts(cell)
                     && Steppable(at, floor, false, EDGE_MARGIN)
                     && (score = GiantsCost(two, at, floor)) < 1e30)
                    {
                        OfferGiantSpot(at, score + Distance(me, at));
                    }

                    continue;
                }

                walk = cover_distance[cell] + Distance(cover_entry[cell], at);

                if (walk >= best_score || !Steppable(at, floor, hurts, EDGE_MARGIN))
                {
                    continue;
                }

                score = walk + GiantsCost(two, at, floor);

                if (score < best_score)
                {
                    best_score = score;
                    best_at = at;
                    best = cell;
                }
            }
        }
    }

    if (best_score >= 1e30)
    {
        return false;
    }

    num_giant_spots = 0;

    // The way there, back from the spot, then turned round.
    giants_num_points = 0;
    giants_next = 0;
    giants_points[giants_num_points++] = best_at;

    for (cell = best; cell >= 0 && cover_from[cell] >= 0; cell = cover_from[cell])
    {
        if (giants_num_points == GIANT_POINTS)
        {
            return false;
        }

        giants_points[giants_num_points++] = cover_entry[cell];
    }

    for (i = 0; i < giants_num_points / 2; ++i)
    {
        k_vec2_t swap = giants_points[i];

        giants_points[i] = giants_points[giants_num_points - 1 - i];
        giants_points[giants_num_points - 1 - i] = swap;
    }

    return true;
}

// Each tic, before the target is chosen: the two giants set on each other
// (GIANT_*) - found, baited, fighting, or over - and the spot to stand at,
// looked for every GIANT_REPLAN.
static void UpdateGiants(const player_t *player)
{
    const k_monster_t *two[2];
    boolean fighting;
    int i, k, health;

    if (giant_left != NULL && IndexOf(giant_left) < 0)
    {
        giant_left = NULL;
    }

    if (giants_mo[0] == NULL)
    {
        if (leveltime < giants_skip_until || K_Combat_Invulnerable())
        {
            return;
        }

        for (i = 0; i < num_monsters && giants_mo[0] == NULL; ++i)
        {
            for (k = i + 1; k < num_monsters && giants_mo[0] == NULL; ++k)
            {
                if (GiantPair(i, k))
                {
                    giants_mo[0] = monster_mobjs[i];
                    giants_mo[1] = monster_mobjs[k];
                }
            }
        }

        if (giants_mo[0] == NULL)
        {
            return;
        }

        giants_fighting = false;
        giants_spotted = false;
        giants_tics = 0;
        giants_none = 0;
        giants_health = 0;
        giants_health_tic = leveltime;
        giants_fought = 0;
        giants_plan_tic = -GIANT_REPLAN;
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "the %s and the %s, both here - not shot at, to have "
              "them fight each other", Kind(giants_mo[0]->type)->name,
              Kind(giants_mo[1]->type)->name);
    }

    i = IndexOf(giants_mo[0]);
    k = IndexOf(giants_mo[1]);

    if (i < 0 || k < 0)
    {
        giant_left = i >= 0 ? giants_mo[0] : k >= 0 ? giants_mo[1] : NULL;
        giant_left_type = i >= 0 ? monsters[i].type : k >= 0 ? monsters[k].type : -1;
        DropGiants(i < 0 && k < 0 ? "both are dead" : "one of them is dead", 0);
        return;
    }

    two[0] = &monsters[i];
    two[1] = &monsters[k];
    fighting = GiantFights(giants_mo[0], giants_mo[1]) || GiantFights(giants_mo[1], giants_mo[0]);

    if (fighting)
    {
        giants_fought = leveltime;
    }

    // Lost from one tic to the next as one turns: GIANT_LINGER.
    fighting = fighting || (giants_fighting && leveltime - giants_fought < GIANT_LINGER);
    health = two[0]->health + two[1]->health;

    if (fighting != giants_fighting)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, fighting ? "the %s (%d health) and the %s (%d) fight each "
              "other - kept out of it" : "the %s (%d health) and the %s (%d) no longer fight each "
              "other", two[0]->name, two[0]->health, two[1]->name, two[1]->health);
        giants_fighting = fighting;
        giants_tics = 0;
        giants_plan_tic = -GIANT_REPLAN;
        giants_health_tic = leveltime;
    }

    if (health != giants_health)
    {
        giants_health = health;
        giants_health_tic = leveltime;
    }

    if (giants_fighting && leveltime - giants_health_tic > GIANT_IDLE)
    {
        DropGiants("they do not hurt each other", GIANT_SKIP);
    }
    else if (!giants_fighting && giants_tics > GIANT_MOST)
    {
        DropGiants("they did not turn on each other", GIANT_SKIP);
    }
    else if (two[0]->distance > GIANT_REACH * 1.5 && two[1]->distance > GIANT_REACH * 1.5)
    {
        DropGiants("left behind", 0);
    }
    else if (leveltime - giants_plan_tic >= GIANT_REPLAN)
    {
        boolean was = giants_spotted;

        giants_plan_tic = leveltime;
        giants_spotted = FindGiantsSpot(player, two);
        giants_none = giants_spotted || num_giant_spots > 0 ? 0 : giants_none + 1;

        if (giants_spotted && (!was || giants_health_tic == leveltime))
        {
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "to (%.0f,%.0f), %s",
                  giants_points[giants_num_points - 1].x, giants_points[giants_num_points - 1].y,
                  giants_fighting ? "out of their way"
                  : "where the shots of one go through the other");
        }
    }

    // Nowhere for a while: not just their floor still coming down (MAP20).
    if (giants_none >= GIANT_NONE)
    {
        DropGiants("no spot to set them on each other from", GIANT_NO_WAY);
    }

    giants_tics += giants_mo[0] != NULL;
}

// The step to the spot the pair is baited from, or their fight sat out at
// (GIANT_*), instead of the fight's own: on the way there, or there, unless
// something flying would hit it (DodgeWay).
static void GiantsMove(const player_t *player)
{
    k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };
    k_vec2_t velocity = { 0.0, 0.0 };
    k_threathit_t hit;
    boolean on_way;
    double distance;

    StopHold(NULL);
    StopLedgeHold("two giants to set on each other", 0);

    if (retreating)
    {
        StopRetreat("two giants to set on each other");
    }

    StopDuck("two giants to set on each other");

    while (giants_next < giants_num_points - 1
        && Distance(me, giants_points[giants_next]) < DUCK_WAYPOINT)
    {
        ++giants_next;
    }

    distance = Distance(me, giants_points[giants_next]);

    if (distance > (giants_next < giants_num_points - 1 ? 1.0 : DUCK_WAYPOINT))
    {
        velocity.x = (giants_points[giants_next].x - me.x) / distance * DODGE_SPEED;
        velocity.y = (giants_points[giants_next].y - me.y) / distance * DODGE_SPEED;
    }

    battle_way = K_Threat_Count() > 0
               ? DodgeWay(player, velocity, false, battle_way, &hit, &on_way) : -1;

    if (battle_way >= 0)
    {
        velocity.x = cos(battle_way * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED;
        velocity.y = sin(battle_way * 2.0 * K_PI / MOVE_WAYS) * DODGE_SPEED;
    }

    move = velocity;
}

void K_Combat_Reset(void)
{
    int i;

    MarkAttackStates();
    num_monsters = 0;
    num_projectiles = 0;
    num_was_alive = 0;
    memset(&status, 0, sizeof(status));
    memset(ignored, 0, sizeof(ignored));
    status.target = -1;
    target_mo = NULL;
    lost_mo = NULL;
    lost_tic = 0;
    unclear_tic = 0;
    wanted = -1;
    can_hurt = false;
    last_switch = -SWITCH_TICS;
    last_health = -1;
    target_health = 0;
    progress_tic = 0;
    sighted = 0;
    misses = 0;
    last_ammo_type = am_noammo;
    battle = false;
    calm = 0;
    strafe_dir = 1;
    strafe_tics = 0;
    strafe_mo = NULL;
    moved_tic = -1;
    move.x = move.y = 0.0;
    pressed = false;
    pressed_mo = NULL;
    dead_logged_mo = NULL;
    out_logged_mo = NULL;
    presser = -1;
    press = 0.0;

    for (i = 0; i < DEAD_MEMO; ++i)
    {
        dead_memo[i].tic = -1;
    }
    retreating = false;
    retreat_hide = false;
    seen_tics = 0;
    hard_pressed = 0;
    retreat_again = 0;
    num_trips = 0;
    ahead_area = -1;
    escape = false;
    memset(reserve, 0, sizeof(reserve));
    memset(carry, 0, sizeof(carry));
    memset(reserve_rounds, 0, sizeof(reserve_rounds));
    volley = false;
    volley_aim = NULL;
    volley_close = NULL;
    volley_count = 0;
    volley_rockets = 0;
    memset(volley_skip, 0, sizeof(volley_skip));
    volleys_made = 0;
    volley_rounds = 0;
    volley_killed = 0;
    memset(beats, 0, sizeof(beats));
    needed = -1;
    fight_needed = false;
    boss_spare = 1.0;
    boss_short = false;
    peeking = false;
    peek_mo = NULL;
    peek_none_mo = NULL;
    peek_tic = 0;
    outmatched = false;
    num_pack = 0;
    pack_exposed = 0;
    pack_lurk_until = 0;
    pack_again = 0;
    retreat_pack = false;
    hide_none_mo = NULL;

    for (i = 0; i < MAX_HOPELESS; ++i)
    {
        hopeless_logged[i] = NULL;
    }

    for (i = 0; i < MAX_INFIGHT; ++i)
    {
        infight_logged[i] = NULL;
    }

    bold = false;
    daring = false;
    hard_seen = -HARD_LINGER - 1;
    beset_seen = -BESET_LINGER - 1;
    crowd_seen = -BESET_LINGER - 1;
    boss_seen = -BOSS_LINGER - 1;
    boss_type = -1;
    bfg_pending = false;
    bfg_spraying = false;
    bfg_mo = NULL;
    bfg_logged = NULL;
    telefrag_on = false;
    telefrag_area = -1;
    avoid = -1;
    avoid_mo = NULL;
    avoid_tics = 0;
    avoid_seen = 0;
    blocker_mo = NULL;
    giants_mo[0] = giants_mo[1] = NULL;
    giants_spotted = false;
    num_giant_spots = 0;
    giant_left = NULL;
    giants_skip_until = 0;
    passed_mo = NULL;
    passed_until = 0;
    num_barrels = 0;
    DropBarrel();
    blocking_wanted = false;
    dodging = false;
    dodging_blow = false;
    blow_mo = NULL;
    nowhere_until = 0;
    hurt_tic = -BLOW_HOLD - 1;
    memset(reach_memo, 0, sizeof(reach_memo));
    memset(walk_memo, 0, sizeof(walk_memo));
    memset(struck, 0, sizeof(struck));
    comfy = false;
    out_shots = 0;
    dodging_primed = false;
    primed_mo = NULL;
    primed_tics = 0;
    minefield = false;
    mine_until = 0;
    past_until = 0;
    exit_left = -1.0;
    blast_tic = 0;
    shot_mo = NULL;
    shot_tic = -1;
    dodging_missile = false;
    missile_way = 0;
    missile_on_way = false;
    battle_way = -1;
    holding = false;
    ledge_holding = false;
    ledge_skip_until = 0;
    ledge_stopped = -HOLD_SKIP;
    hold_fire = 0;
    hold_fire_what = NULL;
    hold_skip_area = -1;
    hold_skip_until = 0;
    hold_shut_area = -1;
    status.hold_area = -1;
    wary = false;
    wary_waiting = false;
    battle_over = -WARY_WAIT;
    wary_tics = 0;
    wary_kills = 0;
    wary_skip_until = 0;
    wary_count = 0;
    wary_risk = 0.0;
    hurry = false;
    crushing_line = -1;
    crushed_line = -1;
    cornered_mo = NULL;
    cornered_until = 0;
    corner_tics = 0;
    ducking = false;
    bfg_duck_soon = false;
    bfg_stay_from = NULL;
    duck_from = NULL;
    duck_none_from = NULL;
    plan_from = NULL;
    num_exposers = 0;
    K_Threat_Reset();
}

void K_Combat_Tick(int driving)
{
    const player_t *player = &players[consoleplayer];
    char name[64];

    if (player->mo == NULL)
    {
        return;
    }

    standing_at.x = ToMap(player->mo->x);
    standing_at.y = ToMap(player->mo->y);
    Collect(player);
    LogHits(player);
    status.kills = player->killcount;

    // The list was made anew: the target's place in it, if it is still in.
    status.target = IndexOf(target_mo);

    if (status.target < 0)
    {
        target_mo = NULL;
    }

    UpdateCrushed();
    UpdateHopeless(player);
    UpdateInfighting();
    UpdateHard(player);

    if (bfg_spraying)
    {
        LogSpray(player);
    }

    if (player->playerstate == PST_DEAD || player->health <= 0)
    {
        battle = false;
        status.battle = false;
        holding = false;
        ledge_holding = false;
        status.holding = false;
        status.hold_area = -1;
        status.creeping = false;
        wary = false;
        wary_waiting = false;
        status.wary = false;
        status.wary_waiting = false;
        K_Nav_Creep(0.0);
        ducking = false;
        status.ducking = false;
        retreating = false;
        peeking = false;

        if (volley)
        {
            EndVolley(player, "the player died");
        }

        // Not when the death ended the level (E1M8's exit floor).
        if (!status.died && gameaction != ga_completed)
        {
            AttackerName(player, name, sizeof(name));
            K_Log(K_LOG_COMBAT, K_LOG_WARN, "died at (%.0f,%.0f), %.1f s into the level - "
                  "killed by %s; %d kills of %d", ToMap(player->mo->x), ToMap(player->mo->y),
                  (double) leveltime / TICRATE, name, player->killcount, totalkills);
            K_Combat_LogSummary();
        }

        status.died = true;
        status.target = -1;
        target_mo = NULL;
        wanted = -1;
        status.weapon = NULL;
        status.sawing = false;
        DropBarrel();
        status.barrel = false;
        status.volley = 0;
        M_StringCopy(status.text, "dead", sizeof(status.text));
        return;
    }

    // Not driving (a menu, the pause): everything stays as it is.
    if (driving)
    {
        k_vec2_t me = { ToMap(player->mo->x), ToMap(player->mo->y) };

        UpdateClear();
        UpdateComfy(player);
        UpdateOnWay(me);
        UpdateOutmatched();
        UpdateReserve(player);
        UpdateDaring(player);
        UpdateBlocker(me);
        UpdateMinefield(me);
        UpdateGiants(player);
        UpdatePast(player);
        UpdateVolley(player);
        ChooseTarget(player);
        CountMisses(player);
        ChooseWeapon(player);
        ChooseBarrel(player);
        UpdateSplash(player, me);
        UpdateExposers();
        UpdateAvoid();
        UpdatePeek(player);
        UpdateBattle(player);

        if (battle && giants_spotted)
        {
            UpdateDodge(player);
            GiantsMove(player);
        }
        else
        {
            UpdateRetreat(player);
            UpdateDodge(player);
            UpdateHold(player);
            UpdateLedgeHold(player);
            UpdateDuck(player);
            UpdateWary(player);
        }
    }
    else
    {
        barrel_target = -1;
        avoid = -1;
        on_way_count = 0;
    }

    status.barrel = barrel_target >= 0;
    status.volley = volley ? volley_count : 0;

    if (ducking)
    {
        M_snprintf(status.text, sizeof(status.text), "ducking out of the %s's sight%s%s",
                   duck_what, status.target >= 0 ? ", shooting at the " : "",
                   status.target >= 0 ? monsters[status.target].name : "");
    }
    else if (barrel_target >= 0)
    {
        M_snprintf(status.text, sizeof(status.text), "shooting the barrel at (%.0f,%.0f) - %s",
                   status.barrel_at.x, status.barrel_at.y, barrel_reason);
    }
    else if (status.target >= 0 && volley && target_mo == volley_aim)
    {
        M_snprintf(status.text, sizeof(status.text), "rocket volley at a pack of %d, %d of %d "
                   "fired - the %s, %.0f units", volley_count, volley_fired, volley_planned,
                   monsters[status.target].name, monsters[status.target].distance);
    }
    else if (status.target >= 0)
    {
        M_snprintf(status.text, sizeof(status.text), "%s%s the %s, %.0f units - %s%s",
                   battle ? "fighting" : escape ? escape_why : "shooting on the way at",
                   escape && !battle ? ", shooting at" : "",
                   monsters[status.target].name, monsters[status.target].distance,
                   status.weapon != NULL ? status.weapon : "no weapon for it",
                   battle && retreating ? ", retreating"
                   : battle && pressed ? ", backing off" : "");
    }
    else if (battle && avoid >= 0)
    {
        M_snprintf(status.text, sizeof(status.text), "keeping off the %s, %.0f units - beyond "
                   "what the player holds%s", monsters[avoid].name, monsters[avoid].distance,
                   retreating ? ", hiding" : "");
    }
    else if (battle && giants_spotted)
    {
        M_StringCopy(status.text, giants_fighting ? "letting the two giants fight it out"
                     : "setting the two giants on each other", sizeof(status.text));
    }
    else if (battle)
    {
        M_StringCopy(status.text, "fighting - nothing in sight for now", sizeof(status.text));
    }
    else if (holding)
    {
        M_snprintf(status.text, sizeof(status.text), "holding short of area %d, %d monsters "
                   "inside - %s", hold_area, K_Area_Get()->areas[hold_area].monsters,
                   status.creeping ? "creeping in" : "letting them come");
    }
    else if (wary)
    {
        M_snprintf(status.text, sizeof(status.text), "%s - %d awake near the way on, danger %.0f",
                   wary_waiting ? "standing after the fight" : "walking warily", wary_count,
                   wary_risk);
    }
    else if (status.visible > 0)
    {
        M_snprintf(status.text, sizeof(status.text), "%d in sight, none to shoot",
                   status.visible);
    }
    else
    {
        M_StringCopy(status.text, "nothing in sight", sizeof(status.text));
    }
}

// Where the target will be when game tic `tic` runs.
static k_vec2_t TargetAt(int tic)
{
    const k_monster_t *monster = &monsters[status.target];
    int lead = SDL_max(tic - gametic, 0);
    k_vec2_t at = { monster->at.x + target_velocity.x * lead,
                    monster->at.y + target_velocity.y * lead };

    return at;
}

// A press read whose shot has not left yet, at what is no longer aimed at:
// the aim holds on it until the shot leaves (the user, E1M7: the bot
// pressed fire at a barrel and dropped it the next tic, and the shotgun's
// pellets left three tics later along the route) - on where it was last
// seen once it is dead or gone (E1M9: the target killed by the rocket
// before, the aim swung 33 degrees in a rocket's wind-up, and the rocket
// left into a wall 93 off).
static boolean HeldAim(int tic, k_vec2_t *at)
{
    int i;

    if (shot_mo == NULL || tic > shot_tic
     || (barrel_target >= 0 ? barrels[barrel_target].mo == shot_mo : shot_mo == target_mo))
    {
        return false;
    }

    i = IndexOf(shot_mo);

    if (i >= 0)
    {
        shot_at = monsters[i].at;
    }

    for (i = 0; i < num_barrels; ++i)
    {
        if (barrels[i].mo == shot_mo && barrels[i].live)
        {
            shot_at = barrels[i].at;
        }
    }

    *at = shot_at;
    return true;
}

int K_Combat_Aim(int tic, double *angle)
{
    k_pose_t pose;
    k_vec2_t at;
    boolean held = HeldAim(tic, &at);

    // Holding with nothing to shoot: watching the way in, and past it; so
    // standing after a fight, walking warily. In a standoff: facing the
    // monster kept off.
    if (!held && status.target < 0 && barrel_target < 0
     && (holding || (battle && avoid >= 0) || wary_waiting) && K_Nav_Predict(tic, &pose))
    {
        at = battle && avoid >= 0 ? monsters[avoid].at : holding ? CreepLook() : WaryLook();
        *angle = atan2(at.y - pose.y, at.x - pose.x);
        return 1;
    }

    if ((!held && status.target < 0 && barrel_target < 0) || !K_Nav_Predict(tic, &pose))
    {
        return 0;
    }

    if (!held)
    {
        at = barrel_target < 0 ? TargetAt(tic) : splash ? splash_at : barrels[barrel_target].at;
    }

    if (!held && barrel_target < 0 && K_Salt_Enabled())
    {
        double dx = at.x - pose.x, dy = at.y - pose.y;
        double length = sqrt(dx * dx + dy * dy);
        double off = K_Salt_Unit((unsigned int) (tic / AIM_SALT_TICS)) * AIM_SALT
                   * monsters[status.target].radius;

        if (length > 1.0)
        {
            at.x -= dy / length * off;
            at.y += dx / length * off;
        }
    }

    *angle = atan2(at.y - pose.y, at.x - pose.x);
    return 1;
}

// Up, and in its ready state, where pressing fire fires (A_WeaponReady).
static boolean WeaponReady(const player_t *player)
{
    return player->pendingweapon == wp_nochange
        && player->psprites[ps_weapon].state
           == &states[weaponinfo[player->readyweapon].readystate];
}

// Whether a shot along the facing would get to the target's front without
// meeting a wall: it goes where the player faces, not to the target's
// centre, and can graze a corner the centre is clear of.
static boolean LineOfFire(const player_t *player, k_vec2_t from, double facing,
                          const k_monster_t *monster)
{
    double distance = Distance(from, monster->at);
    double reach = SDL_max(distance - monster->radius, distance * 0.5);

    return K_Sight_Aim(from.x, from.y, GunHeight(player->mo), from.x + cos(facing) * reach,
                       from.y + sin(facing) * reach, monster->z, monster->z + monster->height);
}

// Whether a projectile the gun fires along the facing would get to the
// target's front: no wall within its box either side of its path - a square
// (P_TryMove), its radius across the path square on, up to 1.41 times that
// across a diagonal - at the height it flies climbing to the target's middle
// (as RocketClear). The BFG's ball (BFG_CONE), the plasma rifle's (the
// user, E3M8: fired at the spider mastermind through a narrow doorway at an
// angle, most of them hit its side, where a bullet would have got through)
// and rockets.
static boolean BallClear(const player_t *player, k_vec2_t from, double facing,
                         const k_monster_t *monster, const weapon_t *weapon)
{
    mobjtype_t type = weapon->weapon == wp_missile ? MT_ROCKET
                    : weapon->weapon == wp_plasma ? MT_PLASMA : MT_BFG;
    double ux = cos(facing), uy = sin(facing);
    double radius = ToMap(mobjinfo[type].radius);
    double across = radius * (fabs(ux) + fabs(uy));
    double distance = Distance(from, monster->at);
    double reach = SDL_max(distance - monster->radius - radius, distance * 0.5);
    double gun = GunHeight(player->mo);
    double z = gun + (monster->z + monster->height * 0.5 - gun) * reach / SDL_max(distance, 1.0);
    int side;

    for (side = -1; side <= 1; side += 2)
    {
        double ox = -uy * across * side, oy = ux * across * side;

        if (!K_Sight_Aim(from.x + ox, from.y + oy, gun, from.x + ox + ux * reach,
                         from.y + oy + uy * reach, z - 4.0, z + 4.0))
        {
            return false;
        }
    }

    return true;
}

// Whether a rocket fired along the facing at what lies `distance` off (of
// the radius, its middle at height `middle`; the target, or NULL) would
// burst SafeBurst off the player as the blast measures it (the larger of
// the x and y distances): `burst` along, or at another monster it would meet
// first; with no wall within its radius either side of its path, as far as
// a burst there would still be too near - each nearer by the player's own
// run after it (RocketGain). The path is looked at climbing to the middle,
// as the engine aims it, and flat from where it leaves the player: with
// nothing found along the facing to aim at, the engine fires it level
// (P_SpawnPlayerMissile; E1M9: at an imp up on a ledge, level into the
// ledge's face 120 off, the player running after it).
static boolean RocketClear(const player_t *player, k_vec2_t from, double facing,
                           double distance, double radius, double burst, double middle,
                           const k_monster_t *target)
{
    double ux = cos(facing), uy = sin(facing);
    double axis = SDL_max(fabs(ux), fabs(uy));
    double gun = GunHeight(player->mo);
    double spawn = ToMap(player->mo->z) + MISSILE_SPAWN;
    double gain = RocketGain(player, ux, uy);
    double safe = SafeBurst(player, target);
    double reach = SDL_min(SDL_max(distance - radius, distance * 0.5),
                           safe / (axis * gain) + ROCKET_RADIUS);
    int i, side;

    burst *= gain;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double along = (monster->at.x - from.x) * ux + (monster->at.y - from.y) * uy;
        double across = fabs((monster->at.y - from.y) * ux - (monster->at.x - from.x) * uy);

        if (monster != target && along > 0.0 && along < distance
         && across < monster->radius + ROCKET_RADIUS)
        {
            burst = SDL_min(burst, (along - monster->radius - ROCKET_RADIUS) * gain);
        }
    }

    if (burst * axis < safe)
    {
        return false;
    }

    // Its edges, at the height it flies there.
    for (side = -1; side <= 1; side += 2)
    {
        double ox = -uy * ROCKET_RADIUS * side, oy = ux * ROCKET_RADIUS * side;
        double z = gun + (middle - gun) * reach / SDL_max(distance, 1.0);

        if (!K_Sight_Aim(from.x + ox, from.y + oy, gun, from.x + ox + ux * reach,
                         from.y + oy + uy * reach, z - 4.0, z + 4.0)
         || !K_Sight_Aim(from.x + ox, from.y + oy, spawn + 4.0, from.x + ox + ux * reach,
                         from.y + oy + uy * reach, spawn, spawn + 8.0))
        {
            return false;
        }
    }

    return true;
}

// RocketClear at the target: bursting at its front, nearer by what it closes
// in during the flight. And no lost soul within SOUL_CLEAR.
static boolean RocketSafe(const player_t *player, k_vec2_t from, double facing,
                          const k_monster_t *target, double distance)
{
    double closing = -(target_velocity.x * (target->at.x - from.x)
                     + target_velocity.y * (target->at.y - from.y)) / SDL_max(distance, 1.0);

    return !SoulNear()
        && RocketClear(player, from, facing, distance, target->radius,
                       distance - target->radius - ROCKET_RADIUS
                       - SDL_max(0.0, closing) * distance / ROCKET_SPEED,
                       target->z + target->height * 0.5, target);
}

// Whether one blast of the player's own rocket, the most it does less what
// the armour takes of it, would kill (ROCKET_RADIUS).
static boolean BlastCouldKill(const player_t *player)
{
    double saved = player->armortype == 1 ? BLAST / 3.0 : player->armortype == 2 ? BLAST / 2.0
                 : 0.0;

    return BLAST - SDL_min(saved, (double) player->armorpoints) >= player->health;
}

// Whether a rocket the player fired is on its way still - or pressed for,
// to leave yet (S_MISSILE1, A_GunFlash before A_FireMissile).
static boolean RocketFlying(const player_t *player)
{
    const thinker_t *thinker;

    if (player->readyweapon == wp_missile
     && player->psprites[ps_weapon].state == &states[S_MISSILE1])
    {
        return true;
    }

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        const mobj_t *mo = (const mobj_t *) thinker;

        if (thinker->function.acp1 == (actionf_p1) P_MobjThinker && mo->type == MT_ROCKET
         && mo->target == player->mo && (mo->flags & MF_MISSILE))
        {
            return true;
        }
    }

    return false;
}

// Whether a shot along the facing could set off a barrel whose chain would
// hurt the player: one the shot could graze - within the weapon's spread
// (none when accurate), and a margin, of the facing, in reach of the shot -
// before the target or behind it, where a miss flies on to. A rocket also
// sets off barrels near where it lands (impact), and grazes them with its
// radius.
static boolean BarrelAtRisk(const player_t *player, k_vec2_t from, double facing,
                            const weapon_t *weapon, k_vec2_t impact, boolean accurate)
{
    double gun = GunHeight(player->mo);
    int i;

    for (i = 0; i < num_barrels; ++i)
    {
        const barrel_t *barrel = &barrels[i];
        double distance, spread;

        if (!barrel->live || !chain_near[barrel->chain])
        {
            continue;
        }

        if (weapon->weapon == wp_missile && AxisDistance(barrel->at, impact) < BARREL_CHAIN)
        {
            return true;
        }

        distance = SDL_max(Distance(from, barrel->at), 1.0);
        spread = (accurate ? 0.0 : weapon->spread * K_PI / 180.0)
               + atan2(BARREL_RADIUS + BARREL_MARGIN
                       + (weapon->weapon == wp_missile ? ROCKET_RADIUS : 0.0), distance);

        if (fabs(Wrap(atan2(barrel->at.y - from.y, barrel->at.x - from.x) - facing)) < spread
         && K_Sight_Aim(from.x, from.y, gun, barrel->at.x, barrel->at.y, barrel->z,
                        barrel->z + BARREL_HEIGHT))
        {
            return true;
        }
    }

    return false;
}

// Where a shot pressed for now leaves from, and which way: the weapon's lead
// tics later (A_FireShotgun three tics after the press), the player running
// on as fast, the aim on what it is fired at, there by then (the user, E1M7:
// running past a barrel 40 units off, the bot pressed fire at a zombieman
// with the barrel clear of the shotgun's spread; three tics and 20 units on
// the pellets left with the barrel in it, and its blast took 76).
static void ShotLeaves(const k_pose_t *pose, const weapon_t *weapon, k_vec2_t at,
                       k_vec2_t *from, double *facing)
{
    from->x = pose->x + pose->momx * weapon->lead;
    from->y = pose->y + pose->momy * weapon->lead;
    *facing = atan2(at.y - from->y, at.x - from->x);
}

// Whether a barrel of the chain is near the player at the spot (BarrelNear):
// within BLAST_SAFE and in sight, as the brain picks its spots to shoot from
// (k_brain.c BarrelSpots). Without the sight, a spot out of a barrel's sight
// but within BLAST_SAFE of it was picked and never fired from (Doom II
// MAP23's exit: 10 s at each of two spots, 20 s lost; MUJDOOM MAP01's
// barrel before switch 275).
static boolean ChainNearAt(int chain, k_vec2_t at, const mobj_t *player_mo)
{
    int i;

    for (i = 0; i < num_barrels; ++i)
    {
        if (barrels[i].chain == chain && BarrelNear(&barrels[i], at, player_mo))
        {
            return true;
        }
    }

    return false;
}

// The press is read (the weapon is ready for it): the aim holds on what it
// is fired at until the shot leaves (HeldAim).
static void Pressed(const player_t *player, const weapon_t *weapon, const mobj_t *mo,
                    k_vec2_t at, int tic)
{
    if (WeaponReady(player))
    {
        ++status.shots;
        shot_mo = mo;
        shot_tic = tic + weapon->lead;
        shot_at = at;

        if (weapon->weapon == wp_bfg)
        {
            bfg_mo = mo;
        }
    }
}

// Where a rocket fired along the angle, level, would burst: at a wall, a
// barrel or a monster, its box against it. Returns how far it flies.
static double RocketBurst(const player_t *player, k_vec2_t from, double angle, k_vec2_t *at)
{
    double ux = cos(angle), uy = sin(angle);
    double spawn = ToMap(player->mo->z) + MISSILE_SPAWN;
    double wide = ROCKET_RADIUS * (fabs(ux) + fabs(uy));
    double far = 16.0;
    int i, side;
    boolean clear = true;

    while (clear && far < SPLASH_FAR)
    {
        for (side = -1; side <= 1; side += 2)
        {
            double ox = from.x - uy * wide * side, oy = from.y + ux * wide * side;

            clear &= K_Sight_Aim(ox, oy, spawn + 4.0, ox + ux * (far + 8.0),
                                 oy + uy * (far + 8.0), spawn, spawn + 8.0) != 0;
        }

        far += clear ? 8.0 : 0.0;
    }

    for (i = 0; i < num_barrels + num_monsters; ++i)
    {
        k_vec2_t there = i < num_barrels ? barrels[i].at : monsters[i - num_barrels].at;
        double radius = (i < num_barrels ? BARREL_RADIUS : monsters[i - num_barrels].radius)
                      + ROCKET_RADIUS;
        double along = (there.x - from.x) * ux + (there.y - from.y) * uy;
        double across = fabs((there.y - from.y) * ux - (there.x - from.x) * uy);

        if (along > 0.0 && across < radius * (fabs(ux) + fabs(uy)))
        {
            far = SDL_min(far, SDL_max(along - radius, 0.0));
        }
    }

    at->x = from.x + ux * far;
    at->y = from.y + uy * far;
    return far;
}

// Whether a rocket fired along the angle sets off the chain from afar
// (SPLASH_REACH) - and, should the engine's autoaim turn it aside at a barrel
// (P_SpawnPlayerMissile: 5.6 degrees either way), none the nearer.
static boolean SplashClear(const player_t *player, k_vec2_t from, double angle, int chain,
                           k_vec2_t *at)
{
    double safe = SafeBurst(player, NULL), turned = 5.625 * K_PI / 180.0;
    int i, side;

    RocketBurst(player, from, angle, at);

    if (AxisDistance(from, *at) < safe)
    {
        return false;
    }

    for (i = 0; i < num_barrels; ++i)
    {
        double off = atan2(barrels[i].at.y - from.y, barrels[i].at.x - from.x);
        double half = atan2(BARREL_RADIUS * 1.5, SDL_max(Distance(from, barrels[i].at), 1.0));

        for (side = -1; barrels[i].live && side <= 1; side += 2)
        {
            k_vec2_t aside;

            if (fabs(Wrap(angle + side * turned - off)) < half)
            {
                RocketBurst(player, from, angle + side * turned, &aside);

                if (AxisDistance(from, aside) < safe)
                {
                    return false;
                }
            }
        }
    }

    for (i = 0; i < num_barrels; ++i)
    {
        if (barrels[i].live && barrels[i].chain == chain
         && AxisDistance(*at, barrels[i].at) < SPLASH_REACH
         && K_Sight_Check(at->x, at->y, ToMap(player->mo->z) + MISSILE_SPAWN, barrels[i].at.x,
                          barrels[i].at.y, barrels[i].z, barrels[i].z + BARREL_HEIGHT))
        {
            return true;
        }
    }

    return false;
}

// Each tic, the barrel chosen: whether one in the way is to be set off by a
// rocket past it (SPLASH_REACH), and where that goes, the nearest way to it.
// Only with nothing else to pop it. Too close for a rocket at the barrel
// itself (PopWeapon: none) is no matter: this one bursts farther off.
static void UpdateSplash(const player_t *player, k_vec2_t me)
{
    const barrel_t *barrel = barrel_target >= 0 ? &barrels[barrel_target] : NULL;
    const weapon_t *pop = NULL;
    double toward, distance;
    boolean was = splash;
    int k;

    if (barrel == NULL || barrel_why != BARREL_BLOCKING
     || !CanFire(player, WeaponOf(wp_missile)) || SoulNear())
    {
        splash = false;
        return;
    }

    distance = Distance(me, barrel->at);
    pop = PopWeapon(player, distance);

    if (pop != NULL && pop->weapon != wp_missile)
    {
        splash = false;
        return;
    }

    if (leveltime - splash_tic < SPLASH_TICS)
    {
        return;
    }

    splash_tic = leveltime;
    toward = atan2(barrel->at.y - me.y, barrel->at.x - me.x);
    splash = false;

    if (pop != NULL && RocketClear(player, me, toward, distance, BARREL_RADIUS,
                                   distance - BARREL_RADIUS - ROCKET_RADIUS,
                                   barrel->z + BARREL_HEIGHT * 0.5, NULL))
    {
        return;
    }

    for (k = 0; k <= 2 * SPLASH_TURN / SPLASH_STEP && !splash; ++k)
    {
        double turn = (k + 1) / 2 * SPLASH_STEP * (k % 2 ? 1.0 : -1.0) * K_PI / 180.0;

        splash = SplashClear(player, me, toward + turn, barrel->chain, &splash_at);
    }

    if (splash && !was)
    {
        K_Log(K_LOG_COMBAT, K_LOG_INFO, "nothing but rockets left, no clear shot at the barrel at "
              "(%.0f,%.0f) - one past it, to burst at (%.0f,%.0f), %.0f units off", barrel->at.x,
              barrel->at.y, splash_at.x, splash_at.y, AxisDistance(me, splash_at));
    }
}

// Firing at the barrel shot at: with the weapon in hand, or, at one in the
// way, one that pops it. Pistol and chaingun only from the ready state, so
// the bullet goes straight. Not where the shot leaves from (ShotLeaves)
// near its chain.
static void FireAtBarrel(const player_t *player, const k_pose_t *pose, int tic,
                         k_command_t *command)
{
    const barrel_t *barrel = &barrels[barrel_target];
    const weapon_t *weapon = WeaponOf(player->readyweapon);
    const weapon_t *pop = NULL;
    k_vec2_t from = { pose->x, pose->y };
    double distance = SDL_max(Distance(from, barrel->at), 1.0);
    k_vec2_t leaves;
    double facing, tolerance, leaves_facing;

    // One in the way: a gun first. A rocket is held back near the player's own
    // walls and barrels (Doom II MAP23: aimed at the barrel before the exit
    // with the rocket launcher in hand, for 6 minutes, never fired).
    if (barrel_why == BARREL_BLOCKING)
    {
        pop = splash ? WeaponOf(wp_missile) : PopWeapon(player, distance);
    }

    if (barrel_why == BARREL_BLOCKING && !(splash && weapon == pop)
     && (!CanPop(player, weapon, distance)
         || (pop != NULL && pop != weapon
             && (weapon->weapon == wp_missile || (weapon->flies && !pop->flies)))))
    {
        if (pop != NULL && player->pendingweapon == wp_nochange
         && leveltime - last_switch >= SWITCH_TICS)
        {
            command->change = 1;
            command->weapon = pop->slot;
            last_switch = leveltime;
            K_Log(K_LOG_COMBAT, K_LOG_INFO, "bringing up the %s for the barrel at (%.0f,%.0f)",
                  pop->name, barrel->at.x, barrel->at.y);
        }

        return;
    }

    if (weapon == NULL || !CanFire(player, weapon))
    {
        return;
    }

    facing = pose->angle + command->turn / ANGLETURN_PER_RADIAN;
    tolerance = SDL_max(atan2(BARREL_RADIUS * AIM_SHARE, distance), MIN_TOLERANCE);

    // A rocket past it.
    if (splash && weapon->weapon == wp_missile)
    {
        k_vec2_t burst;

        if (WeaponReady(player) && !player->attackdown && !RocketFlying(player)
         && fabs(Wrap(atan2(splash_at.y - from.y, splash_at.x - from.x) - facing)) <= tolerance
         && !ChainNearAt(barrel->chain, from, player->mo)
         && SplashClear(player, from, facing, barrel->chain, &burst)
         && !BarrelAtRisk(player, from, facing, weapon, burst, true))
        {
            command->attack = 1;
            Pressed(player, weapon, barrel->mo, splash_at, tic);
        }

        return;
    }

    ShotLeaves(pose, weapon, barrel->at, &leaves, &leaves_facing);

    if (fabs(Wrap(atan2(barrel->at.y - from.y, barrel->at.x - from.x) - facing)) > tolerance
     || ((weapon->taps || weapon->weapon == wp_missile) && !WeaponReady(player))
     || (weapon->weapon == wp_missile && player->attackdown)
     || (weapon->weapon == wp_missile && player->powers[pw_invulnerability] < INVULN_LEFT
         && (!RocketClear(player, from, facing, distance, BARREL_RADIUS,
                          distance - BARREL_RADIUS - ROCKET_RADIUS,
                          barrel->z + BARREL_HEIGHT * 0.5, NULL)
             || !RocketClear(player, leaves, leaves_facing, Distance(leaves, barrel->at),
                             BARREL_RADIUS, Distance(leaves, barrel->at) - BARREL_RADIUS
                             - ROCKET_RADIUS, barrel->z + BARREL_HEIGHT * 0.5, NULL)))
     || ChainNearAt(barrel->chain, leaves, player->mo)
     || BarrelAtRisk(player, from, facing, weapon, barrel->at, weapon->taps)
     || BarrelAtRisk(player, leaves, leaves_facing, weapon, barrel->at, weapon->taps)
     || !K_Sight_Aim(from.x, from.y, GunHeight(player->mo),
                     from.x + cos(facing) * (distance - BARREL_RADIUS),
                     from.y + sin(facing) * (distance - BARREL_RADIUS), barrel->z,
                     barrel->z + BARREL_HEIGHT))
    {
        return;
    }

    command->attack = 1;
    Pressed(player, weapon, barrel->mo, barrel->at, tic);
}

// Between fights, nothing shot at: a gun in hand running low put away for
// the spare (RunningLow), so the switch is not left for the next fight.
static void SpareSwitch(const player_t *player, k_command_t *command)
{
    const weapon_t *weapon = WeaponOf(player->readyweapon);
    const weapon_t *spare;

    if (weapon == NULL || battle || player->pendingweapon != wp_nochange
     || leveltime - last_switch < SWITCH_TICS || !RunningLow(player, weapon)
     || K_Nav_GetStatus()->action == K_ACTION_SHOOT
     || (spare = SpareFor(player, weapon)) == NULL)
    {
        return;
    }

    command->change = 1;
    command->weapon = spare->slot;
    last_switch = leveltime;
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "putting the %s away between fights, %d rounds left - "
          "bringing up the %s", weapon->name, player->ammo[weaponinfo[weapon->weapon].ammo],
          spare->name);
}

// Between fights, quiet for SNIPE_CALM, nothing shot at: the plain shotgun
// put away for the super shotgun (PAIR_NEAR) - their key brings it up.
static void PairSwitch(const player_t *player, k_command_t *command)
{
    if (player->readyweapon != wp_shotgun || player->pendingweapon != wp_nochange
     || !player->weaponowned[wp_supershotgun] || !CanFire(player, WeaponOf(wp_supershotgun))
     || battle || leveltime - last_switch < SWITCH_TICS || leveltime - unclear_tic < SNIPE_CALM
     || K_Nav_GetStatus()->action == K_ACTION_SHOOT)
    {
        return;
    }

    command->change = 1;
    command->weapon = wp_shotgun;
    last_switch = leveltime;
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "putting the shotgun away between fights - bringing up "
          "the super shotgun");
}

void K_Combat_Fire(int tic, k_command_t *command)
{
    const player_t *player = &players[consoleplayer];
    const k_monster_t *monster;
    const weapon_t *weapon;
    k_pose_t pose;
    k_vec2_t from, at, leaves, leaves_at;
    double distance, facing, tolerance, leaves_facing;
    boolean accurate;

    if (status.target < 0 && barrel_target < 0 && !status.died && !command->use
     && !command->attack && !command->change)
    {
        SpareSwitch(player, command);
    }

    if (status.target < 0 && barrel_target < 0 && !status.died && !command->use
     && !command->attack && !command->change)
    {
        PairSwitch(player, command);
    }

    // At a gun switch nav has the weapon it needs up; not while fighting,
    // when nav waits.
    if ((status.target < 0 && barrel_target < 0) || status.died || command->use
     || command->attack || command->change
     || (!battle && K_Nav_GetStatus()->action == K_ACTION_SHOOT) || !K_Nav_Predict(tic, &pose))
    {
        return;
    }

    if (barrel_target >= 0)
    {
        FireAtBarrel(player, &pose, tic, command);
        return;
    }

    monster = &monsters[status.target];

    // The weapon first; nothing is fired while it changes.
    if (wanted >= 0 && wanted != player->readyweapon)
    {
        if (player->pendingweapon == wp_nochange && leveltime - last_switch >= SWITCH_TICS)
        {
            command->change = 1;
            command->weapon = WeaponOf(wanted)->slot;
            last_switch = leveltime;
            if (volley && target_mo == volley_aim && wanted == wp_missile)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "bringing up the %s for the %s, %.0f units off - "
                      "a volley at a pack of %d", WeaponOf(wanted)->name, monster->name,
                      monster->distance, volley_count);
            }
            else if (wanted_group > 0)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "bringing up the %s for the %s, %.0f units off - "
                      "a group shot, %d of them", WeaponOf(wanted)->name, monster->name,
                      monster->distance, wanted_group);
            }
            else if (wanted_pair)
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "bringing up the %s for the %s, %.0f units off - %s",
                      WeaponOf(wanted)->name, monster->name, monster->distance,
                      wanted == wp_supershotgun ? "a tough one close"
                      : SpawnHealth(monster->type) <= LAST_HEALTH
                      ? "one of the weakest, not worth two shells of the super shotgun"
                      : "too far off for the super shotgun's spread");
            }
            else
            {
                K_Log(K_LOG_COMBAT, K_LOG_INFO, "bringing up the %s for the %s, %.0f units off",
                      WeaponOf(wanted)->name, monster->name, monster->distance);
            }
        }

        return;
    }

    weapon = WeaponOf(player->readyweapon);

    if (weapon == NULL || !CanFire(player, weapon))
    {
        return;
    }

    // The rocket launcher and the BFG fire only on a fresh press
    // (A_WeaponReady: not while attackdown): fire held on from before is
    // let go for a tic first (Doom II MAP10: fire held on from the shotgun
    // through the BFG picked up, it never fired, a demon biting the bot for
    // 5 s). And they are pressed only when ready, never held on: held,
    // A_ReFire fires again at the end of the shot, a press not looked at
    // where that rocket or ball leaves, and with no aim held for it (E1M9:
    // one left 33 degrees off, the target dead, into a wall 93 off -
    // killed; BFG_HOLD).
    if ((weapon->weapon == wp_missile || weapon->weapon == wp_bfg) && player->attackdown
     && WeaponReady(player))
    {
        return;
    }

    if ((weapon->weapon == wp_missile || weapon->weapon == wp_bfg) && !WeaponReady(player))
    {
        return;
    }

    // A BFG ball only where its spray can be stayed for (BFG_SUFFER): not
    // while ducking, with a duck due within its wind-up that the spray would
    // not hold off, retreating or running for an item (MAP13: pressed with a
    // duck due, the ball left into the wall ducked behind, 28 off).
    if (weapon->weapon == wp_bfg && (ducking || bfg_duck_soon || retreating || escape))
    {
        return;
    }

    from.x = pose.x;
    from.y = pose.y;
    at = TargetAt(tic);
    distance = Distance(from, at);
    facing = pose.angle + command->turn / ANGLETURN_PER_RADIAN;
    tolerance = SDL_max(atan2(monster->radius * AIM_SHARE, distance), MIN_TOLERANCE);
    leaves_at = TargetAt(tic + weapon->lead);
    ShotLeaves(&pose, weapon, leaves_at, &leaves, &leaves_facing);
    accurate = weapon->taps && player->refire == 0;

    // The plasma rifle mid-burst (PLASMA_HOLD).
    if (weapon->weapon == wp_plasma && player->psprites[ps_weapon].state == &states[S_PLASMA1]
     && fabs(Wrap(atan2(at.y - from.y, at.x - from.x) - facing)) <= tolerance * PLASMA_HOLD
     && !BarrelAtRisk(player, from, facing, weapon, at, accurate)
     && BallClear(player, from, facing, monster, weapon))
    {
        command->attack = 1;
        return;
    }

    // Checked where the press is read and where the shot leaves.
    if (fabs(Wrap(atan2(at.y - from.y, at.x - from.x) - facing)) > tolerance
     || (weapon->reach > 0.0 && distance > weapon->reach)
     || (weapon->weapon == wp_missile && player->powers[pw_invulnerability] < INVULN_LEFT
         && (!RocketSafe(player, from, facing, monster, distance)
             || !RocketSafe(player, leaves, leaves_facing, monster,
                            Distance(leaves, leaves_at))
             || ducking || duck_soon || retreating || dodging || escape
             || (BlastCouldKill(player)
                 && (!battle || distance - monster->radius
                                < RocketMin(player, monster, cos(facing), sin(facing))
                                  + ROCKET_ROOM))))
     || BarrelAtRisk(player, from, facing, weapon, at, accurate)
     || BarrelAtRisk(player, leaves, leaves_facing, weapon, leaves_at, accurate)
     || (weapon->taps && distance > TAP_DISTANCE && !WeaponReady(player))
     || !LineOfFire(player, from, facing, monster)
     || (weapon->flies && !BallClear(player, from, facing, monster, weapon)))
    {
        return;
    }

    command->attack = 1;
    Pressed(player, weapon, target_mo, at, tic);
}

double K_Combat_Danger(double x, double y, double floor, double *boss, double *firepower)
{
    const player_t *player = &players[consoleplayer];
    k_vec2_t at = { x, y };
    double danger = 0.0;
    int i;

    *boss = 0.0;

    if (firepower != NULL)
    {
        *firepower = 0.0;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double cost = K_Combat_MonsterCost(i);
        double distance = Distance(monster->at, at);
        boolean left = LeftAlone(i);
        double share, in_hand;

        // Out of sight of the spot, awake and near, one that could walk
        // there comes all the same (the user, MUJDOOM MAP02: the megasphere
        // among two barons and two hell knights, awake beside it behind the
        // pillars, was "guarded: 10").
        if (cost <= 0.0 || distance > DANGER_REACH
         || (!(left && monster->awake && distance <= HOPELESS_NEAR)
             && !K_Sight_Check(monster->at.x, monster->at.y, monster->z + monster->height * 0.75,
                               x, y, floor, floor + PLAYER_HEIGHT)
             && !(monster->awake && !monster->infighting && distance <= LURK_REACH
                  && WayClear(monster, monster_mobjs[i], at, false))))
        {
            continue;
        }

        share = distance <= DANGER_FULL
              ? 1.0 : (DANGER_REACH - distance) / (DANGER_REACH - DANGER_FULL);

        if (!monster->awake && distance > 1e-6
         && fabs(Wrap(atan2(y - monster->at.y, x - monster->at.x) - monster->angle)) > K_PI / 2.0)
        {
            share *= ASLEEP_AWAY;
        }

        danger += cost * share;

        if (monster->type == MT_CYBORG || monster->type == MT_SPIDER || left)
        {
            *boss += cost * share;
        }

        if (firepower != NULL && SpawnHealth(monster->type) > WEAK_HEALTH && player->mo != NULL)
        {
            in_hand = InHand(player, monster);
            *firepower += share * (in_hand > 0.0 ? SDL_min(monster->health / in_hand, FIREPOWER_ALL)
                                                 : FIREPOWER_ALL);
        }
    }

    return danger;
}

double K_Combat_CageDanger(int cage, double *firepower, int *count, int *kind)
{
    const player_t *player = &players[consoleplayer];
    double danger = 0.0, most = -1.0;
    int i;

    if (firepower != NULL)
    {
        *firepower = 0.0;
    }

    if (count != NULL)
    {
        *count = 0;
    }

    if (kind != NULL)
    {
        *kind = -1;
    }

    for (i = 0; i < num_monsters && cage >= 0; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double cost = Kind(monster->type)->cost, in_hand;

        if (cost <= 0.0
         || K_Specials_Cage((int) (monster_mobjs[i]->subsector->sector - sectors)) != cage)
        {
            continue;
        }

        danger += cost;

        if (count != NULL)
        {
            ++*count;
        }

        if (kind != NULL && cost > most)
        {
            most = cost;
            *kind = monster->type;
        }

        if (firepower != NULL && SpawnHealth(monster->type) > WEAK_HEALTH && player->mo != NULL)
        {
            in_hand = InHand(player, monster);
            *firepower += in_hand > 0.0 ? SDL_min(monster->health / in_hand, FIREPOWER_ALL)
                                        : FIREPOWER_ALL;
        }
    }

    return danger;
}

double K_Combat_Standing(double x, double y, double floor, int cage, double *firepower)
{
    const player_t *player = &players[consoleplayer];
    k_vec2_t at = { x, y };
    double danger = 0.0, in_hand;
    int i;

    *firepower = 0.0;

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double cost = K_Combat_MonsterCost(i);

        if (cost <= 0.0
         || (!(cage >= 0
               && K_Specials_Cage((int) (monster_mobjs[i]->subsector->sector - sectors)) == cage)
             && (Distance(monster->at, at) > GUARD_NEAR
                 || !K_Sight_Check(monster->at.x, monster->at.y,
                                   monster->z + monster->height * 0.75, x, y, floor,
                                   floor + PLAYER_HEIGHT))))
        {
            continue;
        }

        danger += cost;

        if (SpawnHealth(monster->type) > WEAK_HEALTH && player->mo != NULL)
        {
            in_hand = InHand(player, monster);
            *firepower += in_hand > 0.0 ? SDL_min(monster->health / in_hand, FIREPOWER_ALL)
                                        : FIREPOWER_ALL;
        }
    }

    return danger;
}

double K_Combat_Means(void)
{
    const player_t *player = &players[consoleplayer];
    double share = player->armortype >= 2 ? 0.5 : player->armortype == 1 ? 1.0 / 3.0 : 0.0;

    return player->health + SDL_min(player->armorpoints, player->health * share / (1.0 - share));
}

// What the rounds of each ammo type could do from the guns held, the weapon
// given too (NUMWEAPONS for none): by the best of them, from KEEP_AWAY off a
// monster GAIN_RADIUS wide (K_Combat_FirepowerGain).
static double RoundsInHand(const player_t *player, const int *ammo, int given)
{
    double best[NUMAMMO] = { 0.0 }, can = 0.0;
    int i, a;

    for (i = 0; i < arrlen(weapons); ++i)
    {
        const weapon_t *weapon = &weapons[i];
        ammotype_t type = weaponinfo[weapon->weapon].ammo;

        if (type != am_noammo && weapon->reach <= 0.0
         && (player->weaponowned[weapon->weapon] || (int) weapon->weapon == given))
        {
            best[type] = SDL_max(best[type], weapon->damage / weapon->shot
                                             * (weapon->flies ? FLIES_HIT
                                                : HitShare(weapon, KEEP_AWAY, GAIN_RADIUS)));
        }
    }

    for (a = 0; a < NUMAMMO; ++a)
    {
        can += ammo[a] * best[a];
    }

    return can;
}

double K_Combat_FirepowerGain(const int *rounds, int weapon)
{
    const player_t *player = &players[consoleplayer];
    int now[NUMAMMO], after[NUMAMMO];
    double before, gained;
    int a;

    for (a = 0; a < NUMAMMO; ++a)
    {
        now[a] = player->ammo[a];
        after[a] = player->ammo[a] + rounds[a];
    }

    before = RoundsInHand(player, now, NUMWEAPONS);
    gained = RoundsInHand(player, after, weapon) - before;

    if (gained <= 0.0)
    {
        return 0.0;
    }

    return before > 0.0 ? SDL_min(gained / before, FIREPOWER_ALL) : FIREPOWER_ALL;
}

int K_Combat_MonstersWithin(double reach)
{
    int count = 0;
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].visible && monsters[i].distance < reach)
        {
            ++count;
        }
    }

    return count;
}

int K_Combat_MonstersAhead(void)
{
    const player_t *player = &players[consoleplayer];
    k_vec2_t me, at;
    int point;
    boolean shut;

    if (holding)
    {
        return hold_area;
    }

    if (player->mo == NULL)
    {
        return -1;
    }

    // Found, it stays while a fight goes on: the monsters and the player move
    // about in it, and it may go from ahead (E3M3: running for shells at
    // firepower CRITICAL, a fight with a baron begun for the room ahead was
    // broken off for the run at once and begun again, eight times in 4 s,
    // the run taking the bot into the baron's claws).
    if (battle && ahead_area >= 0)
    {
        return ahead_area;
    }

    me.x = ToMap(player->mo->x);
    me.y = ToMap(player->mo->y);
    ahead_area = UnsafeAhead(me, HOLD_AHEAD, K_Area_Of(K_Map_CellAt(me.x, me.y)), -1, &at,
                             &point, &shut);
    return ahead_area;
}

int K_Combat_ToughOnWay(void)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    const mobj_t *player_mo = players[consoleplayer].mo;
    int best = -1, i, k;

    if (path == NULL || nav->state != K_NAV_DRIVING || player_mo == NULL)
    {
        return -1;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        double keep = SDL_max(Kind(monster->type)->keep, KEEP_AWAY);
        k_vec2_t from = { ToMap(player_mo->x), ToMap(player_mo->y) };
        double along = 0.0;

        if (!WaryOf(i) || (best >= 0 && monster->distance >= monsters[best].distance))
        {
            continue;
        }

        // The route ahead, out to WARY_REACH along it, within its keep.
        for (k = SDL_max(nav->target, 0); k < path->num_points && along <= WARY_REACH; ++k)
        {
            if (SegmentDistance(from, path->points[k], monster->at) < keep)
            {
                best = i;
                break;
            }

            along += Distance(from, path->points[k]);
            from = path->points[k];
        }
    }

    return best;
}

int K_Combat_WayBarred(void)
{
    const k_navstatus_t *nav = K_Nav_GetStatus();
    const k_path_t *path = K_Nav_GetPath();
    const mobj_t *player_mo = players[consoleplayer].mo;
    int best = -1, i, k;

    if (path == NULL || nav->state != K_NAV_DRIVING || player_mo == NULL)
    {
        return -1;
    }

    for (i = 0; i < num_monsters; ++i)
    {
        const k_monster_t *monster = &monsters[i];
        k_vec2_t from = { ToMap(player_mo->x), ToMap(player_mo->y) };
        double cost = Kind(monster->type)->cost, along = 0.0;

        if (!monster->awake || cost < BARRED_COST || cost >= HARD_ONE
         || (best >= 0 && monster->distance >= monsters[best].distance))
        {
            continue;
        }

        for (k = SDL_max(nav->target, 0); k < path->num_points && along <= BARRED_WAY; ++k)
        {
            if (SegmentDistance(from, path->points[k], monster->at) < BARRED_REACH)
            {
                best = i;
                break;
            }

            along += Distance(from, path->points[k]);
            from = path->points[k];
        }
    }

    return best;
}

int K_Combat_Beats(int weapon)
{
    return weapon >= 0 && weapon < NUMWEAPONS && beats[weapon];
}

void K_Combat_Needed(int type)
{
    needed = type;
}

int K_Combat_Hopeless(int type)
{
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monsters[i].type == type && LeftAlone(i))
        {
            return true;
        }
    }

    return false;
}

int K_Combat_HardFight(void)
{
    return leveltime - hard_seen <= HARD_LINGER;
}

int K_Combat_Boss(void)
{
    return leveltime - boss_seen <= BOSS_LINGER ? boss_type : -1;
}

int K_Combat_Chasing(void)
{
    return players[consoleplayer].powers[pw_invulnerability] >= CHASE_LEFT;
}

int K_Combat_Invulnerable(void)
{
    return players[consoleplayer].powers[pw_invulnerability] >= INVULN_BOLD;
}

int K_Combat_Outmatched(void)
{
    return outmatched;
}

int K_Combat_OnSpot(double x, double y)
{
    int best = -1, i;

    for (i = 0; i < num_monsters; ++i)
    {
        double block = monsters[i].radius + PLAYER_RADIUS;

        if (SpawnHealth(monsters[i].type) >= TOUGH_HEALTH
         && fabs(monsters[i].at.x - x) < block && fabs(monsters[i].at.y - y) < block
         && (best < 0 || SpawnHealth(monsters[i].type) > SpawnHealth(best)))
        {
            best = monsters[i].type;
        }
    }

    return best;
}

void K_Combat_Telefrag(int on, double x, double y)
{
    telefrag_on = on != 0;
    telefrag_at.x = x;
    telefrag_at.y = y;
    telefrag_area = on ? K_Area_Of(K_Map_CellAt(x, y)) : -1;
}

void K_Combat_Hurry(int on)
{
    hurry = on != 0;
}

void K_Combat_Crushing(int line)
{
    crushing_line = line;
}

void K_Combat_Escape(const char *why)
{
    escape = why != NULL;

    if (escape)
    {
        M_StringCopy(escape_why, why, sizeof(escape_why));
    }
}

void K_Combat_ShootBarrel(int on, double x, double y)
{
    blocking_wanted = on != 0;
    blocking_at.x = x;
    blocking_at.y = y;
}

void K_Combat_ExitLeft(double left)
{
    exit_left = left;
}

int K_Combat_RunPast(void)
{
    return leveltime < past_until;
}

int K_Combat_AmongBarrels(void)
{
    return minefield;
}

int K_Combat_ThickWithBarrels(double x, double y)
{
    k_vec2_t at = { x, y };
    int count = 0, i;

    for (i = 0; i < num_barrels && num_monsters > 0; ++i)
    {
        count += barrels[i].live && AxisDistance(barrels[i].at, at) < MINE_THICK;
    }

    return count >= MINE_BARRELS;
}

int K_Combat_BlastsPending(double x, double y, double reach)
{
    k_vec2_t at = { x, y };
    int count = 0, i;

    for (i = 0; i < num_barrels; ++i)
    {
        count += !barrels[i].live && AxisDistance(barrels[i].at, at) < reach;
    }

    return count;
}

int K_Combat_Giants(void)
{
    return giants_mo[0] != NULL;
}

int K_Combat_GiantSpots(const k_vec2_t **spots, const double **costs)
{
    *spots = giant_spots;
    *costs = giant_costs;
    return num_giant_spots;
}

double K_Combat_GiantDistance(double x, double y)
{
    k_vec2_t at = { x, y };
    double nearest = 1e30;
    int i;

    for (i = 0; i < num_monsters; ++i)
    {
        if (monster_mobjs[i] == giants_mo[0] || monster_mobjs[i] == giants_mo[1])
        {
            nearest = SDL_min(nearest, Distance(at, monsters[i].at));
        }
    }

    return nearest;
}

void K_Combat_NoGiantSpot(void)
{
    DropGiants("no way to a spot to set them on each other from", GIANT_NO_WAY);
}

void K_Combat_LogSummary(void)
{
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "projectiles this level: %d hits for %d health, %d of them "
          "seen in time to dodge (%d health, %d foreseen and taken); stepped out of their way "
          "%d times out of fights", status.missile_hits, status.missile_damage,
          status.dodgeable_hits, status.dodgeable_damage, status.foreseen_hits, status.dodges);
    K_Log(K_LOG_COMBAT, K_LOG_INFO, "rocket volleys this level: %d, %d rockets fired, %d killed "
          "meanwhile", volleys_made, volley_rounds,
          volley_killed + (volley ? players[consoleplayer].killcount - volley_kills : 0));
}

int K_Combat_Move(double *vx, double *vy)
{
    if (!battle && !dodging && !holding && !ledge_holding && !ducking && !wary_waiting)
    {
        return 0;
    }

    *vx = move.x;
    *vy = move.y;
    return 1;
}

const char *K_Combat_KindName(int type)
{
    return Kind(type)->name;
}

double K_Combat_KindCost(int type)
{
    return Kind(type)->cost;
}

int K_Combat_Weak(int type)
{
    return SpawnHealth(type) <= WEAK_HEALTH;
}

double K_Combat_MonsterCost(int index)
{
    return Kind(monsters[index].type)->cost * (LeftAlone(index) ? HOPELESS_DANGER : 1.0);
}

int K_Combat_MonsterCount(void)
{
    return num_monsters;
}

const k_monster_t *K_Combat_Monster(int index)
{
    return &monsters[index];
}

int K_Combat_ProjectileCount(void)
{
    return num_projectiles;
}

const k_projectile_t *K_Combat_Projectile(int index)
{
    return &projectiles[index];
}

const k_combatstatus_t *K_Combat_GetStatus(void)
{
    return &status;
}
