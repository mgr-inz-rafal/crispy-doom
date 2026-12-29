//
// DESCRIPTION:
//	Karp demo mode: -karpdemo plays on by itself,
//	level after level, for as long as the game runs - an exhibition PC
//	showing Doom all day. Each level's start is saved; a death loads it
//	again with another salt; intermissions are gone through with fire, text
//	screens move on by themselves; the end of an episode starts the next
//	(after the last, the first), or with -karpepisodeend stay, stays on its
//	end screen.
//
//	Plain C types only.
//

#ifndef __K_DEMO__
#define __K_DEMO__

#ifdef __cplusplus
extern "C" {
#endif

// Turns demo mode on; logged.
void K_Demo_Enable(void);

// -karpdemoload: the slot of the last level start saved, to load at the
// start; -1 if there is no such save.
int K_Demo_ResumeSlot(void);

// -karpepisodeend: whether the end screen of an episode (Doom II's after
// MAP30) stays on, instead of the next episode starting after it.
void K_Demo_SetStay(int on);

int K_Demo_Enabled(void);

// Whether the bot is trapped for good and the level is about to be tried
// again (k_demo.c: TRAPPED_WARN): for the overlay to say so.
int K_Demo_Trapped(void);

// End of P_SetupLevel, after Karp has built its copy of the level.
void K_Demo_LevelLoaded(void);

// After a savegame has been loaded, Karp's copy rebuilt from it.
void K_Demo_GameLoaded(void);

// Once a game tic, after G_Ticker and the bot's own tic.
void K_Demo_Tick(void);

// Whether fire is pressed in the command being built: an intermission gone
// through as a player would (K_Demo_Tick). True once for each press.
int K_Demo_Fire(void);

#ifdef __cplusplus
}
#endif

#endif
