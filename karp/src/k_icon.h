//
// DESCRIPTION:
//	Karp's way to beat Doom II MAP30, the Icon of Sin: the one map whose
//	end no general rule finds. Its numbers are the map's own.
//
//	Plain C types only.
//

#ifndef __K_ICON__
#define __K_ICON__

#include "k_map.h"
#include "k_nav.h"

#ifdef __cplusplus
extern "C" {
#endif

// Called on every level load.
void K_Icon_Reset(void);

// The pillar the boss brain is shot from (a sector), -1 on any other map.
int K_Icon_Pillar(void);

// Whether the switch has raised the pillar, or is raising it: only then do
// its lift rides pass the height the brain is shot from.
int K_Icon_Raised(void);

// The middle of the pillar, where to board it, and the boss brain. False on
// any other map.
int K_Icon_Spot(k_vec2_t *at, k_vec2_t *brain);

// Whether the player stands on the pillar, its middle over the edge or not.
int K_Icon_Aboard(void);

// Riding the pillar and shooting the brain, on or off: on, k_icon.c moves
// the player and fires (K_Icon_BuildCommand), not nav and combat.
void K_Icon_Ride(int on);
int K_Icon_Riding(void);

void K_Icon_BuildCommand(int tic, k_command_t *command);

#ifdef __cplusplus
}
#endif

#endif
