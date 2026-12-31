//
// DESCRIPTION:
//	Karp - autonomous single-player bot.
//
//	The only Karp header the engine includes. Every hook is a no-op
//	unless -autoplay or -karpconsole was given.
//

#ifndef __KARP__
#define __KARP__

#include "doomtype.h"
#include "d_ticcmd.h"

// -autoplay: the bot drives the player.
void K_EnableAutoplay(void);

// -karpconsole: open the Karp Console window.
void K_EnableConsole(void);

// -quitonexit: quit as soon as a level is finished (for test runs).
void K_EnableQuitOnExit(void);

// -karpsalt [seed]: runs differ, from the seed given or the clock.
void K_EnableSalt(void);

// -karpexit default|random|secret|normal: which exit the bot takes
// (k_brain.h).
void K_EnableExitChoice(void);

// -karpattitude default|explorer: how the bot goes through a level
// (k_brain.h).
void K_EnableAttitude(void);

// -karpdemo: the bot plays on by itself, episode after episode (k_demo.h); implies
// -autoplay and salt, starts a game at once, overrides -quitonexit.
void K_EnableDemo(void);

// -karpdemoload: demo mode resumed - the save slot to load at the start, the
// last level start demo mode saved (where a run was left off); -1 if there
// is none, the game then starting as -karpdemo starts it.
int K_DemoLoadSlot(void);

// -karpepisodeend next|stay: what demo mode does once an episode ends (Doom
// II: after MAP30) - start the next one, or stay on the end screen.
void K_EnableEpisodeEnd(void);

// -karpoverlay: the Karp logo and a line saying what the bot is about, over
// the game (k_overlay.h).
void K_EnableOverlay(void);

// -karpidfa: every level begins with what crispy's IDFA cheat gives - every
// weapon, a backpack, full ammo, blue armour at 200; no keys. For watching
// the bot take on maps far beyond a pistol start (custom maps).
void K_EnableIdfa(void);

// Right after I_InitGraphics: opens the console, sets the overlay up.
void K_PostVideoInit(void);

// Once per rendered frame: redraws the console (rate-limited).
void K_Frame(void);

// End of P_SetupLevel: rebuilds Karp's copy of the level.
void K_LevelLoaded(void);

// P_RemoveMobj, before the thing goes: while the bot plays, nothing refers to
// a monster removed any more. Vanilla leaves such references, to memory soon
// freed: a barrel remembers whose shot set it off, and blew up with a crash
// once that lost soul was gone (Doom II MAP23).
struct mobj_s;
void K_ThingRemoved(const struct mobj_s *mo);

// End of G_DoLoadGame: rebuilds it again from the world the savegame
// restored (P_SetupLevel ran before, on the level as it starts; every
// thing and mover has been replaced since).
void K_GameLoaded(void);

// Once per game tic, after G_Ticker: the bot thinks on the fresh state.
void K_Ticker(void);

// End of G_BuildTiccmd: while the bot owns the controls, writes its input
// into the command built for the tic maketic.
void K_BuildTiccmd(ticcmd_t *cmd, int maketic);

// Whether the bot drives the player right now: -autoplay, in a level, no
// menu or pause, player alive. Human movement and mouse look are ignored
// while it does.
boolean K_OwnsControls(void);

boolean K_AutoplayEnabled(void);

// WI_drawStats: whether crispy's tally after an episode's last level waits
// for fire like any other intermission, not leaving once counted - in demo
// mode, which presses it (k_demo.h).
boolean K_HoldsTally(void);

#endif
