# Karp - Stage 1 Plan: "Go To Location"

> Status: approved; M0-M6 implemented, plus doors and lifts, GO TO EXIT, the goal stack and
> teleporters; now playing through Doom II map by map (section 4). Combat, the next stage, is
> planned in section 7.
> All Karp code lives under `karp/`; engine edits are single-line hooks tagged `// [Karp]`.

## 1. Context

Karp is an autonomous single-player Doom bot built into this crispy-doom fork. The long-term bot
navigates a live world (moving monsters, doors, lifts), solves the simple key/switch puzzles, and
picks what to do from a priority list (e.g. "hurt -> go get a medkit"). The bot always has full
knowledge of the map (no blind exploration).

Stage 1 builds the skeleton every later stage stands on:

1. New param `-autoplay` (used with `-warp`) turns the bot on.
2. New param `-karpconsole` opens a separate **Karp Console** window.
3. The console decodes the loaded map and draws it top-down (automap style).
4. Clicking a spot in the console sets the bot priority to **GO TO LOCATION**.
5. The bot plans a path over the map's floor (convex cells derived from subsectors) and drives
   the player there.

Stage 1 assumptions: no monsters (`-nomonsters`), no doors/lifts/switches on the route, no
jumps over gaps (an M6 follow-up). Static geometry only. The first version planned no player-width handling at all;
the M6 drive test showed it is needed (gaps narrower than the player, solid things, narrow
ledges), so it comes in the M6 follow-ups (section 4).

Decisions taken with the user:
- Console UI: **Dear ImGui** in a second SDL2 window, same process. ImGui is vendored, because the
  vcpkg `imgui` port has dropped its SDL2 backends.
- Map data: read from the **engine's loaded level** after `P_SetupLevel`, so every node format
  crispy supports comes for free. Karp builds its own derived data on top.
- Under `-autoplay` the **bot always owns movement**: human movement, turning and fire input is
  discarded while in a level. Menu, pause, save and quit keys keep working.
- **Karp never changes crispy's configuration**, not even temporarily. Fullscreen or windowed is
  the user's choice (Alt+Enter toggles it as usual). If a fullscreen game covers the console, the
  user can switch to windowed mode or move the console to another display.
- The console is **opt-in** via `-karpconsole`. Without it no second window is created, and Karp
  logs to stdout and `karp.log` only.
- The console **remembers its monitor, position, size and maximized state** between sessions. They
  are saved in Karp's own `karp.cfg`, never in `crispy-doom.cfg`.
- The bot plays **only through input commands** (`ticcmd_t`), exactly like a human on keyboard and
  mouse, so it stays network- and demo-compatible (section 2.4).
- The console has an always-visible **rolling log** of what the bot is doing and thinking.

## 2. Architecture

```
            engine (C)                                  karp (C, console in C++)
  +---------------------------+            +------------------------------------------+
  | D_DoomMain  params -------+--enable--->| karp.c      state, lifecycle, gate,       |
  | D_DoomLoop  after gfx ----+--video---->|             SDL event filter             |
  | P_SetupLevel end ---------+--level---->| k_map.c     geometry snapshot, subsector |
  | RunTic after G_Ticker ----+--think---->|             polygons, nav graph          |
  | G_BuildTiccmd end --------+--command-->| k_path.c    A* over the cell graph       |
  | D_RunFrame ---------------+--frame---->| k_nav.c     path follow + steering       |
  | I_GetEvent (fn pointer) --+--filter--->| k_brain.c   priorities (IDLE, GOTO)      |
  +---------------------------+            | k_log.c     rolling log                   |
                                           | k_console.cpp  ImGui window (map, tabs)  |
                                           +------------------------------------------+
```

Single-threaded: everything runs on the main thread inside the existing game loop.

**Per tic - think** (`K_Ticker`, after `G_Ticker`): read the fresh world state; the brain picks
the active priority; nav tracks path progress, detects off-path/stuck and replans. Runs exactly once
per game tic.

**Per command - act** (`K_BuildTiccmd`, end of `G_BuildTiccmd`): the controller turns the current
waypoint into `forwardmove`/`sidemove`/`angleturn`, the same fields keyboard, mouse and joystick
produce. The command then travels the normal input path: local command queue -> network (in
netgames) -> `G_Ticker` on every machine -> demo recording.

**Per frame** (`K_Frame`): redraw the console (rate-limited).

**Language split:** all bot logic is C99 (matches the codebase, can include engine headers).
`k_console.cpp` is the only C++ file besides ImGui. It must **not** include engine headers. It talks
only to Karp's public headers (`k_map.h`, `k_brain.h`, `k_nav.h`, `k_log.h`), which use plain C
types (`double`, `int`) and `extern "C"` guards. That keeps the engine headers away from the C++
compiler and the console decoupled from engine internals.

### 2.1 Files

```
karp/
  CMakeLists.txt              adds karp sources + vendored imgui to the crispy-doom target
  docs/plan.md                this document
  src/
    karp.h / karp.c           engine-facing API (the only Karp header engine files include);
                              global state, gate, SDL event filter
    k_map.h / k_map.c         map reader + floor cells (convex pieces of subsector floor)
    k_graph.h / k_graph.c     navigation graph: portals, adjacency, live passability
    k_path.h / k_path.c       A* pathfinder
    k_nav.h / k_nav.c         path following, steering controller, stuck detection
    k_brain.h / k_brain.c     priority system
    k_log.h / k_log.c         rolling log (console pane, stdout, karp.log)
    k_settings.h / k_settings.c  Karp's own persistent settings (karp.cfg), e.g. console placement
    k_specials.h / k_specials.c  what lines and things do: exit lines, lines that move sectors
                                 (switches, walk-over lines), keys lying in the level
    k_trace.h / k_trace.c     player trace: what a human driving does, in the log
    k_demo.h / k_demo.c       demo mode (-karpdemo): plays on for ever, level saves, retries
    k_overlay.h / k_overlay.c  the overlay (-karpoverlay): logo and a line on what the bot does
    k_console.h / k_console.cpp  Karp Console (SDL window, ImGui, map canvas, tabs, log pane)
  assets/karp_logo.png        the overlay's logo, copied next to the executable by the build
  third_party/imgui/          Dear ImGui v1.93.0 (latest release at plan time): core files,
                              backends/imgui_impl_sdl2.*, backends/imgui_impl_sdlrenderer2.*,
                              LICENSE.txt, VERSION
  third_party/stb/            stb_image.h v2.31 (PNG only, for the logo), VERSION
```

### 2.2 Engine hooks (complete list)

| # | Where | Hook | Purpose |
|---|---|---|---|
| H1 | `src/doom/d_main.c` after the `-warp` block (:2327) | Three `//!` doc blocks (`@category game`) + `if (M_CheckParm("-autoplay")) K_EnableAutoplay();`, `if (M_CheckParm("-karpconsole")) K_EnableConsole();` and `if (M_CheckParm("-quitonexit")) K_EnableQuitOnExit();` | Turn the bot and/or the console on, and let test runs end by themselves. Warn if `-autoplay` is used without `-warp` (the bot still activates on any level). |
| H2 | `src/doom/d_main.c` `D_GrabMouseCallback`, after the menu/pause check (:517) | `if (K_OwnsControls()) return false;` | While the bot drives there is nothing for the mouse to do, so a windowed game leaves the cursor free to reach the console. A fullscreen game still grabs (crispy decides that before asking the callback); Alt+Tab releases it. |
| H3 | `src/doom/d_main.c` `D_DoomLoop`, right after `I_InitGraphics()` (:611) | `K_PostVideoInit();` | With `-karpconsole`: create the console and install the event filter. Whenever Karp is on: register `I_AtExit(K_Shutdown, true)` |
| H4 | `src/doom/p_setup.c` end of `P_SetupLevel`, before the closing brace (:1402) | `K_LevelLoaded();` | Rebuild the map snapshot and nav graph, reset brain and nav, bump the level generation |
| H5 | `src/doom/d_net.c` `RunTic`, after `G_Ticker()` (:93) | `K_Ticker();` | Think once per game tic on fresh state (read-only) |
| H6 | `src/doom/g_game.c` end of `G_BuildTiccmd`, after the lowres block (between :981 and :982) | `K_BuildTiccmd(cmd, maketic);` | Write the bot's input into the command before it enters the network layer (section 3.6) |
| H7 | `src/doom/g_game.c` `G_PrepTiccmd`, right after the `strafe` declaration (:1398) | `if (K_OwnsControls()) { mousex = mousey = 0; return; }` | Skip crispy's per-frame mouse look while the bot drives. Without it, moving the mouse over the focused game window turns the view until the next tic, then the bot's command snaps it back. |
| H8 | `src/doom/d_main.c` `D_RunFrame`: end of function (after :584) and before the wipe-branch `return` (:548) | `K_Frame();` | Redraw the console (rate-limited); the second call keeps it alive during screen melts |
| H10 | `src/doom/d_main.c` after the `-karpsalt` block | `//!` doc block + `if (M_CheckParm("-karpdemo")) K_EnableDemo();` | Demo mode (3.11) |
| H11 | `src/doom/g_game.c` end of `G_DoLoadGame` | `K_GameLoaded();` | Rebuild Karp's copy of the level from the world a savegame restored: H4 ran inside `G_InitNew`, before every thing and mover was replaced |
| H12 | `src/doom/wi_stuff.c` `WI_drawStats`, crispy's early exit from the tally after ExM8 | `&& !K_HoldsTally()` | In demo mode that tally waits for fire like any other intermission (3.11), not leaving the moment it is counted |
| H9 | `src/i_video.c` / `i_video.h` (shared by all games) | `I_SetEventFilter(fn)`; call `if (event_filter && event_filter(&sdlevent)) continue;` at the top of the `SDL_PollEvent` loop in `I_GetEvent` (:474); `I_GetWindow()` accessor (`struct SDL_Window;` forward declaration, since i_video.h does not include SDL.h) | Route console events to Karp. Only Doom registers a filter, and only with `-karpconsole`; otherwise it stays NULL. |
| H13 | `src/i_video.c` / `i_video.h` (shared by all games): `I_SetOverlayDrawer(fn)`; `I_FinishUpdate` calls it after the frame is copied and before `SDL_RenderPresent`, and the screenshot code after its copy of the frame (`struct SDL_Renderer;` forward declaration); `src/doom/d_main.c` after the `-karpdemo` block: `//!` doc block + `if (M_CheckParm("-karpoverlay")) K_EnableOverlay();` | Draw the overlay (3.12) over each frame and over screenshots, in the window's own pixels. Only Doom registers a drawer, and only with `-karpoverlay`; otherwise it stays NULL. |
| H14 | `src/doom/d_main.c` after the `-karpoverlay` block | `//!` doc block + `if (M_CheckParm("-karpidfa")) K_EnableIdfa();` | Every level begun with IDFA's arsenal (`karp.c` `GiveIdfa`, from H4 and H11): every weapon the game has, a backpack, full ammo, blue armour at 200, no keys (the user, 2026-11-27: to test with, and to watch the bot beat much harder, custom maps) |

`karp.h` is included only by the five doom files above (`d_main.c`, `p_setup.c`, `d_net.c`,
`g_game.c`, `wi_stuff.c`). H9 and H13 are generic and do not reference Karp. None of the hooks
write a configuration variable.

Ordering note: with `-warp`, `G_InitNew` (and so `P_SetupLevel`/H4) runs inside `D_DoomMain`
(`d_main.c:2481`), **before** `D_DoomLoop` creates any window. Map building must therefore not
depend on the console. The console just draws whatever map data exists when it opens.

### 2.3 Build

- Top-level `CMakeLists.txt`: add `enable_language(CXX)` before the `add_subdirectory` loop, and
  `add_subdirectory(karp)` after it (2 lines).
- `karp/CMakeLists.txt`:
  - `target_sources("${PROGRAM_PREFIX}doom" PRIVATE ...)` with **absolute** paths.
    `cmake_minimum_required(3.7.2)` leaves CMP0076 OLD, so relative paths would not resolve as
    expected. Calling `target_sources` from another directory is allowed; only
    `target_link_libraries` had that restriction.
  - `target_include_directories` for `karp/src`, `karp/third_party/imgui`, `src`, `src/doom`.
  - Add `karp/src` to the `doom` static library's include path (for `karp.h`).
  - `target_compile_features(... cxx_std_17)`.
- Sources go straight into the executable, so there is no doom <-> karp static-lib link cycle.
  CMake's MSVC C++ defaults (`/EHsc /GR`, `/MD`) match the C side, and the `SDL2main` WinMain is
  unaffected.
- Only `crispy-doom.exe` gets Karp; Heretic, Hexen and Strife are untouched.
- Autotools is not supported for Karp (the doom-lib hooks would fail to link there). CMake/MSVC
  only, as in `karp/docs/README-build.md`.
- `docs/params.md` (upstream, hand-written) is left alone. The `//!` block keeps docgen happy.

### 2.4 Input-only rule (network and demo safety)

In a netgame every machine runs the same simulation, and only `ticcmd_t` input travels between
them. A bot that touched the world any other way would desync the game (and break demos). So:

1. **Karp acts only by filling `ticcmd_t` in `G_BuildTiccmd`.** The command then goes through the
   normal path: command queue -> `NET_CL_SendTiccmd` -> every machine's `G_Ticker`. This is why
   the bot does not override the command in `G_Ticker`: that runs after the network layer, so only
   the local copy would change.
2. **Command values stay within human input ranges:** `forwardmove` +-50 (above that crispy flags
   "turbo"), `sidemove` +-40, any `angleturn` (a mouse can produce any turn), standard `buttons`
   bits. Fractional values are what an analog stick plus mouse produce.
3. **Karp never modifies game state**: no writes to mobjs, sectors, players or globals, and no calls
   with side effects. In particular:
   - never call `P_Random` (it shares the synchronised RNG);
   - never call `P_CheckPosition`/`P_TryMove` (they pick up items and move things);
   - never call `P_PathTraverse`/`P_CheckSight` (they bump `validcount`);
   - never call `R_PointToAngle2` (it overwrites `viewx`/`viewy`); use `atan2` on doubles.

   Pure lookups such as `R_PointInSubsector` are fine. Karp answers geometry queries from its own
   `k_map` data.
4. **Think and act from the local player's view only** (`consoleplayer`), so in a future netgame
   each machine can run its own bot for its own player.

Demo mode (3.11) is the one exception to rule 3: between levels and after a death it works the
game as a player at the menu would - saves, loads, moves past an intermission or a text screen,
starts a new game (`G_SaveGame`, `G_LoadGame`, `G_WorldDone`, `G_DeferedInitNew`,
`F_StartCast`). Never inside a level's simulation, and never in a netgame.

Stage 1 still refuses to drive in netgames (the activity gate requires `!netgame`; Karp logs this
once and stays idle), simply because it is untested there. The architecture above keeps lifting that guard a later-stage task, not a
redesign.

## 3. Modules

### 3.1 `karp.c` - glue, lifecycle, event filter

- Two independent switches:
  - `K_EnableAutoplay()` sets `karp_autoplay`: the bot drives the player;
  - `K_EnableConsole()` sets `karp_console`: the console window opens.

  Karp is "on" when either is set. With neither set, every hook is a no-op, so a normal run behaves
  exactly like upstream crispy.

  | Params | Result |
  |---|---|
  | `-autoplay -karpconsole` | The bot heads for the level's exit (GO TO EXIT, 3.5); a click on the map sends it somewhere else first |
  | `-autoplay` | The same without the console; it logs to stdout and `karp.log` |
  | `-karpconsole` | Viewer: the human plays normally. Clicks plan and draw a path, but nothing drives the player. Useful for debugging the map reader and pathfinder. |

  `-quitonexit` (any combination) quits the game as soon as a level is finished, so a test run
  ends by itself and leaves a complete `karp.log`. Test runs on real maps use the normal game
  (no fast-forwarding), so they can be watched: `-warp NN -nomonsters -autoplay -karpconsole
  -quitonexit`.
- **No configuration changes.** Karp never writes `fullscreen`, `use_mouse`, window sizes or any
  other crispy config variable, not even temporarily. Video mode and the game window stay entirely
  under the user's control. Karp's own preferences live in its own file, `karp.cfg` (3.9).
- `K_PostVideoInit()`:
  - with `-karpconsole`: load `karp.cfg`, open the console (3.7) and install the event filter;
  - whenever Karp is on: register `I_AtExit(K_Shutdown, true)`. It runs before
    `I_ShutdownGraphics`, which would otherwise destroy every SDL window via `SDL_QuitSubSystem`.
- `K_Shutdown()`: save `karp.cfg` if anything changed, clear the event filter, shut down ImGui,
  destroy the console renderer and window.
- The log has its own exit handler (`K_Log_Shutdown`), registered as soon as either switch is
  enabled. Because it is registered earliest it runs last, so `karp.log` captures everything said
  while shutting down.
- **Activity gate**, exposed as `K_OwnsControls()` (used by H2, H5, H6, H7):
  `karp_autoplay && !netgame && gamestate == GS_LEVEL && gameaction == ga_nothing && !paused
   && !menuactive && !demoplayback && players[consoleplayer].mo && playerstate == PST_LIVE`.
  Never cache `players[consoleplayer].mo` across tics; loading a savegame replaces it.
- **Event filter** (only installed with `-karpconsole`; called for every SDL event in `I_GetEvent`):
  - any event whose `windowID` is the console's: feed `ImGui_ImplSDL2_ProcessEvent`, consume.
    Keyboard events carry the focused window's ID, so keys typed in the console never reach the game;
  - `SDL_WINDOWEVENT_CLOSE` on the console: hide the window (never destroy it), consume;
  - `SDL_WINDOWEVENT_CLOSE` on the game window: post `ev_quit` with `D_PostEvent`, do not consume.
    With two windows SDL only sends `SDL_QUIT` when the last window closes, and a hidden window
    still counts. Without this the game's X button stops working; with it you get the normal quit
    prompt;
  - everything else, Alt+Enter included, goes to the game unchanged.

### 3.2 `k_map.c` - map reader

Built in `K_LevelLoaded()` from the engine globals (`vertexes`, `lines`, `sides`, `sectors`, `segs`,
`subsectors`, `nodes`; `r_state.h:77-96`). All level memory is `PU_LEVEL` and is freed on the next
load, so Karp rebuilds everything on every `P_SetupLevel` into its own `malloc`ed arrays.
Coordinates are converted from `fixed_t` to `double` map units.
- Use `vertex_t.x/.y`, never the render-only `r_x/r_y` (slime-trail nudged).
- A subsector's sector is `subsector_t.sector`, never a seg's `frontsector`.

Output (`k_map_t`, plain C types):
- `lines[]`: endpoints, flags, special, front/back sector index. `K_Map_LineClass()` gives the
  automap-style draw class (one-sided, floor change, ceiling change, plain two-sided) from live
  sector heights, so a door or lift changes colour as it moves.
- `K_Map_GetPlayer()`: the local player's live position, facing, momentum, the floor it stands on
  and the cell it stands on (`K_Map_StandingCell`, below), and how long it stays frozen after a
  teleport (read-only).
- `sectors[]`: index into engine `sectors[]`. Heights are read **live**: floors will move in later
  stages, and loading a savegame changes heights after `P_SetupLevel`.
- `cells[]`: convex pieces of floor, each with its subsector, polygon, area-weighted centroid and
  bbox, and the block whose square it lies under, if any. These are the nodes of the navigation
  graph (see below).
- `blocks[]`: the solid things that are not monsters (see below).
- `subsectors[]`: sector index, its range of cells, total floor area and centroid, and flags.
- Map bounds for the console view.

The navigation graph (portals, adjacency, passability) lives in its own module, `k_graph.c`
(3.2.1).

**Floor cells.** In vanilla nodes a subsector's segs only cover its linedef edges; edges along
partition lines are missing, and nothing in the engine rebuilds them. One algorithm handles any
node format:
1. Start with the map bbox, padded, as a polygon.
2. Recurse from the root node (`numnodes-1`). At each node, split the polygon by the partition line
   (`x, y, dx, dy`): the right side goes to `children[0]`, the left side to `children[1]`. This
   matches `R_PointOnSide`, which returns 0 for points right of `(dx,dy)`. Stop at
   `children & NF_SUBSECTOR` (`0x80000000`). The result is the leaf's **BSP region**.
3. Split the region by **every linedef that passes through it** into convex pieces.
4. Classify each piece by the sector at its centroid (see below). Floor pieces become cells; void
   pieces are dropped.
5. A map with `numnodes == 0` (a single subsector) uses the bbox as its region.

Why split by all lines through the region, and not just clip by the leaf's own segs (the first
version, M3)? A subsector's **segs** are guaranteed convex, but its **floor** is not, and its
region need not stop at its own walls:
- a wall corner or stub inside the region leaves floor beside the wall, past the end of its line,
  which clipping by that line's half-plane throws away;
- void is never visible, so nodebuilders give it to whichever leaf is convenient, beyond walls
  whose segs belong to other leaves; clipping by the leaf's own segs keeps that void as "floor".
The M4 hole check (3.2.1) found both: holes of up to 1,000+ units of border.

**Solid things (blocks).** A solid thing stops the player at the square of its radius plus the
player's, at any height (`PIT_CheckThing`; Karp supports vanilla levels only, so crispy's walk
over/under option stays off), and the engine does not slide the player along it as along a
wall. At level load every solid thing that is not a monster becomes a **block**: decorations
(torches, lamps, columns, trees, hanging bodies), barrels, voodoo dolls (`k_block_t`: its centre,
radius, and whether it is a barrel). Monsters (`MF_COUNTKILL`, lost souls) move about: they are
steered round, not built into the map. Each floor piece a block's square overlaps is cut into
the piece under the square and up to four round it (edge by edge round the square, what lies
beyond the edge is kept and the rest goes on), so the square is cut out like a pillar and
everything built for walls works round it: portals, narrow crossings, pinches, waypoints kept
clear (3.2.1). The cells under a square stay, though: a block is judged live
(`K_Map_BlockStands`, once a tic), by looking for a solid thing of its type within 4 units of
where it stood, in the blockmap, never by pointer (a removed thing's memory is used again). A
barrel that blows up is gone, and one pushed further off its square counts as gone too (then an
obstacle that moves, like a monster). `K_Map_CellBlock` gives the standing block over a cell;
crossing into such a cell is blocked (3.2.1). Blocks are bucketed in a 128-unit grid
(`K_Map_BlocksNear`). Doom II has 0-63 per map, most of them decorations; MAP23 has 208
barrels, and its cells go from 200 to 1,696.

**Sector at a point** (`SectorAtPoint`): a ray from the point finds the first linedef it hits; the
point is in that line's front sector if it is on the line's right, else its back sector, and in
void if that is a one-sided line seen from behind (or nothing is hit). Three rays at
non-axis-aligned angles vote. An even-odd test over sector outlines was tried first, but vanilla
maps have unclosed sector outlines that flip its parity and drop real floor; the ray test is local,
so a gap somewhere else in an outline cannot fool it.

**Leaves without floor.** A polygon has "no usable floor" when its area is below 0.01 or its
average width (area over half the perimeter) is under 1 map unit; nothing fits there, since the
player is 32 units wide. Each leaf is classified:
- **No area** (harmless, no cells): the BSP region itself has no usable floor. These are leaves
  from splitting twice along the same line, and hairline slivers from vertex rounding.
- **Behind walls** (harmless, no cells): every piece of the region is void, e.g. inside a pillar.
- **Split** (informational): the floor is not convex, or holds a solid thing, and needs several
  cells.
- **Other-sector floor** (informational): some piece lies, by the surrounding lines, in a
  different sector than the leaf's (sector tricks, buggy nodes). The engine uses the leaf's sector
  for floor height there, so the graph does too.

Measured on 100 maps (Doom, Doom II, Plutonia; ~54,000 subsectors, ~52,000 cells): 0 unreached
subsectors and 0 centroid mismatches on every map; under 60 subsectors are split. Builds take
1-70 ms per map (the ray test checks every linedef; a line grid can cut this if ever needed).
Extended node formats and UDMF are out of scope (the user's decision): maps can always be rebuilt
with a better nodebuilder if needed.

**Load-time sanity checks** (shown in the console's Map tab and logged): leaves without area,
behind walls, split, with other-sector floor; subsectors not reachable through the BSP tree; cells
whose centroid `R_PointInSubsector` places in another subsector; build time. The first few
problems of each kind are logged individually with their location.

`K_Map_CellAt(x, y)` finds a point's subsector via `R_PointInSubsector` (a pure lookup), then the
cell of that subsector containing the point (within 1 unit), or -1 when the point is in the void.
If that subsector has no such cell (a hairline sliver without floor, or a point just across a
partition line), it falls back to any cell within 1 unit. `K_Map_NearestCell(x, y, max)` scans
all cells for the nearest one within a distance; the pathfinder uses it when the player stands on
one of the few holes in the mesh. `K_Map_SubsectorAt` wraps `K_Map_CellAt`. The console's hover
info and click validation use them.

**Where the player stands** (`K_Map_StandingCell`). The engine stands the player on the highest
floor under its 32x32 box (`mo->floorz`), not on the floor under its centre: with its centre just
over the edge of a ledge, it still stands on the ledge. The cell containing the centre is then the
one below, and judged from there the ledge is a step too high, so every route from it looked
blocked (Doom II MAP03: the bot drifted a unit off a 32-wide strip on its way to a teleporter, and
every goal failed). So when the player's floor is more than a step (24) above the floor under its
centre, the player's cell is the nearest cell under its box that has that floor. Up to a step,
the centre's cell is kept: the player can step back up from it, and a cell under the box can be
too small to plan from (Doom II MAP05: an 8-unit ledge in front of a door, with every way out of
it too narrow). Route progress and the start of every plan use this cell, and the Bot tab shows
it.

**Cells too thin to stand in** (`K_Map_CellFloor`). The same rule makes some cells' own floors
unreachable: where every corner of a cell is within the box's reach of a two-sided line with a
floor more than a step above the cell's (the reach is convex, so the corners are enough), the box
is over that floor wherever the centre is in the cell, and the player stands on it there. Such a
cell takes that floor wherever a cell's floor is asked for: the player's cell, the crossings
(heights and width), the path's walls and nav's careful points. Walking onto it from the higher
floor is level, walking off its far side is a drop, and from its own floor there is no way in.
Doom II MAP25: the only ways off the start platform are a blood channel (272) ending in a niche 16
wide (sector 41, floor -72), and past the niche a teleporter pad on the niche's floor, entered
from behind (so it does not teleport), with a pit round it. Karp put the player down in the niche,
where the channel's edge was a wall 16 from line 523 into the pad, so every way out was too
narrow. Now the player walks off the channel's end, stays up on 272 over the niche and drops at
line 523, as in the engine (the user: a plain step off the ledge, nothing to jump). Only floors
that never move count, the cell's and the higher one (no tag: every line that moves a floor finds
it by its tag), so lifts are judged by their sectors' floors as ever: MAP12's perpetual lifts have
thin edges 64 below the switch alcoves beside them, and MAP05 a strip 16 deep in front of a raised
lift whose face is its switch; both broke when their cells stood on the higher floor. Only cells
at most 48 wide (32 by 32 turned 45 degrees, the widest the reach gets across a line) are looked
at. The console's hover info shows such a cell's floor ("too thin: stood on at ...").

#### 3.2.1 `k_graph.c` - navigation graph

**Portals.** Two cells are neighbours where their edges lie on the same line, run in opposite
directions (all cells are counter-clockwise) and overlap by at least 1 unit; each overlap is a
portal segment, which path smoothing will need later. Vanilla nodebuilders round split vertices
to whole units, so a seg (and an edge built from it) can sit at a very slightly different angle
from its linedef. So only the **shared stretch** has to lie on both edges: within 1 unit of the
other edge at its middle and 2 units at its ends. Requiring the whole of a long line to be within
tolerance failed on long lines; a thin wall still never matches, as it is off by its full
thickness everywhere. The distance is to the other edge **segment**, not its infinite line, and
the stretch must be at least 1 unit long measured along both edges. Without that, two edges
meeting nearly at right angles could share a short bogus stretch beyond the end of one of them;
the M5 pathfinder test found such portals, with their middles outside one of their cells.
Edges and linedefs are bucketed in a uniform 128-unit grid. Each portal records the two-sided
linedef it runs along, or -1 when both cells are in the same sector. A portal that runs along
several collinear lines is **split** where each line starts (`SplitPortals`), so every portal
runs along one line and is judged by it: its special, whether it blocks the player. Doom II MAP12
has a diagonal key door between two short jambs on the same line; the portal had recorded a
jamb, so the door looked like a closed sector that nothing opens.

**Passability** of a portal, leaving a given cell, is evaluated **live** (`K_Graph_CanCross`). It
makes doors and lifts work naturally in later stages. Each portal side is judged once a tic and
the verdict kept for that tic (`JudgeOnce`): the world changes only as it moves, and the route
searches of one tic ask of the same crossings again and again (2026-11-21, E1M9: two thirds of
a 165 ms tic). Judged afresh after the graph or a lift's turns change, and never kept while a
door is assumed open (`K_Graph_AssumeOpen`). A walk-over teleport line the player is in front of
is kept off like a wall by route clearance (`K_Graph_Clearance`), waypoints on portals and
steering, but for the teleporter the route goes by: `P_TryMove` sets one off when the box
touches it and the centre crosses its line, at any height and past its ends (2026-11-22, E4M3).
It mirrors
`P_TryMove`/`PIT_CheckLine` (`src/doom/p_map.c:212-285, 564-631`), with the sector of each cell's
subsector:
- blocked if the crossed linedef is one-sided (a map error) or has `ML_BLOCKING`;
- blocked if `floor(B) - floor(A) > 24` (step-up). This is directional: dropping down is always
  fine, because players have `MF_DROPOFF`;
- blocked if `min(ceil A, ceil B) - max(floor A, floor B) < 56` or `ceil(B) - floor(B) < 56`
  (closed doors).

**Doors and lifts** (manual ones, worked by using the line being crossed). Some blocked crossings
become passable after an action, also judged live, with the engine's own rules:
- **Door:** no headroom, but the line has a manual door special (1, 26-28, 31-34, 117, 118: the
  special is read from the engine's line, since one-shot doors lose it), the player is on its
  front side (use only works from there) and the door is the line's back sector. It opens to the
  lowest surrounding ceiling less 4 (`EV_VerticalDoor`), computed now; if that is not high enough
  the crossing stays blocked. Without the key a key door is **locked** (its own crossing kind,
  named with the key in the "no path" reason).
- **Lift:** a step too high, but the line is a lift switch (21, 62, 122, 123) tagged with the
  sector beyond, the player is on its front side, and the lift's bottom (the lowest surrounding
  floor, as `EV_DoPlat` computes it) is within 24 of the player's floor.
- **Lift ride:** a step too high off a floor that will rise to within 24: a lift that is down or
  coming back up (an active lift or plat remembers its top), or any floor on its way up (a plat
  raising it, a floor mover going up: Doom II MAP03's strip to the teleporter). A ride is not
  judged for width at the height it starts from, where the sides of the way off can be walls,
  but when it gets there. Unless it crushes, a floor stops where the player's head meets the
  ceiling (its ceiling less 56), and a lift turns straight back down there (`T_PlatRaise`): Doom
  II MAP24's red key platform tops out 48 units under its ceiling, so with the player on it, it
  rises to 120 of its 128, turns back, waits 3 seconds at the bottom and comes up again, for as
  long as the player stays on. The way off is judged where the player first can step off (the
  floor beyond less 24), not at the top, since higher up there is only less headroom.
- **Lifts that turn back:** a lift also turns back for a monster or barrel at its edge that it
  would lift into a lower ceiling (anything shootable whose box touches the lift sector is
  lifted with it). Each time one turned back on the player before it could get off (3.4),
  riding that lift counts 5 seconds more as a wait, up to 100 times, still well under a blocked
  crossing: a route another way wins once it is worth it, but where there is none the lift stays
  the way, however often it turns back. A ride on it that works clears the count.
- **Lifts that come down by themselves:** a perpetual lift (53, 87; a stopped one has no
  thinker), or one on its way down. A lift too high now to step onto, or to fit over, is a lift
  crossing if its bottom works: wait for it (no press), step on. On one that is too high to fit
  under the way off, the crossing off is a lift ride: ride it down. The wait is worked out from
  the lift's state (`T_PlatRaise`: still to go up, the wait at the top, the way down). Doom II
  MAP12's exit area is reached over perpetual lifts that go up and down all the time.
- **Floors that come down:** the same for a floor beyond on its way down (`T_MoveFloor`, a switch
  or walk-over line set it going) to within 24 of the player's floor: a lift crossing, waited at,
  not a step; and off a floor lowering to where the way off fits, a ride down. Neither, nor a lift
  coming, is judged for width before it gets there: Doom II MAP02's switches 130 and 311 lower
  bars 16 wide across a water channel (a unit a tic, 2 s to a step), whose far faces stay walls
  16 units behind the crossing while they are up. So the brain's USE TRIGGER is done right after
  the press, and the bot waits at the bar, not at the switch (MAP02 4 s faster, MAP12 3.7 s).
- Standing in a door sector means its door is open, so crossings out of one are judged with the
  door's open height: a manual door's, and that of any door already opening (a switch opened it,
  and the route goes on through it before it is fully up). The clearance check takes them as
  open too. Going in is still a door crossing to wait at.
- Each also gives the time it is expected to take: stopping and pressing (~1 second), plus the
  door's travel at 2 units/tic (8 blazing), or for a lift the trip down and up at 4 (8) and its
  3-second wait at the bottom. The pathfinder charges that time as distance (16 units a tic), so
  an open route that is not much longer still wins.

Doors and lifts worked from elsewhere (remote switches, walk-over lines) are the brain's job: it
goes and works the line first (3.5).

**Solid things** (`K_CROSS_THING`). Crossing into a cell under a standing block (3.2) is blocked,
whatever the heights say: the player gets round a solid thing, never past it, until it is gone
(a barrel blown up). Nothing the brain can do fixes it yet (shooting barrels is to come), so the
pathfinder costs it as a crossing with no fix. Blocks are obstacles in every clearance check
below (narrow crossings, pinches, waypoints, `K_Graph_Clearance`), at any height, with the
distance measured as the engine collides two boxes: the larger of the x and y distances to the
block's square. So a gap between a thing and a wall, or between two things, is judged like any
other: Doom II MAP19's rows of blue torches, 32 apart across and 48 along, are walls (their
squares, grown by the player's radius, overlap); MAP23's row of barrels north of the start, 32
apart, leaves 12-unit gaps, a fence; its rows further down leave 44, a slalom the player gets
through. Chords also start at the corners of block squares on a cell's border, since a cell
along one side of a square has the square's corners partway along an edge.

**Narrow gaps** (`K_CROSS_NARROW`). The cells treat the player as a point, so a crossing the
heights let through is still no way if it is narrower than the player: gaps between bars or
raised blocks, strips beside a pillar. A crossing is a way through only if some point on it (9
are sampled) is at least **17 units** from every obstacle: the player's radius (16) plus one, so
the narrowest gap that counts is 34. A gap exactly as wide as the player (32) needs it lined up
to the fraction of a unit; Doom II MAP02 has one the bot got stuck in. Obstacles are the lines
that stop a player standing on the crossing's floor from overlapping them (`PIT_CheckLine`): walls,
impassable lines (`ML_BLOCKING`), and two-sided lines with a side too high to step onto or too low
to fit under. Which floor: the engine stands the player on the highest floor under its box, under
the lowest ceiling. Lines before the crossing are judged from the cell the player comes from; a
line wholly past it is reached with the box over the cell beyond too, so it is judged from the
higher of the two floors and the lower of the two ceilings (only for a real step of up to 24, not
for a lift to lower or a ride up). Otherwise stairs whose steps are shallower than the player's
radius look too narrow: on Doom II MAP03 the steps are 8 high and 16 deep, and from the floor below
the first one, the second one's riser looked like a wall 16 units from the crossing. A drop is no obstacle (the player can hang over it).
A closed manual door counts as open where the player opens it on the way (otherwise a door's
faces, 8 units apart, would narrow every crossing near a doorway). That is: where the player
stands in it (or, in steering, where its box is in it); for a door set in a wall (it has a
one-sided line), where it is within 17 units of every point on the crossing, locked or not, so
that, closed, it alone would leave no way through and the player gets there only through the open
door (one-way doors leave strips 8 and 16 units deep behind them on Doom II MAP16 and MAP03;
MAP16's blue door, locked, sits at the back of an alcove 16 deep: the door's own crossing says the
key is missing); and for a door set in a wall seen across a face that opens it (a door line, from
its front side) when the player has the key it needs, if any. There is no way past a door set in a
wall but through it, so whatever its closed faces narrow is on that way (MAP01: a light sector in
the 24-deep room before the exit door; MAP24: a 17-deep alcove before an exit door). Otherwise a
closed door is a block: a way past it that it narrows leads through it, as a door crossing that
gets it opened, or past it once it is opened from a face (the brain's fix for a narrow gap, 3.5).
MAP26's yellow-key pillar, a free-standing door 16 square with door lines all round, leaves 24
units on either side in a corridor 64 wide; counted open because it could be, it was squeezed
past, never opened, and the bot stuck against it. MAP16's red-key pillar, a door opened from two
of its four faces, leaves gaps exactly as wide as the player on either side, which first looked 90
units wide with the pillar "open", so the bot never went for the red key; MAP21's yellow bars, door
faces all round, leave a gap of 24 between two of them. MAP19's gate of three key bars (8, 16 and
8 wide) leaves gaps of 8: every crossing between two bars has both within 17 units, so the
"near all along" rule counted both open and the gaps looked 64 wide, which is why that rule is
for doors set in a wall only. Judged live, so bars that lower or open widen the gap. Not covered:
a door set in a wall at one end only, with floor on its other sides, could still be squeezed past.
`K_Graph_NarrowSectors` names the sectors that narrow a gap (the far side of the obstacle lines),
so the brain can look for a line that moves them, or a door face that opens them.

**Gaps inside cells** (`K_Graph_Pinched`). A gap can also be narrower than the player inside a
cell, between two crossings that are each wide enough: MAP21's yellow bars, a closed block beside
a wall mid-cell, leave 32 units (exactly the player, so no way through), with the crossings on
either side 24 units off. In a convex cell the narrowest way across between two obstacles on its
border starts at the end of one of them: a corner, or the end of a line partway along an edge. So
at level load each cell gets chords from each such point to the nearest point of every other edge,
and to each other such point, at most 35 units long (two clearances) and not along an edge; MAP21
has 83, the regression maps 53-247. A chord is judged like a crossing, live (once a tic): too
narrow if no point on it is 17 units from every obstacle, sampled every 2 units, and also 16 units
past its ends, since the player's box can hang over open floor beyond (else every thin cell beside
a wall would look like a gap). Going through a cell from one stretch of its border to another (a
portal, or a point: the start, the goal, a teleporter's destination) is pinched if a narrow chord
has them on opposite sides. A pinch is no crossing's, but it has sectors that narrow it, found as
for a narrow crossing from the obstacle lines near its chord (`K_Graph_PinchSectors`), and the
brain can open one of those (3.5): Doom II MAP11's fence of pillars 16 apart behind the red door
leaves gaps 24 long, each pinched inside its own cell, and walk-over lines open or lower every
other pillar for a while. Until that, the fence cost as a wall, so the bot planned straight up a
136-unit step from the nukage instead, and gave up.

**Where a route crosses a portal** (`K_Graph_PortalPoint`): not always its middle, but the point
on it that is at least 24 units from every obstacle, the one nearest the middle if several are;
where no point is that clear, the clearest one. In open rooms that is the middle; next to a wall
corner it moves away from the corner, so the player does not clip it (Doom II MAP02 again).

**Teleporters** (`K_CROSS_TELEPORT`). Lines 39 (once) and 97 (repeatable) teleport the player
when crossed from their front side (125 and 126 are for monsters only). At level load the lines
are grouped by tag into **teleporters**, each with its destination found as `EV_Teleport` finds
it (the first teleport destination thing, in thinker order, in the first sector with the tag),
the way the player faces on arrival, the destination's cell and the bounding box of its lines. A
tag whose destination is missing or off the floor is logged; crossing its lines does nothing.
- A portal along a teleport line records the cell on the line's front side. Crossing out of that
  cell is a teleport if the heights and the clearance let the player across (judged as for any
  crossing, into the cell beyond the line) and the line still has its special: a once-only
  teleporter loses it when used, so this is judged live. Its "wait" is the 18 tics the player
  stands frozen on arrival.
- The player lands at the destination, not in the cell beyond the line: the search treats the
  crossing that way even when the heights block it (a teleporter on a raised ledge still leads to
  its destination once the ledge is lowered).
- The graph log counts teleporters; the graph overlay draws teleport crossings in purple and a
  dashed line from each teleporter to its destination, with a ring there.

**Hole check.** Every stretch of every cell's border should border a neighbour (a portal) or lie
along a one-sided wall. A stretch that does neither, is at least 4 units long and more than 2 units
from any wall is a **hole** in the navigation mesh (shorter gaps are rounding at corners, gaps
along a wall are hairline slivers of void). The graph also counts isolated cells and connected
components (groups joined by portals, open or not; areas reached only by teleporter form their own
groups).

Measured on the same 100 maps: 99,940 portals; **41 holes left in total** (1,033 units of
border; from ~1,600 holes in the first version), most of them under 30 units: sectors with broken
outlines that both tests read as void, narrow strips, and a few neighbouring cells whose edges did
not match. Graph builds take under 6 ms per map. E1M1: 425 portals, 0 holes, one component.

#### 3.2.2 `k_jump.c` - jumps

Designed with the user: one model for gaps narrower than the player and for running jumps;
straight runs only (vanilla maps never need strafe-running); a margin, never a jump that needs
near-perfect conditions; found at level load, judged live.
- **The run.** A jump is a straight run from a standing start, checked with the engine's own
  movement replayed on Karp's data (nothing in the game is touched, 2.4): forward thrust (50, so
  1.5625 a tic) and friction (0.90625) on the ground only, momentum capped at 30 a tic and moved
  in halves above 15 (positive moves only, as the engine does), gravity of 1 a tic (2 the first),
  and the floor and ceiling under the 32x32 box from the sector under its centre and every
  two-sided line it straddles (`P_CheckPosition`). Walls, impassable lines and standing solid
  things stop a move, as do a step over 24 and headroom under 56 (`P_TryMove`); a move stopped by
  a line slides along it, as `P_SlideMove` does (traces from the box's leading corners, up to the
  wall less a fudge, the rest along it; else one axis, then the other), and the run fails only
  where the player cannot move at all. The player stands on the highest floor under its box, so
  a gap narrower than the player needs no speed, and a wider one is flown 32 units shorter than
  it is wide: Doom II MAP02's pit is 96 wide, flown 64. Sliding gets the box round a wall's
  corner: Doom II MAP09's floors 6 and 4 touch only at a corner of door 8, closed until line 250
  past floor 4 opens it; the player slides along the door's face and steps across (the user did,
  and so does the bot now).
- **Landed** means standing, box and centre, on a floor more than 24 above the lowest one the
  centre passed over: one it could not climb to from there. Whatever lies in between is crossed
  as the engine would: one pit, or (MAP14, the user's example) a sidewalk, a low fence and water.
  Landed is not enough: the run goes on braking, 2 tics coasting (the bot's commands for them
  were built in the air, with no thrust), then full thrust against the momentum, and must stop
  (under 1 a tic, or against a wall) before the box leaves the landing floor. Doom II MAP24: a
  jump from a platform over the nukage onto a walkway 16 wide, which a player braking slides
  along but does not leave. Touching down where it could not stop, it runs on, as the engine
  carries it (the thrust goes on): Doom II MAP06's jump from a lift to the blue key, 304 units
  flown over a pit and many sectors, hops off a pillar's top 16 square, level with the lift, 8
  units out.
- **Finding them**, at level load: off every portal the floor drops more than 24 across, from
  points every 48 units along it, rays straight out and 25 and 45 degrees to either side (MAP09's
  jump out of door 33 runs along its wall onto a ledge 48 degrees off to the side), each with as
  long a run-up as the takeoff floor allows behind the edge (up to 128 units; none at all may do:
  Doom II MAP08's strip of slime 17 wide behind the yellow door leaves 22 units to take off from),
  and again with a run-up of 8. The run-up may also come from floors below the takeoff, up to a
  step below, that the player only climbs from on the way: going up a step costs no speed. Doom
  II MAP14's way to the red key is a jump out of a window, off a sill 16 deep, over a courtyard,
  a low fence and water, with the run-up in the corridor before the window. And where the start
  6 units to one side fails and the other passes, the start is moved 6 units to the passing side
  and tried once more: that window's opening is 64 wide, its edge two portals sampled 16 off its
  middle, so every start put one side of the margin into the low sill beside it. Kept if the run lands in another cell, and still lands in the
  same sector with 85% of the thrust and from starts 6 units to either side; one per pair of
  cells, the shortest, so a gap that needs little speed is taken without first backing up (MAP08's
  pillars sink once stepped on, and backing up along one cost the time it gives). MAP02: 9 jumps
  in 1.1 ms; MAP24: 64 off 500 edges in 20 ms. (A rough count over the WAD before building it:
  about 40 candidates a map, at most 173 on MAP14, a few percent of the portals: no bloat.)
- **Long run-ups.** Where neither run-up gives a jump off a point, a long one is tried: up to 320
  units, over floors within a step of one another, up or down, kept with 90% of the thrust
  instead of 85% (the user's choice), the margin each jump keeps (`k_jump_t.margin`) and is judged
  with live; however far below the takeoff it starts, each floor within a step of the last (E4M2:
  up the stairs from the start room onto the ledge, 144 over the nukage onto the cross, 2026-11-22).
  The run counts a step down or up with nothing lower passed over as more run-up, and so does nav
  (3.4): a floor walked up to is no landing. Doom II MAP20: the way to line 271 is a jump off the foot of a walkway that steps
  down from 208 to 160, 8 or 16 at a time, over 240 units of blood onto a ledge in a wall opening
  (floor 72, ceiling 200); it needs about 14 units a tic, which 128 units of level floor do not
  give. At full speed it has about 11% to spare, short of the 15% the usual margin asks (the user
  took it at a run, coming down the walkway from a teleporter). Only edges with no jump get one,
  so the jumps found before stay as they were. MAP20: 112 jumps, 41 more as if moved, 150 ms
  (113 before).
- **A fall is no jump.** A run that falls is not kept: walking off the ledge gets there too.
  MAP25's way off the start platform was first taken as drops past a cell with no room to stand
  in, kept as jumps; the user found them awkward (planned diagonally into a wall, landing only by
  sliding down it, where a plain step off the ledge does), and they doubled the jumps (MAP14 152
  to 303, the search up to 0.5 s on MAP24). Replaced by cells too thin to stand in (3.2), with
  which walking gets there.
- **Doors on the run-up.** While the player is still on the takeoff floor, manual doors count as
  open (at their open height): its box can overlap a door it came through, and standing there
  holds it open. MAP08's hop onto the first sinking pillar starts from a strip 8 wide behind the
  red door, itself 8 thick and closed at level load, so the box at every start overlapped the
  closed door. Past the takeoff floor, doors are as they are. The run-up's centre never crosses a
  door's side, though: it can start in a door, never behind one, since nav would not know to open
  the door on the way.
- **Again when a sector stops moving.** A door that opened or a floor that rose can make jumps the
  heights at level load did not (MAP08: the jump back from the yellow key's ledge, behind a door
  closed at load). Once a tic the graph notes the sectors with a mover; when one stops, the edges
  within 512 units of it are searched again (`K_Jump_FindNear`). Jumps already found stay as they
  are, new ones are added as portals after them, and the links are rebuilt ("sector 84 stopped
  moving: 1 new jumps").
- **As if a sector had moved.** That is too late when the brain must move the sector first to
  have the jump at all: Doom II MAP09's way to the yellow key takes three jumps that do not exist
  at level load. One lands on floor 6 once switch 126 raises it, one runs out of door 33 once
  switch 157 opens it, and one steps from the top of stairs that line 380 builds onto the sill of
  door 101, which switch 455 opens. So at level load, after the search above, each sector a line
  moves is searched round again (its edges within 512 units) as if it were where the line sends
  it (`K_Specials_MoverTarget`, from the special as the engine works it out: a door 4 under the
  lowest neighbouring ceiling, a floor to the next floor up, the lowest or highest neighbouring
  floor, by 24, 32 or 512, a step of stairs along the chain; not lifts, which come back, nor
  donuts or raising to a texture), with every door open (manual ones and those a line opens).
  Kept only if the run goes over that sector, and only between cells no jump joins yet: one that
  works as things are is better. Its start and landing cells are those the player stands on by the
  floors of the search (`K_Map_StandingCellOn`, the rule of `K_Map_StandingCell` with the heights
  as if moved), not the cells under its centre: Doom II MAP11's strip 20, between a closet and the
  nukage, is lowered by switch 615, and the jump off it to the walkway started at the strip's
  edge with its centre over the nukage, so it was a jump from the nukage's cell; the bot waded in
  to take it and missed it again and again. Such a jump records the sector, its heights then, and
  the first door it went through that is closed. It does not work as things are, so it is a
  blocked crossing (`K_CROSS_GAP`) whose fix moves the sector there, then opens that door (3.5).
  MAP09: 53 jumps, and 35 more once one of 25 sectors has moved, in 100 ms.
- **In the graph** a jump is a portal of its own after the shared stretches of border
  (`k_portal_t.jump`), linked from its run-up's cell only: `a` is the run-up's start, `b` the
  touchdown. Judged live, once a tic, by running it again with full and 85% thrust (heights
  move, a solid thing can stand in the way): `K_CROSS_JUMP` if it works, else `K_CROSS_GAP`, a
  blocked crossing the brain can fix: raise the takeoff floor back to where the jump was found,
  or lower the landing (MAP08: walk-over line 599 lowers the island the way back starts from into
  the slime, and switch 572 raises it again). But off a lift that is down, or on its way, and comes back up
  to the floor the jump was found on, it is a ride (`K_CROSS_RIDE`, the wait the lift's state
  gives): Doom II MAP06's lift is lowered by the walk-over line the player crosses to get on it,
  so the jump only works once it is back up (the user's description). Off a floor on its way down
  for good, it is a gap if the floor will be more than a step below where the jump starts by the
  time the player can get there (as the crow flies, at running speed): Doom II MAP13's walk-over
  line 902 lowers the ring round the red key's platform, and the bot planned to teleport into the
  pit, wait for the ring to come down within a step, get on and jump from it onto the platform,
  which only works while the ring is high. MAP08's sinking pillars, under 100 units ahead, still
  count. Nor is it a jump while the cell it starts from is more than a step below the floor it
  was found on (a ride off a lift coming back up, else a gap): the run from its start can land,
  its box standing on a higher floor next to that cell, but the player does not get up there.
  Doom II MAP24: the jump found as if line 332 had raised the western nukage pool starts on the
  strip beside it, and the bot waded through the pool to take it instead of keeping to the ledge
  (the user saw it); MAP28: the jump found as if line 402 had raised lift 82, a step onto its
  edge from the floor round it, and the bot pushed against the lift instead of calling it. It
  costs its distance plus 2 s (70 tics), so a walk not much
  longer wins (the user: jump where it saves a lot, or where nothing else gets there). The graph
  log and the Map tab count jumps; the overlay draws each dashed orange from the run-up's start
  to the touchdown, with a ring there, faint while it does not work.
- Not yet: with combat, clear the monsters near a jump first (the user: they stand at any height
  and can knock the player off).

### 3.3 `k_path.c` - pathfinder

`K_Path_Find(path, start, goal)` plans from a start point to a goal point:
- **Start and goal cells** via `K_Map_CellAt`; the caller can give the start cell instead, and
  nav and the brain give the cell the player stands on (`K_Map_StandingCell`, 3.2). A player
  standing on a hole in the mesh starts from the nearest cell within 64 units
  (`K_Map_NearestCell`).
- **A\* over portal crossings, not cells.** A search node is "crossed portal p into the cell on
  side s" (two nodes per portal), plus the start and the goal. A route runs from the start point
  through the **middle of each portal** it crosses to the goal point, and crossing a cell costs the
  straight line from the portal it came in by to the one it leaves by. Both lie on the border of
  the convex cell, so that leg stays inside it and cannot cut through a wall corner.

  The first version of this plan went through each cell's centroid instead (`portal_mid(1),
  centroid(2), portal_mid(2), ...`). That is just as safe, but it detours deep into long cells
  and back: a corridor cell entered and left near one end sent the route to its middle. Portal
  middles alone are shorter, and the search optimises exactly the line that is drawn and driven.
- The heuristic is the straight line to the goal, which no route can beat (consistent, so an
  expanded node is final). Binary-heap open set; per-node arrays sized to the portal count, reset
  with a search stamp.
- **Teleporters.** The node "crossed a teleport line into its back side" stands at the
  teleporter's destination, in the destination's cell, and the search goes on from there. A
  teleporter is a shortcut the straight line does not know about, so the heuristic becomes the
  lesser of the straight line to the goal and, for each teleporter, the straight line to the box
  around its lines plus the heuristic at its destination (those are worked out per search, letting
  one teleporter lead to another, until they settle). It still never overestimates and stays
  consistent, so the search still finds the shortest route.
- **Jumps** (3.2.2). A jump's portal is crossed from its run-up's cell only, into the landing
  cell: it costs the way to the run-up's start, the run to the touchdown and its 2 s, never less
  than the straight line, so the heuristic stays as it is. The node stands at the touchdown, and
  enters its cell there, a point (for the pinch check, as a teleporter's destination); the way
  out of the run-up's cell is its start. A jump that does not work now is a blocked crossing, with
  the penalty below.
- **Floors that hurt** (nukage, blood: specials 5, 7, 4, 16, 11; `K_Map_FloorDamage`, none under a
  radiation suit as far as it keeps the damage out). Walking across such a cell, and waiting in
  it for a door or lift, costs the health it takes at running speed, a point as much as 100 units
  of running: a short wade beats a long way round. If the route found would take more than half
  the player's health, the search runs again at 100000 a point, a tenth of a fixable blocked
  crossing (3.5): then any dry way wins, and so does fixing one first. A jump's flight costs
  nothing, the player is off the floor. Doom II MAP20: with no such cost, the bot went for line
  271 by the jump above, but walked to it for half a minute over the big blood floor and died
  (the user saw it: their own way, with more health and armour); the dry way needed a door
  opened by switch 73 first, and an open route always beats a blocked one. One cost alone did
  not do: at 100000 a point from the start, MAP11's bot raised a floor by two switches and two
  lift rides (24 s) to stay out of a little nukage, and MAP26 lost 11 s. The route's damage is in
  the log ("about 6 health off floors that hurt"). A stand-in, by the user's wish, until the bot
  knows its health, armour and suits; armour is not counted. A crossing's wait is charged where
  it is spent (`K_Graph_CrossingWait` gives the part past the crossing): a lift lowered by its
  switch is waited for in the cell it is called from, but its wait at the bottom and the ride
  up are spent aboard, and a teleporter's freeze at its destination. Doom II MAP29: lift 172 out
  of a courtyard whose floor hurts (special 16) had its whole round trip, about 190 tics, put
  down as courtyard, and the route to the exit read about 117 health; now about 43.
  Still counted in full, though: a wait nav spends on a dry floor (waiting dry, 3.4), and every
  wait from now, however long the player takes to get there, so MAP20's floor 26 is counted
  twice, once waited for in front and once ridden the last step down, and its route reads about
  245 health where the bot loses some 25. Counting less was tried and left out: a ride down
  counted from now (right, and MAP20 read 23) shifted MAP12 by a tic into a jump that worked,
  5.9 s worse after; counting what comes down by itself as waited for dry led the brain to the
  south leg in MAP29's north-east (by a tricky jump, a speedrunner's way, which failed; the
  middle leg is right, the user), 15 s and 40 health lost. To come with planning that knows when
  the player gets where.
- **Blocked crossings are not skipped but cost a large penalty**, more than any open route. One
  search then gives the shortest open route if there is one, and otherwise the route with the
  cheapest blocked crossings, whose first blocked crossing tells why the goal cannot be reached
  (with how many there are, and the cell it is crossed from). The penalty comes from the brain
  (`K_Path_SetBlockCost`): 10^6 for a crossing it knows how to get past (a key lies in the level, a
  line moves the sector), 10^8 for one it does not, so blocked routes run through fixable
  crossings. Crossings are judged live (`K_Graph_CanCross`).
- **Through a cell**: a search node is a portal crossed one way, so expanding it goes through its
  cell to the next portal; that way is pinched if a narrow chord lies across it (3.2.1). A pinch
  costs what the brain says, by where it is (`K_Path_SetPinchCost`): 10^6 if it can open a sector
  narrowing it, else 10^8. It is also reported like a blocked crossing, as "a gap narrower than
  the player at (x, y)".
- **Waypoints**: the route's line passes each portal at `K_Graph_PortalPoint` (3.2.1), not exactly
  at the middle the search costed, so it keeps clear of wall corners.
- **Legs along a wall.** When a route enters and leaves a cell by two portals on the same edge,
  the leg between them runs along that edge. That is common and harmless along a partition line,
  where the edge is all portals, but between two doorways in one wall it would scrape the wall. A
  leg that runs along a stretch of border that is not a way on goes through the cell's centroid
  instead. The cell is convex, so a leg between two points of its border either runs along one
  edge, its middle on the border too, or across the cell; along an edge it is sampled every 4
  units (it was at 1/4, 1/2 and 3/4, which missed a stub of wall 16 wide between E3M3's two ways
  into the secret room 110, and the pillars 8 wide between E3M2's alcoves). Not a way on: a
  wall, a portal to a floor more than 24 higher, or more than 24 lower, a ledge's edge the player
  would fall off, or a portal to a cell under a standing solid thing (the side of its square). On
  Doom II MAP16 both crossings of a landing lay on its open edge; followed at careful speed
  (3.4), the leg along it dropped the bot back to the start, and the route sent it up again,
  round and round.
- **Stepping through a doorway.** A leg out of a portal with a line that turns hard round the
  wall beside it clips that wall's corner: no straight line from the portal clears the player's
  box (E3M3: off the stair at line 549, north round the pillar beside it). Such a leg goes first
  24 units straight on through the portal, if that point is in the cell, clear, and clears the
  rest of the leg. A leg clips where the box comes within 15 of a wall (`K_Graph_Clearance`),
  sampled every 8 units over its first 64, but for the last 15 before the next portal (a shut
  door or a lift up is a wall until worked). Not into a sector a line moves: its walls are
  judged as it is now, not as it will be (Doom II MAP14: a step onto lift 341 planned with it
  up, 10 from slats level with it; down, they stood 88 over it and the step was out of reach).
- **Output** (`k_path_t`): the result, the route's cells and the portals between them (for
  progress tracking in M6), the points to follow (start, portal middles, the occasional centroid
  or step through a doorway, goal), the length, the first blocked crossing with its kind and
  height, nodes searched and time.
  At a teleporter the points go on from the point on its line to one 32 units past it (so the
  player surely crosses it), then to the destination; that last leg is marked as a teleport
  (`k_path_t.legs`, `K_LEG_TELEPORT`), is not walked and does not count in the length. At a jump
  they go to the run-up's start, then to the touchdown, a leg marked `K_LEG_JUMP`.
- **Results:** `FOUND`; `BLOCKED` (every route crosses something the player cannot cross now: a
  step too high, a closed door, a blocking line); `UNCONNECTED` (nothing connects them, no portal
  nor teleporter, e.g. a closed-off area); `NO_START` / `NO_GOAL` (not on any floor).
  `K_Path_Describe` turns a result into one line for the log and the status line, e.g. `a step
  64 units high at line 312 (1024,-320) - the player climbs at most 24` or `only 0 units of
  headroom at line 151 (1520,-3264) - the player needs 56`.

Measured with a temporary self-test (300 random start/goal pairs per map, 30,000 routes over the
100 maps): 0 errors. It checked every result against an independent reachability search (open
crossings only, and all portals), that every route is continuous and every leg stays inside its
cell, and that every open route is exactly as short as a plain Dijkstra search finds. Searches
average 0.005-0.36 ms per map, 1 ms at worst. About 10% of routes go through a centroid somewhere,
in cells that are entered and left through two openings in one wall.

Later: funnel/string-pulling over the portal list, with portals shrunk by the player radius, for
smooth runs.

### 3.4 `k_nav.c` - path following and steering

`K_Nav_SetGoal(x, y)` plans a route from the player's position (`K_Path_Find`), logs the outcome
and starts driving it; `K_Nav_Reset` drops it on every level load. `K_Nav_GetStatus` reports the
state (idle, driving, failed), the waypoint being driven to, distance left, speed, time, replans
and prediction error for the console. Without `-autoplay` nothing ticks, so a route is only
drawn.

Physics facts the controller is built on (`p_user.c:151-216`, `p_mobj.c:160-302`):
- thrust per tic = `move * 2048 / 65536` units, so forwardmove 50 gives 1.5625;
- each tic: turn, then thrust (on the ground only), then move by the momentum (each axis clamped
  to 30), then friction 0.90625 (on the ground only; momentum under 1/16 with no input stops);
- running forward tops out at 16.7 units/tic of movement; coasting from there takes ~161 units to
  stop, braking with full reverse thrust ~45.

**Think - `K_Nav_Tick()`, once per game tic** (from `K_Ticker`, through the brain):
- **Progress:** the cell the player stands on (3.2) is looked up in the route's cells. Moving
  further along the route (perhaps having cut a corner) moves the target waypoint to the first
  one inside that cell, never back; being pushed back to an earlier route cell sets the target to
  that cell's way out again. Not when the player only slipped into an earlier route cell lying
  alongside, one with an open crossing straight into the route cell it was in: Doom II MAP26's
  ledge round a pit has a sliver of a cell along its edge, beside two later route cells, and a
  drift of a unit or two into it turned the bot back 150 units (a fall into an earlier, lower cell
  still counts as pushed back: no open crossing climbs out of it). The route remembers which cell
  each leg runs through (`k_path_t.leg_cells`) for this. A waypoint on the way also counts as
  reached within 24 units (tunable), if the player can go straight on to the next one: its box
  more than 15 off walls over the first 96 units of the way, sampled every 8, but for the last
  15 before the waypoint (a shut door or a lift up there is worked first). Otherwise it is driven
  up to, within 8. On E3M3's stairs by the secret room, 16 short of the portal off a step, the
  next waypoint lay round the corner of the wall beside it: the bot pushed into the wall, shaking
  left and right, until stuck, 9 to 20 times a run. The commands built ahead (Act, 1) move on
  by the same rule. Into or out of a jump or a teleport the target moves on as before: a step
  across a gap narrower than the player ends as the target moves past its touchdown, and held
  there the run went on at full speed (E1M3: across the ring of sector 47 and off its far edge,
  120 down into the pit that hurts; 2 deaths in 6 runs until this). So it does onto a waypoint
  the player stops at, a crossing to work or where it waits dry: what is in the way there is
  that crossing.
- **Off the route:** a cell that is not on the route but is one open crossing from a route cell
  (a corner cut through a neighbouring cell) is tolerated, while the way straight to the target
  is clear (as above): E3M3, planned from just past the portal off a stair, the player slid back
  onto the stair and drove at the next waypoint through the corner of the pillar beside the
  portal. Anywhere else (fell off a ledge, got pushed) the route is replanned from where the
  player is, with a log line.
- **Stuck:** moved under 8 units over the last 35 tics: replan, with a log line, and first step
  aside or back for 12 tics at 6 units a tic, a way clear for 32 units (walls, solid things,
  edges, floors that hurt), tried in an order a hash of the time picks (no `P_Random`, 2.4).
  Steering round a solid thing can cancel out with sliding along a wall beside it, and the route
  stays good while the player stands still: on Doom II MAP02 with monsters a barrel close to a
  wall held the bot 8 s, until its goals gave up. After 3 times in a row the goal fails ("stuck
  at (x,y)"); the count starts over once the player gets 64 units from where it last got stuck.
  A replan that finds no route fails the goal at once. Failing is never for good (follow-up 11).
- **Arrival:** at the last waypoint, within 16 units of the goal and slower than 1 unit/tic: the
  goal is done and the route is dropped.
- **Prediction check:** the position predicted for the tic that just ran is compared with the
  real one; the average over about a second is the prediction error shown in the Bot tab.

**Act - `K_Nav_BuildCommand(tic)`, once per command** (from `K_BuildTiccmd`):
1. **Predict.** In single player a command is built 0-2 tics before it runs (`d_loop.c:169`;
   `gametic` is the next tic to run, `maketic` the one being built), and more in netgames. Nav
   keeps the commands it sent in a 16-entry ring keyed by tic and replays the ones still waiting
   to run (`gametic` up to the new tic) on the current player state with the physics above,
   ignoring walls. The result is the position, momentum and angle when this command will run.
   If a waypoint is reached during those tics, the next one is the target.
2. **Speed profile.** The speed wanted now is the lowest of: the top speed (16.7 units/tic,
   tunable) and, for each waypoint within 400 units along the route, `sqrt(v_k^2 + 2 a s_k)`,
   where `s_k` is the distance along the route to it, `a` the assumed braking (1.5 units/tic^2,
   tunable, about half of what full reverse thrust gives) and `v_k` the speed to take that
   waypoint at: full speed where the route runs straight on, falling with the cosine of the turn
   to 20% of it through a right angle or sharper, and 0 at the goal. The plan's first version
   used `k * distance` toward the goal only; corners need slowing for too. Toward the goal the
   speed is also capped at the distance left, so one tic never carries the player past it.
3. **Velocity controller.** Desired velocity `v_des` = that speed toward the target waypoint.
   Required thrust `T = v_des - momentum`, decomposed in the player frame using the **post-turn**
   angle `a'`: `forward = T . (cos a', sin a')`, `side = T . (sin a', -cos a')`, scaled to command
   units (`/ (2048/65536)`). If either exceeds its limit (forward +-50, side +-40), both are scaled
   down so the thrust direction is kept, then rounded. Movement therefore does not depend on
   facing, and pushing against the momentum brakes. Airborne, no movement is sent (it would do
   nothing).

   **Sliding along walls.** The route keeps its legs inside cells, but not clear of the corners
   along them, so a leg can pass close enough to one that the player's box catches on it, pushing
   straight in, with nothing for the engine to slide it along (Doom II MAP03: leaving a switch
   alcove past a pillar, the bot stood there until it gave up). So within 20 units of anything
   that stops the player (`K_Graph_ObstaclesNear`: walls, impassable lines, steps too high, too
   little headroom), the part of `v_des` toward it is dropped, and touching it (closer than 17),
   the player eases away at 1 unit/tic. Drops are not obstacles, so this never steers toward a
   ledge's edge on purpose. Distances are measured as the engine collides the player, a 32x32
   square: the larger of the x and y distances, so a wall end level with the box's corner is
   touching at 16 * sqrt(2) units. The direction away is from the line's nearest point, so a wall
   end caught by the side of the box turns the player round it. Measured as a circle, the end of
   an 8-unit wall stub at the top of Doom II MAP16's first staircase was 20 units off, and the
   bot pushed into it until it gave up. Obstacles are judged from the floor the player stands on
   (`K_Map_StandingCell`), not the one under its centre: with the centre past a ledge's edge, the
   ledge looked like a wall to climb from the pit, and the player was pushed off it (MAP17).

   **Going round solid things** (`AvoidBlocks`). The engine slides the player along lines, not
   things (`P_SlideMove` traces lines only): against a solid thing the move just fails, a whole
   step before the boxes touch. Dropping the part of the velocity toward it, as for walls,
   leaves nothing when a leg runs at it head on: Doom II MAP27's route passed along the edge of
   a skull pile's square (both waypoints 27 units clear, the leg between them 0), and the bot
   stood 22 units off it until it gave up. So within 32 units of a standing block, the part of
   `v_des` toward its square is turned along its side instead, the speed kept: the way the
   target lies, or round the side the player is on if the target is straight past it. Touching
   (closer than 17), the player eases away as from walls. This is the obstacle avoidance that
   monsters will use too.

   **Careful near edges.** A waypoint within 40 units of an edge the player could drop over but
   not climb back (`K_Graph_DropDistance`: a floor more than 24 below), where the route turns by
   more than 20 degrees or steps down, is taken at no more than 6 units/tic, less for a sharp
   corner (the corner factor applied to 6 instead of full speed). The target moves on from it
   only within 8 units, not 24, so the player really slows to that speed before turning. Turning
   at speed swings the player wide, and each step down leaves it airborne for about 5 tics, with
   no friction and no control: Doom II MAP17's zig-zag bridge over a pit (46 units wide, each zig
   a step of 16 down) threw the bot off at full speed, still turning as it left a step. Running
   straight past an edge needs no slowing (MAP03's straight run to the blue key). An always-on
   limit near edges was tried first; it hid the early turn at the advance radius, and slowed
   stairways for nothing. Braking for a careful waypoint counts on only half the usual figure:
   the controller lags a tic or more, and on Doom II MAP24's 8-unit ledges at right angles over
   a pit the full figure brought the bot to the corner at 7 units/tic instead of 1. And into and
   out of a careful waypoint, when the controls cannot give all the thrust wanted, the momentum
   across the way on is cancelled first and only what is left speeds the player up along it
   (slowing down along it is not held back): after that corner the bot had spent most of its
   thrust running up the next ledge and drifted 23 units over the side.

   **Long falls.** A fall carries on at the speed the player left the edge at, with no friction
   in the air, for about sqrt(2h) tics for h units. Off a careful step down where the fall could
   carry the player off the floor the route lands on, the waypoint is taken no faster than
   drifts 64 units in the fall, and that speed is held past it until the player is off the
   ledge (its box clears the edge 16 units on; before, it sped up again there). Could carry it
   off: a line from the waypoint toward the next one, as far as 6 units/tic drifts, passes over
   a cell that is neither further along the route nor of the sector the route lands in, before
   a wall stops it. Doom II MAP29: off a ledge into a rising blood channel 100 across and 476
   below, left at 8 units/tic, the bot flew 240 units on, into the blood pit beside it; now it
   leaves at 2. Slowing every drop over 48 cost the regression maps 25 s, and slowing only where
   a further edge lies below the landing missed MAP29's (the pit was level with the channel).
4. **Heading:** turn toward the desired velocity, at most 11.25 degrees per tic (2048 angleturn
   units, tunable). Cosmetic for now; later stages need it for aiming and using. When recording a
   demo without `-longtics`, the turn is rounded to a multiple of 256; no remainder needs carrying,
   since the next command aims from the actual angle again.
5. Idle or failed: zero movement.

The controller settings are adjustable in the console's Bot tab, but not saved yet.

**Line goals.** Besides a point, nav can be sent to work a line (`K_Nav_SetLineGoal`): press a
switch, or walk across a line. `K_Nav_LineGoalPoint` gives the spot: 24 units in front of a
switch's front side (use only works from there), or just past a walk-over line on the side away
from the player; 32, 16 and 40 units are tried in turn until the spot is on floor with the
player's box a unit clear of every solid thing. A walk-over line can be crossed anywhere along
it, so for one the spots along it are tried too, from the middle out (Doom II MAP27: a skull
rock inside a diamond of walk-over lines, 11 units from each, leaves room to cross only near
their ends; every spot past a middle lay under the rock, and the goal had no way there). If no
spot is clear of things, the first one on floor is used, as before. Past a walk-over line,
though, only the player's centre has to get across, so first a spot the player can stand on is
looked for (17 units from anything that stops it, as for pickup spots), 8 and 4 units past the
line too, and arriving there means having crossed the line, however near the player stops.
Doom II MAP04: lines 408 and 409 are two sides of a box 16 square in a corner, 8 units from both
walls, so the player crosses them only in a square 8 across on top of it; 24 units past their
middles lay on the walls, the route to them through the gap between the box and a wall, too
narrow (`K_Graph_Clearance` also read a spot on a wall as clear: a line through the point now
counts, at no distance). On arriving at
a switch's spot the player presses use as for a door (below), facing the line; a press after
which nothing happens within 15 tics is repeated, 3 times at most. What the switch does is up to
the caller (an exit ends the level). A walk-over line works only if the player crosses it, but
the route to the spot past it can go round the line's end instead (Doom II MAP05); then the
player first goes to the spot just as far before the line, and from there across. The spot past
a walk-over line lies in the sector on its far side: one further on, past another line, may be
reached only round it. With one side shut (a door, or a pillar a switch raises: its ceiling down
on its floor), that side is the far one wherever the player stands - the player cannot be in it.
E3M2: lines 336 to 338 are the sides of a triangle 48 across, shut as a pillar till a gun switch
opens it; a spot 40 past line 337 lay outside it again, the route went round, and the bot pushed
at the pillar to cross it for minutes. The route to a spot in a shut sector finds none, and the
brain goes for what opens it.

**Gun switches** (specials 24, 46, 47; `P_ShootSpecialLine`) are worked from the same spot, but
shot: fire instead of use. Only a hitscan attack sets one off (`P_LineAttack` calls it for each
line its trace crosses, whatever lies beyond): the fist, the chainsaw, the pistol, the shotguns
and the chaingun, not rockets, plasma or the BFG, which are projectiles. So the player shoots with
the weapon in hand if it is one of those and has ammo, else brings up the pistol, chaingun or
shotgun (whichever has ammo, in that order; the shotgun's slot brings up the super shotgun if the
player has it, so it needs 2 shells), else the fist (whose slot brings up the chainsaw if the
player has it). The fist reaches 64 units, enough from the spot. Fire is pressed only once that
weapon is up and in its ready state (`A_WeaponReady`), so nothing is fired while switching, and
only when the trace would reach the line (2048 units for bullets). It is held for 5 tics: a
weapon reads the button only as a frame of its idle animation starts, every tic for most, but
every 4 for the chainsaw (Doom II MAP28: a chainsaw picked up on the way, three 1-tic shots at a
gun switch all fell between, and the switch was given up as doing nothing). As with use, a shot
after which nothing happens within 15 tics is repeated, 3 times at most. A gun switch is also
shot from further off (`K_Nav_ShotSpot`): straight out in front of its middle, the nearest spot
64 to 384 units off, out of the sector in front of it, where the player stands clear and a level
shot from its gun (36 over its feet; with nothing to aim at, bullets fly level) finds the line.
The brain offers both spots and the route picks; from the far one, never the fist or chainsaw.
E3M2: gun switches at the back of alcoves 32 up, the spot in front of each in the alcove, so
there was no way to any of them; shot from the floor below, 32 to 64 out.

**Doors and lifts on the route** (`UpdateAction` in Think, `SteerAction` in Act). The target never
moves past the way out of a cell whose crossing is not open yet, and the speed profile treats
that waypoint as a stop. "The" crossing is the first one from the player's route cell on that is
not open, not just the next one: the player can stand just off the route, in a cell beside it
(Doom II MAP01: on the edge of a small light sector right in front of the exit door), while the
route cell it was last in leads on openly. When the target reaches it and the crossing is a
door, lift or lift ride, an action starts:
1. **Walk up:** drive to a spot 24 units in front of the middle of the door's or lift's whole line
   (on the player's side) and stop; the use check accepts the whole line too. Not in front of the
   portal: a doorway can be split into several portals, and standing in front of one at its edge
   put the spot closer to the side wall than the player's radius (Doom II MAP01's exit door, where
   the bot pushed against the wall and never pressed). Doors and lifts sit centred in their
   alcoves. If the spot in front of the line's middle is off the floor, the portal's middle is
   used. Where a wall or solid thing stops the player there, the spot slides along the line to
   the nearest clear place still in front of it (Doom II MAP23: a burning barrel stands before
   the middle of door 5, and the bot stood beside it until its goals gave up). Close enough after
   2 seconds, since the spot may be in a wall; and at once when stuck within 60 of it (the stuck
   check came first, at 1 second, and replanned the same walk up three times). The player starts
   facing the line on the way, turning at up to 45 degrees a tic.
2. **Press use** (door, lift), holding the spot: only when the engine's use trace would hit the
   line (64 units straight ahead from where the player is when that tic starts, after its turn;
   the check uses the predicted position and angle and allows 60), and only when it is worth it.
   Pressing on a door that is opening or open closes it, and on a busy lift does nothing, so the
   door must be still or closing and the lift still. A door already opening, or a lift already
   on its way (or one that comes down by itself, 3.2.1), needs no press. Use is released for at
   least a tic between presses, or the engine ignores it.
3. **Wait**, holding the spot, for as long as the door or lift keeps moving. When the crossing
   turns open the action is over and the route goes on: through the door, or onto the lift. On
   the lift the crossing off it is a lift ride: walk to a spot 24 units from its edge and wait
   for the ride, up or down. A door that starts closing before the player got through is pressed again
   (that reopens it); a press after which nothing moves within 15 tics (a miss, or a lift that
   went back up without the player) is repeated, 3 times at most.
4. **Giving up:** nothing moving for 5 seconds while still blocked (a lift waits 3 at the
   bottom), never able to press within 3 seconds, or 3 presses that moved nothing: the goal
   fails with the line in the reason. If the crossing becomes blocked outright (a door that no
   longer opens high enough because a neighbouring ceiling moved, a key door), the route is
   replanned. A ride is never given up on: a lift that turns straight back down while the player
   rides it, before it could get off (at the top a lift stops or waits first), has something in
   its way that the map does not show, a monster at its edge or a barrel. The lift is marked
   dearer (3.2.1) and the route replanned: another way if one is worth it, else the same ride
   again, after dozens of turns if need be ("the lift (sector 86) turned back at 120, short of
   the way off (1 so far)"). Until monsters can be fought, a lift a monster keeps turning back
   is waited out; later, killing the monster (or blowing up the barrel) frees it.

Stuck detection pauses while pressing and waiting. The Bot tab shows the action ("door at line
151: waiting"), the log its start and end ("opening the door at line 151", "door at line 151
open after 1.4 s", "waiting for the lift (sector 41) to come down at line 678", "riding the lift
(sector 41) to the way off", "lift ride over after 4.9 s"), and the graph overlay draws
crossings that need an action in blue. The player presses use only through the ticcmd's `BT_USE`, like a human.

`K_Nav_Clear` drops the goal so the player stands still, e.g. while a sector the brain just moved
settles.

**Waiting dry.** A crossing that opens by itself (`K_Graph_OpensByItself`: a lift or floor beyond
already on its way down, or a lift that runs for good; a door already opening) needs nothing done
at it, so the player can get there any time before the wait is over. Where the spot in front of
it is on a floor that hurts, the player waits back where the route steps onto that floor, 24 units
short of it, and goes on once the wait is down to the way there and a second more (the way timed
at 10 units a tic from a standstill, each fall's time on top, so it gets there early rather than
late); it waits so only to save at least 32 tics on that floor, about a hit. Only on the way
ahead: the last route cell before the crossing on a floor that does not hurt, the player's or one
further on, with only floors that hurt from there, walked (no jump or teleporter between). It is
judged again every tic, so where the player has to run for it at once, through the floor that
hurts, to get there in time (the only way out of a pit, say, to a lift its switch lowers), it never
waits. The target stops at that waypoint as at a closed crossing, and stuck detection pauses. Doom
II MAP20: after line 557 the bot dropped off the walkway into the blood in front of floor 26, which
the line lowers a unit a tic, and stood there 10 s while it came down; now it waits on the walkway
8 s ("waiting at (960,-3104), off the floor that hurts ahead, for the lift at line 537: open in
10.6 s, 1.4 s away"; "going on after waiting dry 8.2 s"), about 2 s in the blood, and finishes
with 95 health instead of 50. A player already on such a floor, with no dry floor ahead, still
waits where it is (going back to a dry spot behind is not done), and so does the brain when it
waits for sectors to move (3.5).

**Teleporters on the route.** A teleporter needs no action: the target stops at the point past
its line, as at a door, but the speed profile does not slow down for it, since the teleport stops
the player anyway, nor for the corner at the destination. The bot runs across the line, lands at
the destination, and progress picks up from there (the destination's cell is the next route cell).
A route can come back to a cell it went through before a teleporter, so the route cell is looked
up from the player's current one on first.
- A position jump no step could make (over 64 units in a tic) is a teleport: logged ("teleported
  from (x,y) to (x,y)"), and neither a misprediction nor progress for the stuck check.
- The player does not always land exactly on the destination: the engine moves a fast player in
  steps (`P_XYMovement`), and the step that crosses the line goes on from the destination, so at
  running speed it lands a few units past it (8 on Doom II MAP03), possibly in the next cell.
  Landing next to the route (one open crossing from a route cell) counts as being on it, at that
  route cell; landing anywhere else, the bot replans at once.
- For 18 tics after a teleport the player can neither move nor turn (`reactiontime`). The pose
  reports it, the prediction replays it, and the bot sends empty commands meanwhile.
- If the teleporter on the route stops working before the bot gets there (a once-only one used
  up, or blocked), the route is replanned.

**Jumps on the route** (3.2.2). A jump that works is run like an open crossing: no stop at the
run-up's start, a corner like any other on the way to it - but where the route turns into it by
more than 20 degrees (below). From there the bot runs straight at
full speed along the line to the touchdown, eased back onto the line while on the ground
(nothing steers in the air, and the run was checked clear, so walls and solid things are not
gone round). The speed profile does not brake for anything past it.
- While the jump lasts, only getting on, on the ground, counts as progress: the run-up crosses
  cells off the route or earlier on it (Doom II MAP24: one turned the bot back from the edge), and
  flying over a later route cell cut the corner after the landing, straight over the nukage.
- Touching down at the landing (on its floor, within 96 units of the touchdown) ends the flight:
  the target moves past the touchdown, and the bot brakes to under 2 a tic (at most 1 s) before
  going on, as the jump was checked to stop there (MAP24's walkway is 16 wide). Touching down
  anywhere else (MAP06's pillar top), it keeps running. A step across a gap narrower than the
  player never leaves the ground and ends when the target moves past the touchdown.
- On a floor that is sinking (a floor mover going down), it does not stop: Doom II MAP08's
  corridor of pillars over slime, each lowered by a walk-over line on its edge at a unit a tic,
  leaves about 24 tics on each before the next one is a step too high. The bot runs on from one
  hop to the next (each with a run-up of 8, 3.2.2).
- A jump off a lift that is down (a ride, 3.2.2): the bot stands at the run-up's start, facing
  the jump, and rides the lift until the jump works again; if the run-up had begun as the lift
  went down, the target goes back to its start (the lift sinking under the player is no takeoff,
  and its passing below the landing floor no miss).
- On the ground more than a step below the landing floor, it is down in the gap: "missed the
  jump", and the route is replanned. A jump that stops working on the way (heights moved) is
  replanned too, as any crossing that closes.
- The log shows "running up for the jump to (x,y)", "off the edge at (x,y) at v units a tic" and
  "landed at (x,y)", and no "dropped" while flying over the gap. Off the edge means off the
  ground over a floor more than a step below the one the run-up was last on: a step down on the
  way is still run-up (MAP20's long run-up down a walkway, 3.2.2).
- A run-up's start the route turns into by more than 20 degrees is stopped at: the run goes on
  once slower than a unit a tic (JUMP_START_SPEED; not on a floor that sinks). Approached like any
  corner, at up to a fifth of top speed through a sharp turn and turning within 32 units of it, a
  short run-up had no room to undo that: MAP09's jump out of door 33 (26 units of run-up, 7.4 a
  tic at the edge from a standing start) was left at 2.7 and missed once (5 s); E4M2's hop off
  the cross onto the sill of door 9 (8 of run-up), come to from the north at 8 a tic, left at 4.6,
  10 off its line, short into the nukage (2026-11-22). An earlier try, stopping at every start
  and driving right up to it, fixed MAP09's jump, but the hop just before it (37 units, across a
  narrow gap, never off the ground) was not seen to be over and the bot ran on along its line
  into a lift's pit; taken back then. Now only the turned-into starts, and the target moves on
  as for any careful point: MAP09 without monsters runs its jumps as before, none missed.
- A monster in the jump's way (K_Jump_InTheWay) is waited for at the run-up's start, up to 10 s,
  or until the player is hurt (2026-11-22, 7.8: "E4M2, the lock"). At any height: in vanilla only
  missiles pass over or under things. Judged on during the run-up, from where the player is: one
  come into the way more than 96 units short of the edge breaks the run off, back to the start
  to wait, up to 3 times on a route (7.8: "E4, the user's explorer run").

**Measured** with the drive test on Doom (36 maps): with doors, 250 goals could be picked (204
before; areas behind doors became reachable) and 148 were reached; 46 doors were opened along
the way. The first run found one bug: one-shot doors lose their line special the moment they
are used, so a door already opening must count as a door whatever its line says (it now does,
using the height its thinker is heading for). In a lift mode (every goal just past a lift),
every lift the bot reached worked: called, boarded, ridden up. Nearly all failures were still
"stuck" (gaps narrower than the player, solid things), mostly before the bot reached a door or
lift. Seen in play but not looked into: on E1M2 the bot got stuck at the red door.

**Measured** with a temporary drive test (8 random reachable goals per map, one after another,
run fast-forward), on Doom (36 maps): 138 of 204 goals reached, 66 failed, none timed out. 12 maps
reached every goal, most without a single replan. Average speed along the route 9-13 units/tic.
The prediction is off by 0.0-0.2 units per tic where the player moves freely; it grows only
while the player pushes against something (prediction ignores collisions). 10 maps got no goals:
their start areas are closed off by doors, which are out of scope for stage 1.

Almost all failures cascade from a few places where the player got stuck: the replan gives the
same route, and every later goal starts from the same spot. The causes, each to be fixed and
tested in its own commit (section 4, M6 follow-ups): routes through gaps narrower than the
player, solid things (torches, lamps, barrels, columns, trees) that are not part of the geometry,
and no way to work free once stuck.

### 3.5 `k_brain.c` - priorities: a stack of goals

The brain keeps a **stack of goals**; the top one is worked on, and each goal below waits for the
one above it. Under `-autoplay` every level starts with one goal, **GO TO EXIT**. When the top
goal cannot be reached, the brain works out what is in the way and pushes the fix in front of
it, so the list grows into a chain of events that finishes the level, e.g.:
```
USE SWITCH line 87 (tag 2)                            <- worked on
GET BLUE KEY - blue keycard at (928,576), 2943 units
GO TO EXIT - exit switch at line 495
```

**A goal is a condition plus candidates.** The condition says when it is done; the candidates
are the places it can be met, and which one is gone for is chosen when the goal is planned, not
fixed when it is pushed (the map can have several of anything, and an author can put one where
it cannot be reached):

| Goal | Done when | Candidates (what the player does there) |
|---|---|---|
| GO TO EXIT | the level ends (`gameaction == ga_completed`) | every exit line: 11 and 51 pressed, 52 and 124 crossed (secret exits too) |
| GET <colour> KEY | the player holds the keycard or skull of that colour, however it got it | every key of that colour lying in the level (cards and skulls, by sprite); the player goes to a pickup spot (below) |
| USE TRIGGER (sector) | the crossing it was pushed for is open, or will be after a wait (a door opening, a lift on its way, a floor to ride up); else the sector moved and stopped (or after 15 s: perpetual lifts never stop) | every line with the sector's tag whose special moves sectors (`K_Specials_MoverTrigger`): switches pressed, walk-over lines crossed, gun switches shot (3.4); a stair builder (7, 8, 100, 127) also moves every step of its chain, found at level load as `EV_BuildStairs` finds them (through two-sided lines with the step in front, to the sector behind with the first step's floor texture), though only the first is tagged. Shown as `USE TRIGGER for sector N (tag T)`, then `USE SWITCH line N (tag T)`, `SHOOT SWITCH line N (tag T)` or `CROSS LINE N (tag T)` with the line's tag once one is chosen |
| GO TO (x, y) | the player arrived | the point (a console click) |

**Planning a goal** (`PlanGoal`) scores every candidate not yet tried by route
(`K_Path_Find` with the brain's block cost, 3.3):
- the shortest **open** route wins, and nav gets the candidate (a point, or a line to press or
  cross, 3.4);
- if none is open, the candidate whose blocked route is cheapest wins (fewest blocked crossings,
  then shortest), and the fix for its **first** blocked crossing is pushed (`FixFor`):
  - a **locked door** -> GET KEY of its colour, if such a key lies in the level;
  - a **step too high** -> USE TRIGGER for the sector beyond, if some line lowers its floor (a
    lift does too), or for the one the player stands in, if some line raises its floor; never
    one that lowers the floor the player stands on, which only makes the step taller (Doom II
    MAP27: the bot lowered the arm it stood on, to climb the pillar beside it, and burned a
    dozen walk-over lines on that);
  - **too little headroom** -> USE TRIGGER for the sector beyond or the one the player stands
    in, if some line lowers its floor or raises its ceiling;
  - a **gap too narrow** -> USE TRIGGER for a sector that narrows it (`K_Graph_NarrowSectors`):
    one a line moves out of the way (bars that lower), or a closed manual door, opened from its
    own face (`K_MOVE_DOOR`: a door's faces are triggers of its sector, asked for only here, never
    to get through a door from behind). Among them, the one the player can open soonest: one
    moved by a line, or a door that needs no key or one in hand, else the shortest trip to a key
    of its colour and on to the door, as the crow flies; a door face that needs a key the player
    lacks gets GET KEY first, as any switch does. One at a time: if the gap is still too narrow
    once it opened, the next one is pushed (Doom II MAP19: three key bars, two of which must be
    open). Else for the sector on either side of the crossing, e.g. a lift that takes the player
    down to where the way on has headroom (Doom II MAP05: a passage whose ceiling is level with
    the floor in front of it until that floor, a lift, comes down); only lines that lower a floor
    or raise a ceiling;
  - a **gap inside a cell** (a pinch, 3.2.1) -> the same as a gap too narrow at a crossing: USE
    TRIGGER for the sector narrowing it that the player can open soonest (Doom II MAP11: line 516
    opens the fence's pillar doors). The goal is done once the gap is wide enough, or widening;
  - a **jump that does not work now** (3.2.2) -> one found as if a sector had moved: USE TRIGGER
    for that sector, to move it there (Doom II MAP09: switch 126 raises floor 6, switch 157 opens
    door 33, line 380 builds the stairs); one found through a door that is closed: USE TRIGGER for
    the door (MAP09: switch 455 opens door 101 at the top of the stairs). Else for the takeoff
    sector, if some line raises its floor (it is below where the jump was found), or for the
    landing sector, if some line lowers it (Doom II MAP08's island, switch 572);
  - which way a line moves its sectors comes from its special (`K_Specials_MoverMoves`: floor
    up, floor down, ceiling up), and a USE TRIGGER goal remembers the moves that would help:
    only lines that make one of them are its candidates. A lift only lowers: it comes back up to
    where it was, no higher, so one already at the bottom does nothing (Doom II MAP28: lift 82
    starts level with the room, below the way off, and walk-over line 402 raises it first); a
    perpetual lift also rises, to the highest neighbouring floor;
  - a **switch that needs a key** the player lacks (remote locked doors 99 and 133-137, e.g.
    Doom II MAP02's red bars), or stands behind a door that does -> GET KEY of that colour,
    before going to press it. Use stops at the first line with a special on its way, so a
    locked door between the press spot and the switch takes the press (Doom II MAP27: switch
    727 at the back of a closet behind the blue door; the bot pressed three times at the door,
    gave the switch up as doing nothing, and never went for the blue key). A one-shot door
    loses its special once opened, so then the press gets through;
  - **keys first:** if a door further along the same route needs a key that lies in the level,
    GET KEY is pushed instead of the fix for the first crossing; so is it for a door further on
    that only switches needing a key open (Doom II MAP04: door 302, special 99, blue). A key
    stays, while what a switch does may not last until the player gets there: on Doom II MAP12
    the bot ran 11,000 units to lower a lift, fetched the yellow key while it went back up, and
    had to lower it again;
  - **lifts last:** likewise, if the first crossing's fix works a lift, or a door that closes
    again by itself (opened only by lines that open, wait and close it:
    `K_Specials_DoorCloses`), and a crossing further along the route is fixed some other way,
    that one is fixed first, since the lift comes back up and the door shuts: on Doom II MAP09
    the bot lowered lift 123 on the way to the exit, then went to open door 130 further on,
    which had closed again, and came back to a lift back up, working its two switches a second
    time (now 10.6 s faster); on MAP04 it opened fast door 32 (special 114, shut after 4 s),
    went back past the start for switch 244, which lowers floor 84 for good, and found the door
    shut again on its way to the blue key (now 2.2 s faster to it). Only if that fix can be got
    to without a key the player lacks: on MAP14 it was a switch behind the red door whose key
    the bot was fetching;
  - **no fix past a dead end:** if the route has a crossing further on that nothing fixes now
    (a door needing the key the player is out fetching, say), fixing those before it gets
    nowhere, and the candidate has no fix (Doom II MAP14: the bot opened the self-closing doors
    in front of such a crossing over and over);
  - USE TRIGGER only for a sector some line still moves (one-shot lines lose their special);
- if nothing can be fixed, but sectors are still moving (`K_Graph_MovingSector`: a floor,
  ceiling, door or lift on its way; perpetual lifts and crushers do not count), the goal
  **waits**: the player stands still and the goal is planned again every second, for up to 15
  seconds. Stairs being built (Doom II MAP15) or a floor going down (MAP13) can still open a way.
  Only if some candidate has no way now: candidates already tried stay given up on, so waiting
  cannot bring them back (Doom II MAP17 stood 15 s for a walk-over line it had failed to reach).
  The log names one of the moving sectors;
- otherwise the goal **fails**, with the reason for the last candidate tried; the log first
  gives the reason for each candidate (up to 8).

**Pickup spots.** A key is picked up when the player's box touches the key's (radius 20), so
within 36 units on each axis, not only at the key itself. If the player cannot stand at the key
(less than 17 units from anything that stops it, measured with its square box:
`K_Graph_Clearance`), the candidate is the
nearest spot within 28 units on each axis where it can (searched in 4-unit steps). Doom II MAP05's
red key lies on an impassable line, at the end of a shaft, and is picked up from the room beside.

When a goal is done it comes off the stack and the goal below is planned again, from wherever the
player is: the world has changed. And before the goal on top is planned, the goals below it are
looked at, the oldest first: one with an open way now (a candidate it can work, with an open
route there) drops every goal above it, pushed for a way round it no longer needs. Doom II MAP14:
switch 416, pressed for another way round, opened the door on the way to the red key, and the bot
went on with that other way, then looped. Fixes are optimistic: the switch that targets a sector is used
without working out exactly where it moves the sector; after it moves, planning again shows
whether the way is open, and if not, the next blocker is pushed.

**Setting off at once.** A USE TRIGGER goal remembers the blocked crossing it was pushed for. As
soon as that crossing is open, or passable after a wait (a door opening, a lift on its way down,
a floor to ride up), the goal is done and the goal below is planned again: the player sets off
right after the press, as a human would, and waits at the door or lift instead of at the switch.
Doom II MAP03 got 6 seconds faster: switch 431 raises a strip slowly, and the bot now drops onto
it from the walkway while it rises and rides it up to the teleporter. Otherwise the goal waits,
with the player standing still, for the sector to start moving after its line is used (2 seconds
for a walk-over line) and then to stop. If its heights never changed, the line did nothing and
the next candidate is tried: a mover can be set going with nowhere to go, like a lift already at
the bottom, which waits there at once (Doom II MAP28: counted as moved, the brain worked four
switches and a walk-over line round and round, three times each). The crossing is checked before the goal is even planned:
it may have opened while a goal in front of it was worked on, and planning would send the player
off for nothing and count a use of the line (on Doom II MAP24 two lines used up two of their
three uses that way).

**Guards against loops and early give-ups:**
- a candidate that does not work out (nav fails, the press moves nothing, the key was not picked
  up) is not chosen again for that goal; the next candidate is tried;
- but when nav fails because its way shut on the way and a route is still there, blocked (a door
  closing before the player got back to it), the goal is planned again, which pushes the fix (the
  door's switch), up to 3 times: Doom II MAP02's fast door (special 114, closes after 4 s) shut
  while the bot stood at a switch, and its only blue key was given up for good, the bot pressing
  the door's switch every 5 s from then on;
- a goal whose candidates all fail is marked failed for the rest of the level, never pushed
  again, and the goal below looks for another way;
- a goal already on the stack is never pushed again (a key behind its own door);
- at most 8 goals deep; one line is worked at most 3 times a level (the switch of a door that
  closes again before the player gets there), and a sector is fixable while one of its lines can
  still be worked. Per line, not per sector: Doom II MAP21 raises a staircase 16 units a press, by
  four switches in a row (the fourth was refused when the limit was per sector);
- a failed GO TO EXIT is not added again: no retrying every tic.

**Clicks:** `K_Brain_RequestGoto(x, y)` (from the console) rejects clicks outside a level or off the
floor, with a log line, and pushes GO TO (x, y) on top (a new click replaces one still being gone
to); it is planned at once, so the route shows in viewer mode too. When it ends on an otherwise
empty stack, GO TO EXIT starts again with the level's failures forgotten: the player may now
stand somewhere that changes things.

**Log and console.** Every push, choice, done and failure goes to the log, e.g. `GO TO EXIT: the
exit switch at line 495 is blocked by a door at line 350 (600,1528) that needs the blue key -
added GET BLUE KEY`, `USE SWITCH line 101 (tag 5) done - sector 30 moved (floor 48, ceiling
124)`, `USE SWITCH line 498 (tag 17) done - the way on is open, or opening (lift)`, `GO TO EXIT
done - level finished in 8.0 s through the normal exit`. The status line
shows the top goal (with waypoints left while driving); the console's Priorities tab shows the
whole stack, top first, and the goals that failed this level in red. `K_Brain_Reset()` empties
the stack on every level load and puts GO TO EXIT back under `-autoplay`.

Later: temporary goals pushed in front of the chain (get a medikit), scores, and danger in the
candidate scoring (a guarded medikit loses to a lonely one far away).

### 3.6 `K_BuildTiccmd` - command injection (H6)

Called at the end of `G_BuildTiccmd`, after crispy's fliplevels and lowres handling, so Karp writes
final, world-space values into the command that is about to be queued and sent. If the gate fails,
the human command is left untouched (intermissions, menus and so on behave normally). Otherwise:
1. Compute the command (`K_Nav_BuildCommand(maketic)`, prediction included); nav records it in its
   ring of sent commands.
2. Always write `forwardmove`, `sidemove` and `angleturn`; set `lookfly`, `arti`, `lookdir` to 0.
3. If `cmd->buttons & BT_SPECIAL` (pause/unpause, save), keep `buttons`; otherwise replace them
   with the bot's: `BT_USE`, `BT_ATTACK` (gun switches), and `BT_CHANGE` with a weapon slot, as
   the number keys send it. Movement is still overwritten in that case, so no human movement
   leaks through.
4. If `lowres_turn` (demo recording without `-longtics`), nav has already rounded the turn to a
   multiple of 256 (section 3.4).
5. Set `localview.ticangleturn = cmd->angleturn`, the same thing crispy's keyboard turning does
   (`g_game.c:898-900`), so the renderer interpolates the turn. Like crispy's keyboard turning,
   this is a single slot: if several commands are built before a tic runs, the view interpolation
   can be briefly off. That is cosmetic only.
6. Leave `consistancy` and `chatchar` alone.

`G_BuildTiccmd` already zeroes `localview.angle/rawangle` (`g_game.c:918-919`), and H7 stops
`G_PrepTiccmd` from adding per-frame mouse turn while the bot drives. The mouse stays enabled in
the config; Karp simply ignores it while it owns the controls.

### 3.7 `k_console.cpp` - Karp Console

- **Window:** created in `K_PostVideoInit()`, **only with `-karpconsole`**:
  1. `SDL_CreateWindow("Karp Console", ..., SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN)`.
  2. `SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED)` **without** `PRESENTVSYNC`. The game
     renderer already vsyncs, and a second vsync would halve the frame rate. Fall back to software.
  3. Place it (below), `SDL_ShowWindow`, then `SDL_RaiseWindow` on the game window, so menu keys
     reach the game at startup.
- **Placement:** the game window is **never moved or resized**.
  1. **Remembered placement first.** If `karp.cfg` holds a console rect, create the window at it.
     SDL2 window coordinates span the whole desktop, so the saved x/y alone put it back on the same
     monitor. The rect is used only if its title-bar strip (top 32 px) overlaps some display's
     usable bounds by at least 64x16 px, so the window can always be grabbed. Otherwise (monitor
     unplugged, layout changed) log it and fall through to step 2. If the saved state was
     maximized, call `SDL_MaximizeWindow` after showing it, which maximizes it on that monitor.
  2. **Default** (first run or unusable saved rect): if the game is windowed and there is room to
     its right on the same display (game window via `I_GetWindow()`, display usable bounds), open
     there; otherwise open centred on that display. The default (960x720) and minimum (480x360)
     sizes are multiplied by the display's scale factor, so the console looks the same size at
     150% scaling as at 100%.

  A fullscreen game may cover the console. The user then switches to windowed mode (Alt+Enter),
  Alt+Tabs to the console, or drags it to another display, where it will reopen next time.
- **Remembering placement:** polled every console frame rather than driven by window events.
  While a window is being maximized SDL can report the new size before the maximized flag, but
  between event pumps the two always agree. The rect is stored only while the window is not
  maximized, so the restored size is the normal one; the maximized flag is stored separately.
  Each change marks the settings dirty. `K_Frame` writes `karp.cfg` once the window has been
  still for 1 second, so a crash or a killed process still keeps the last placement;
  `K_Shutdown` writes any remaining change. Hiding the console keeps the last rect.
- **ImGui setup:**
  - backends `imgui_impl_sdl2` + `imgui_impl_sdlrenderer2`;
  - `io.IniFilename = NULL`;
  - `ImGuiConfigFlags_NoMouseCursorChange` (the cursor is process-global; leave it to the game);
  - `ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_Manual, nullptr, 0)` (do not open
    the game's controllers);
  - font scaled by `ImGui_ImplSDL2_GetContentScaleForWindow` (the exe is DPI-aware);
  - in `K_Frame`: `if (io.WantTextInput && !SDL_IsTextInputActive()) SDL_StartTextInput();`.

  The backend sets two process-wide hints: `MOUSE_AUTO_CAPTURE=0` and
  `MOUSE_FOCUS_CLICKTHROUGH=1`. The second means the click that focuses the game window is also
  delivered to the game. That is harmless under `-autoplay` (the bot clears `buttons`); in viewer
  mode it can fire one shot. Acceptable for stage 1.
- **Redraw:** `K_Frame()` renders at most ~60 Hz (`SDL_GetTicks`), so it never steals much frame
  time. Events arrive at tic rate (35 Hz), which is fine for a debug UI.
- **Layout:**
  ```
  +----------------------------------------------------------+
  | GO TO (1024, -320) - 14 waypoints, 812 units             |  status line (K_Brain_Status)
  +--------------------------------------+-------------------+
  |                                      | [Priorities][Bot] |
  |            map canvas                | [Map]             |
  |                                      |                   |
  +--------------------------------------+-------------------+
  | 00:41.2 BRAIN  new priority GOTO (1024,-320) - user click |  rolling log pane
  | 00:41.2 NAV    path found: 23 cells, 1840 units, ...      |  (always visible,
  | 00:43.9 NAV    off path in cell 211 - replanning          |   resizable splitter)
  +----------------------------------------------------------+
  ```
- **Map canvas** (ImDrawList):
  - Map-to-screen transform with zoom (mouse wheel, around the cursor), pan (right or middle
    drag), a "Fit" button, and Y flipped like the automap. The view fits the map automatically
    whenever a new level loads.
  - "Follow player" toggle keeps the player centred; panning turns it off.
  - Map coordinates under the cursor, shown in the bottom-left corner.
  - Walls colored like the automap (`am_map.c:1736-1859`): one-sided red, floor-height change
    brown, ceiling-height change yellow, plain two-sided dim gray (toggle).
  - Overlays (checkboxes): floor cells (filled, coloured by subsector), centroids (red where the
    engine disagrees), the navigation graph (portals and links: green open both ways, yellow one
    way with an arrow, red blocked).
  - The route, whenever there is a goal: its cells faintly filled, the line to follow with a dot
    per waypoint, and a goal ring. Blue line and green ring when the route is open; orange line,
    the blocking crossing as a thick red line, and a red ring when it is blocked. A teleport is a
    dashed purple line. While the bot drives, a white ring marks the waypoint it is driving to.
    Legs taken carefully near an edge (3.4: into a careful waypoint, braked for, and out of it,
    drift first) are mint on a blue route and pale amber on an orange one, as are the waypoints
    between them (`K_Nav_CarefulLeg`, from the marks made when the route is planned).
  - Player arrow (live position and heading).
  - Hover tooltip: subsector # (and which of its cells), sector #, live floor/ceiling, area,
    neighbours by crossing ("4 neighbours: 3 open, 1 step too high").
  - **Left click -> `K_Brain_RequestGoto(x, y)`**; right or middle drag pans. The click that
    focuses the console also counts.
- **Side tabs:**
  - `Priorities`: the goal stack, top (worked on) first, each with what it is going for or waiting
    on, and the goals that failed this level in red (3.5). Later: a Cancel button.
  - `Bot`: position, facing, current cell; the route's goal, result, cells, waypoints, length and
    search time, with the reason when it is blocked; driving state, speed, waypoint "n of N",
    distance left, time, replans, prediction error, the reason when it failed; and sliders for the
    controller settings (top speed, braking, waypoint radius, turn rate).
  - `Map`: load stats and sanity-check results.
- **Rolling log pane** (bottom, always visible; data from 3.8):
  - newest lines at the bottom; auto-scrolls unless the user has scrolled up (then shows a
    "jump to latest" button);
  - each line shows level time, category and message, colored by category, with warnings and
    errors highlighted;
  - per-category toggles, a text filter, Clear and Copy buttons.
- **Close:** closing the console hides it until the next run; the game keeps running.

### 3.8 `k_log.c` - rolling log

The log is the bot's "thought stream": what it decided and why, not a per-tic dump.
- Ring buffer of ~2000 entries: `{ leveltime, category, level, text }`.
- Categories: `SYS` (startup, config, windows), `MAP` (load stats, sanity checks), `BRAIN`
  (priority changes and the reasons for them), `NAV` (paths, replans, stuck, arrival), `CTRL`
  (controller details, off by default), `PLAYER` (what a human driving does, 3.10). Later stages
  add their own, e.g. `COMBAT`, `ITEMS`.
- API: `K_Log(category, level, fmt, ...)`.
- **Log on state changes only**, never every tic. Identical consecutive lines collapse into one
  with a repeat counter (`... (x12)`), so a stuck loop cannot flood the pane.
- Stage 1 messages, for example:
  - `BRAIN new priority GOTO (1024,-320) - user click`
  - `BRAIN priority GOTO done - arrived in 142 tics`
  - `BRAIN priority GOTO failed - no path: a step 64 units high at line 312 (1024,-320) - the
    player climbs at most 24`
  - `NAV path found: 23 cells, 1840 units, 25 waypoints - 0.05 ms, 112 nodes searched`
  - `NAV off path (in cell 211) - replanning`
  - `NAV stuck at (512,-96) for 35 tics - replanning (2/3)`
  - `MAP E1M1 graph: 425 portals, 0 holes (0 units), 0 isolated, 1 components (largest 238 of
    238 cells), 0.8 ms`
  - `BRAIN click at (3000,4000) ignored - not on any floor`
- Sinks: the console pane, stdout, and `karp.log` in crispy's config directory (`configdir`, the
  exe folder on Windows; truncated each run), so a session can be reviewed after the game exits.
  In demo mode, which runs for days, it rolls over at a level start once it reaches 32 MB: renamed
  `karp.old.log` (the one before dropped), a new one begun (`K_Log_Roll`).

Later stages will write their decisions into the same stream, e.g. "looking for blue key",
"avoiding missile", "low health - going for medkit".

### 3.9 `k_settings.c` - Karp's own settings file

- File: `karp.cfg` in crispy's config directory (`configdir`, `src/m_config.h:41`; set at
  `d_main.c:1658`, before the console opens). It is owned and written only by Karp, and crispy never
  reads it. `crispy-doom.cfg` is never touched.
- Format: plain text, one `key value` per line, unknown keys kept and ignored, so newer and older
  builds can share the file. Stage 1 keys:
  ```
  console_x          1930
  console_y          40
  console_w          960
  console_h          720
  console_maximized  0
  ```
- API: `K_Settings_GetInt(key, default)`, `K_Settings_SetInt(key, value)` (marks the file dirty
  and returns non-zero only if the value actually changed), `K_Settings_SaveIfDirty()`. The file
  is loaded on first use, so nothing can overwrite it before it has been read.
- Writes go to `karp.cfg.tmp`, then replace `karp.cfg`, so a crash mid-write cannot corrupt it.
- Later console preferences (log pane height, overlay toggles, category filters) go in the same
  file.

### 3.10 `k_trace.c` - player trace

When a level is hard to read from its data, the user plays it through by hand and the log shows
the way the bot should find. With `-karpconsole` and no `-autoplay` (a human drives), each tic
`K_Trace_Tick` compares the player and the level with the tic before and logs the differences
under `PLAYER`. Read-only, like the rest of Karp (2.4):
- **Where the player goes**: every sector entered (with its heights), a point every 256 units, a
  teleport (a move of more than 100 units in a tic), every line with a special crossed (last tic's
  special: a walk-over line used once loses it in the tic it is crossed).
- **What it presses**: use, with what the press reaches as `P_UseLines` traces it (64 units
  straight ahead, stopping at the first line with a special, or at one with no opening), and from
  which side; fire, with the weapon and the facing. The press was handled earlier in the tic, so
  a one-shot line has lost its special already; last tic's specials are used.
- **What changes**: lines used up, sectors that start or stop moving (a mover thinker), solid
  things gone (barrels blown up).
- **The player**: health up and down (damage as a warning), keys and weapons picked up, the
  weapon in hand.

Started from `K_Ticker` before the exit check, so the exit line crossed shows before "level
finished". Doom II MAP23 was the first map read this way (see the playtests in section 4).

### 3.11 `k_demo.c` - demo mode

The user, 2026-11-16: Karp will play on a PC at an exhibition, 24 hours a day. `-karpdemo` (with
the IWAD, a skill, and `-warp` if not the first level) turns on autoplay and salt (a clock seed
unless `-karpsalt` gives one), starts the game at once and overrides `-quitonexit`:
- **Each level's start is saved** on its first tic, to slot 7 (`doomsav7.dsg` on the menu's
  first page), described "KARP DEMO MAP05".
- **A death** is retried 3 s later: the save loaded again with a new random salt, so the run
  parts from the one before. A level still going after 15 minutes (the bot stuck) is retried the
  same way - never a frozen screen. With no save of the level, it starts again from scratch.
  The bot need not clear every level with every salt: some salt clearing it is enough (the user).
  Tried for ever, never skipped (the user: a level no salt clears sends Karp back to the drawing
  table).
- **The intermission** is gone through with fire, as a player would (the user, 2026-11-21): a
  press 1 s in shows every stat at once; 5 s later a press leaves them - in Doom II for the next
  level, in Doom 1 for the map of the episode ("entering"), which a press 1 s later leaves. After
  an episode's last level the second press leaves for the end of the episode: crispy's tally
  there, which leaves by itself the moment it is counted, waits for it in demo mode (H12). Still
  there after 30 s, it moves on regardless.
- **A text screen between levels** (Doom II) stays as long as Doom 1 shows its own by itself: 3
  tics a letter, then 250 (`F_Ticker`'s TEXTSPEED, TEXTWAIT).
- **The end of an episode** - every Doom 1 finale, Doom II's after MAP30 (No Rest for the
  Living's MAP08, the Master Levels' MAP20 or 21) - shows the text, then Doom 1's end picture for
  30 s or Doom II's cast of characters for 60 s, and starts the next episode the WADs hold, at
  the skill given (the user): Doom 1's E2 to E4, SIGIL's E5 and E6 (whose first level is there,
  `P_GetNumForMap`); Doom II's No Rest for the Living as episode 2, the Master Levels as 3, as
  crispy's menu has them. After the last, the first again.
- **The title screen** (a game ended from the menu) starts a new game after 10 s.
- Nothing waits while the game is paused or a menu is open; nothing happens in a netgame.
- Logged: "demo: saving the start of MAP06 (try 1) to ...", "demo: died on MAP06 - loading its
  start, try 2", "demo: intermission - fire, every stat shown", "demo: the end of the
  episode - a new game from episode 2".
- **Secrets found** are announced on screen ("A secret is revealed!") with crispy's own option,
  Crispness - Report Revealed Secrets (`crispy_secretmessage` in `crispy-doom.cfg`), off by
  default; Karp does not set it.

Loading a savegame needed Karp's copy of the level rebuilt (H11): `G_DoLoadGame` sets the level up
(H4) and only then restores the saved world, every monster, item and mover replaced.

### 3.12 `k_overlay.c` - the overlay

The user, 2026-11-24: for the exhibition PC, one click and no broadcast program (OBS was the first
thought) - the Karp logo over the game, centred on its top edge, and under it a line saying what
the bot is about, coarse enough for an audience. `-karpoverlay` (H13):
- **Drawn over each frame** just before it is shown, in the window's own pixels (the renderer's
  logical size set aside meanwhile, then put back): neither Doom's palette, its low resolution
  nor its screen flashes touch it, and it stays over intermissions, menus and screenshots. Placed
  on the game's picture (the 4:3 or widescreen area, not the borders).
- **The logo**: `karp_logo.png` next to the executable (the build copies
  `karp/assets/karp_logo.png` there, so it can be swapped without a rebuild), read with
  stb_image, trimmed to its pixels that show (2138x520 of 2172x724), 40% of the picture's width,
  shrunk to that size once (averaged by alpha, no dark fringe) and again when the window changes.
- **The lines**: in Doom's own HUD font from the IWAD (`STCFN033` to `STCFN095`, capitals),
  each pixel grey by its colour's brightness, outlined in black, at a whole multiple of its
  pixels. Two (the user, 2026-11-28 - see "Two levels" below): the goal's in the logo
  lettering's lime, 5 at 1080 (less if it would not fit); under it the subgoal's in a light
  grey, 3 at 1080 (3/5 of it, so the eye reads the goal first), in its own place whether or not
  the goal's shows.
- **What the goal's says**: what the bot is after (`K_Brain_Activity`: the highest on the list of
  a key, the exit or a boss) - the purpose, not the means: for a switch or an item on the way to
  the red key, the key. "GETTING THE RED KEY", "GOING TO THE EXIT", "HUNTING THE BARONS OF
  HELL"; "COLLECTING LOOT" in the sweep before the exit while it fetches something (an item or a
  place on top of the exit), else "GOING TO THE EXIT". While an explorer's place is gone to on
  the way, "EXPLORING ON THE WAY TO THE BLUE KEY" (the user's idea; first "EXPLORING WHILE
  GETTING THE BLUE KEY", their words - the user: it reads as both at once, the key in hand; an
  area less than 768 units off the way is no exploring - the user, E2M1: "exploring the level",
  then "replenishing ammo" on the last stretch to the blue key, an area 35 off the way; a secret
  always is),
  "EXPLORING BEFORE LEAVING" in the sweep, "EXPLORING THE LEVEL" with no goal under the place.
  A switch or barrels alone on the list as themselves. Over all that, "ESCAPING THE FIGHT" (an
  item run for within 3 s of a fight; "RUNNING FOR THE INVULNERABILITY"), "FALLING BACK TO
  RECOVER", and "IDLE" while a boss whose death ends the level dies (`K_Specials_BossEnding`:
  E2M8's cyberdemon, E3M8's spider mastermind, as `A_BossDeath`'s `G_ExitLevel`; MAP30's boss
  brain, `A_BrainDie` - not E1M8, E4M6, E4M8 nor MAP07, whose bosses' deaths open the way; the
  user had E4M8 too). "LEVEL COMPLETE", "EPISODE COMPLETE", "TRYING AGAIN" (dead, in demo mode).
  Nothing in a menu or on the title screen.
- **What the subgoal's says**, the first true of: the item an escape is for ("GETTING HEALTH");
  a fight while there is something to fight (a target or an awake monster in sight - combat's
  battle runs on a second past the last kill): a boss by name, "ROCKET VOLLEY AT A PACK OF 5",
  "OUTNUMBERED - FIGHTING FROM COVER", the toughest kind above the weak tier in it -
  the target and those seen awake ("FIGHTING A CACODEMON", "FIGHTING REVENANTS" with more than
  one awake), else "FIGHTING MONSTERS" (the user); "LURING THE MONSTERS OUT" (a hold); a switch
  while it is worked (pressed, or its sector moving after: "OPENING A DOOR WITH A SWITCH",
  "WAITING FOR A LIFT"), barrels while shot at; a lift or crusher on the route waited at, past
  the walk up to it ("WAITING FOR A LIFT", "RIDING A LIFT", "WAITING FOR A CRUSHER TO RISE" -
  not doors: 90 of the 103 timed in the user's Episode 2 run opened within 1.5 s); "GETTING
  UNSTUCK"; an item fetched, of any detour ("GETTING THE SHOTGUN", "REPLENISHING AMMO",
  "GRABBING THE SOULSPHERE"); a telefrag; "LOOKING FOR A SECRET". Nothing shown for none.
  Spelt as Doom spells it on screen ("GETTING GREEN ARMOR", "GETTING BLUE ARMOR" - the colour
  the user's, "GETTING AN ARMOR BONUS"), "armour" in the code and the console.
  The user's first run with it (Episode 3, copy scratchpad user-e3c): E3M2's sweep read
  "EXPLORING BEFORE LEAVING" over "REPLENISHING AMMO", and the level ended - the clip lay 64 past
  the exit pad, whose four sides are walk-over exit lines; the route round the pad cut its corner
  (a walk-over line triggers with the player's box touching it and its middle crossing the line
  drawn on). Items by a walk-over exit line (`K_Specials_ByExitLine`, 128, as places had since
  E3M5) are no longer gone for nor swept for (`k_item_t.by_exit`). E3M2 explorer, salts 7 and
  443: both left by GO TO EXIT.
- **Timing**: a new subgoal's line shows once it has held 0.7 s (an item 1.2 s, so passing
  pickups never show; a fight, a switch or a lift 0.5 s), and a line shown stays at least 1.5 s
  (a switch's or lift's 1 s) while it is still true; the goal's, steady, 1.5 s and 3 s (a place
  begun or done does not end the goal: the key's line and "exploring while" getting it are the
  same goal). Once what a line says is over (the key picked up, the last monster dead, the door
  open - for the subgoal's, it is none of the lines true now), the next shows 0.2 s later,
  whatever the waits (the user, E2M1: the blue key's line stayed a second or two after it was
  picked up; now 0.2 s). A run out of a fight, a fall back, the level's end or a death at once
  too. Lines cross-fade over 0.25 s.
  First tried cinematic (1.5 s to show, 4 s on screen, a fight held over gaps of 4 s): the user
  saw "OPENING THE WAY" while the bot ran on through corridors for a switch 4400 units off, and
  "FIGHTING MONSTERS" well after the imp died - rather a little shaky and true. E1M1 explorer: 26
  lines in 91.5 s, none on screen under 1.3 s.
- **Doom's messages stay**, as the player has them set. First turned off while the overlay was
  on, so nothing printed under the logo; but crispy's "A secret is revealed!" went with them, and
  a secret found is news an audience wants (the user: the messages do little harm).
- Every line shown is logged ("overlay: GETTING THE RED KEY", the subgoal's "overlay below:
  FIGHTING MONSTERS"), to count the changes.
- **The chainsaw's lines** (the user, 2026-11-26: the bot is very good with it - an easter egg):
  in place of the fight's line, one of 11 ("RIP AND TEAR", "CHAINSAW DIPLOMACY", "HERE'S JOHNNY!",
  "LOOK MOM, I'M A LUMBERJACK!" - 65% of the picture's width at full size, the longest of them),
  while the chainsaw is the weapon combat chose for the target (`sawing`: brought up for it, or
  kept up for it - even if no fight starts after all), and on through the fight while it stays in
  hand, between the monsters of a pack. Never for a chainsaw merely in hand: brought up by the
  game at its pickup, or carried on after the sweep with no target it was chosen for. Drawn at
  random, each once before any again, never the same twice running; another fight with it within
  5 s of the last keeps the same line, so a pack sawn through reads as one.
- **Two levels** (the user's idea, 2026-11-26, after watching Episode 2; designed 2026-11-28):
  - What was wrong with one line: a couple of lines dominate it ("FIGHTING MONSTERS",
    "COLLECTING LOOT"); "COLLECTING LOOT" shows sometimes while the bot is already going to the
    exit after the sweep; some lines hardly ever show (the waits for a floor or a lift).
  - Measured in that run (copy scratchpad user-e2c, 43 minutes): 658 changes, "COLLECTING LOOT"
    on screen 20% of the time, "FIGHTING MONSTERS" 18% (188 times). "COLLECTING LOOT" was the
    exit read as the sweep while the sweep lasted (nothing left, or its time up), fetching or
    not: E2M7, 24 s and 9855 units to the exit under it after the last item. The waits: lifts and
    crushers on the route are the nav's own (`k_navaction_t`), never on the brain's list -
    about 35 lift waits or rides and 6 crusher waits, one shown.
  - The idea: a **dominant goal**, steady - getting a key, going to the exit, collecting loot,
    exploring, escaping a fight - and under it a **subgoal**, changing much faster - fighting a
    cacodemon, getting the shotgun, replenishing ammo. The brain's list has that split already:
    the goals (key, exit, place, boss, escape, fall back) under, the detours (items, switches,
    barrels) on top, combat beside it. Done so, that run's goal line would have changed 167
    times (median 9.5 s on screen), 308 lines going to the subgoal's.
  - The user's choices: "fighting monsters", its own line for the tougher ones; the subgoal's
    smaller and paler; exploring - an explorer's place can come at any time on the way to
    anything - as a decoration of the goal: "exploring while getting the blue key".
  - **"IDLE"** while a boss whose death ends the level dies: the bot only waits then, not
    "GOING TO THE EXIT" (E2M8: 3 s of it). And it stays put (the user, the first test: "IDLE"
    shown, the bot ran on for the soulsphere it went for in the fight with 5 health left):
    `StayForBossEnding` drops every goal above the exit, the route and the run out of the fight
    once, and the brain plans nothing more; combat still looks after the player.

## 4. Milestones

Each milestone builds and runs; the user reviews and commits between milestones.

1. **M0 Skeleton** - vendor ImGui, `karp/CMakeLists.txt`, the two top-level CMake lines, `karp.c`
   with `K_EnableAutoplay`/`K_EnableConsole`, `k_log.c` (stdout + `karp.log`), H1.
   Done when: the build passes, `-autoplay` writes a log line, and a normal run is unchanged.
2. **M1 Console window** - H3, H8, H9, event filter, `k_settings`, remembered placement, console
   with status line and rolling log pane.
   Done when:
   - without `-karpconsole` no second window appears;
   - the console reopens on the same monitor, at the same position and size, after a restart;
   - typing in the console does not affect the game;
   - the game's X opens the quit prompt;
   - Alt+Enter still toggles fullscreen;
   - startup log lines show in the pane.
3. **M2 Map view** - H4, `k_map` line snapshot, automap-style drawing, zoom/pan, live player arrow.
4. **M3 Subsector polygons** - polygons, centroids, sanity checks (logged), overlay, hover info.
5. **M4 Nav graph** - portals, live passability, graph overlay.
6. **M5 Pathfinder** - A*, `k_nav` planning, GOTO from a click; the console draws the route and
   the Bot tab shows it, the log says why when there is none (no movement yet).
7. **M6 Driving** - H2, H5, H6, H7, prediction, controller, arrival, replanning, stuck detection.
   **How we proceed from here:** play the maps one by one with the bot and fix whatever stops it
   from finishing them, rather than perfecting each feature first. That gets a "not yet perfect,
   but working" bot through the levels; the follow-ups below are the known candidates. We start
   with Doom II (more line types; Doom is mostly a subset), with `-nomonsters`.

   Playthrough log (Doom II):
   - MAP01: finished in 8.0 s (exit door, exit switch). Fixes it took: the closed crossing ahead
     is looked for from the player's route cell on, not only at it; the spot for working a door
     is in front of the middle of its line, not of a portal at the doorway's edge.
   - MAP02: needs keys and switches, which led to the goal stack (3.5): the bot pressed the
     switches for two doors (tags 5 and 8), found that the red bars need the red key, and went
     for it. Narrow gaps (between the bars, and a 32-unit passage beside a closed block) and
     wall corners it clipped led to the clearance checks (3.2.1). It then stops at the red key:
     the key is reached by a **running jump** (follow-up 7). Skipped for now, to come back to.
   - MAP03: the exit is reached through a **teleporter** (line 418, a walk-over teleport to sector
     7), which led to teleporters (follow-up 8). A run on Doom E4M3 (by accident) showed the bot
     teleporting and carrying on, until it got stuck on a torch (follow-up 3). On MAP03 the
     teleporter sits in a wall niche 112 units up, reached once switch 431 raises the strip in
     front of it; the switch is behind the blue door. The bot works that chain out, but the blue
     key looks out of reach behind "a gap narrower than the player" at the foot of a staircase
     (line 98). That gap is false: the steps are 8 units high but only 16 deep, and the clearance
     check judges every line near a crossing from the floor the player starts on (32), so the
     second step (64) counts as a wall 16 units from the first riser. In the engine the player
     stands on the highest floor under its box: once on the first step (56), the next one is only
     8 higher. Fixed: lines wholly past a crossing are judged from the higher of its two floors
     (3.2.1). The bot then took the blue key, rode the fast lift, pressed switch 431 and headed
     along the raised strip for the teleporter, where it drifted with its centre a unit off the
     strip: still standing on it, but Karp placed it in the cell below, from which nothing was
     reachable. Fixed: the player's cell is the one it stands on (3.2). Finished in 36.3 s:
     blue key, switch 431, teleporter, switches 445 and 498, red key, lift, red door, exit switch.
   - MAP04: the exit is behind bars opened by red key switches, and the red key lies on
     **stepping stones**: pillars 64 high (sectors 38, 42, 44) with 24-unit gaps of floor 0
     between them. The first pillar is a lift, lowered by walking over a 16x16 box elsewhere
     (sector 78, lines 408 and 409, walk-over lift, tag 15). Gaps narrower than the player need
     no jump, but the graph has no links between cells that share no border, so a route over the
     lift never reaches the key and the bot never goes for the box (follow-up 7). Skipped for
     now, to come back to.
   - MAP05: finished in 39.0 s (two keys, five walk-over lines for lifts and a rising floor, two
     switches, four doors, exit switch). Fixes it took (3.2, 3.4, 3.5):
     - a passage whose ceiling is level with the floor in front of it looked too narrow, with
       nothing to fix it; the floor in front is a lift that takes the player down to it, so for
       a gap too narrow the brain now also tries the sectors on either side of the crossing;
     - pressing a switch, the bot's box touched an 8-unit ledge in front of the door, which the
       standing cell from MAP03 then picked, and every way out of it was too narrow: the cell
       under the box now counts only when more than a step above the one under the centre;
     - the red key lies on an impassable line: the bot goes to a pickup spot beside it;
     - a walk-over line was "crossed" by going round its end: when the route does not cross the
       line, the bot walks up to it first.
   - MAP06: the blue key is reached by a **jump** (follow-up 7). Skipped for now, to come back to.
     (Finished since, see the jumps below.)
   - MAP07: a **boss map**: the way to the exit opens only when monsters die (follow-up 10), so
     with `-nomonsters` it cannot be finished at all. Skipped until combat.
   - MAP08: the way to the exit is over ledges reached by **jumps** (they start lowered and rise
     during play; follow-up 7). Skipped for now, to come back to. (Finished since, see the jumps
     below.)
   - MAP09: another **jump**, found by the user playing it: from a lift at about (700,1647)
     (sector 12) across to about (380,1444) (sector 6, floor -64). Without it the bot sees no
     way on and chases switches it cannot reach. Skipped for now, to come back to. (Finished
     since, see the jumps below: the jump is from the lift onto floor 6 once switch 126 raises it.)
   - MAP10: finished in 45.4 s with no changes (yellow key, blue key, nine doors, exit switch).
   - MAP11: the exit area (the north part of the central circle) is reached by a **jump**, per
     the user; the bot sees only a 296-unit step at line 796. Skipped for now, to come back to.
     (Finished since, see the jumps below: what it lacked was the fence of pillars.)
   - MAP12: finished in 84.9 s (yellow and blue keys, a teleporter, eight switches, perpetual
     lifts, exit line). Fixes it took (3.2.1, 3.4, 3.5):
     - a diagonal blue door between two short jambs on one line looked like a closed sector:
       portals are now split per line, which also settles the impassable-lines TODO;
     - the bot lowered a lift first and fetched the yellow key meanwhile, the lift going back up:
       keys first;
     - the exit area is reached over perpetual lifts, judged as steps too high: lifts that come
       down by themselves are waited for, ridden up and ridden down;
     - USE TRIGGER for a door whose one-shot switch was used already: only sectors some line
       still moves.
     The new key order sent MAP03's bot out of a switch alcove past a pillar, where it stuck
     against the corner: the controller now slides along walls (3.4).
   - MAP13: three keys in a chain (yellow behind red, red behind blue), teleporters and a lift
     ride all worked: the bot had the blue and red keys after 53 s. The yellow key is on top of a
     stepped pyramid (96-unit steps) beside a perpetual lift (sector 20, 16 to 400): from the
     lift's top it takes a **running jump** of about 140 units, dropping 96, onto the key's ledge
     (follow-up 7). Skipped for now, to come back to. Also seen: after the red key the bot gave up
     on a step that was still shrinking by a unit a tic (a floor moving down, follow-up 9).
   - MAP14: the red skull key (near the plasma gun) is reached by a **jump** over several gaps,
     straight north from about (2021,572), per the user (follow-up 7). Without it the planner
     goes round in circles (bars behind the red door, the red key behind a switch room) and
     gives up at once. Also seen: the switch room (sector 256) is entered through a doorway
     exactly 32 wide (sector 302; Karp needs 34) and has a crushing ceiling started by walk-over
     lines just outside (73, stopped by 74): the bot knows nothing of crushers or damage yet.
     Skipped for now, to come back to.
   - MAP15: the yellow key is in a room left by **stairs** that a switch builds (line 634,
     special 127). Karp knew only the tagged first step, so the bot saw no way out: stair
     builders now count as moving every step of their chain (3.5). The bot pressed the switch,
     and with no way left while the stairs rose it waited and planned again (3.5). From the top
     of the stairs, though, the way on is a **jump** from the central tower to the southwest
     region with the yellow door, per the user (follow-up 7). Skipped for now, to come back to.
     (Finished since, see the jumps below.)
     The failure log now gives every candidate's reason, which showed both exits blocked further
     on, past the stairs.
   - **Setting off right after a press** (3.5): the bot no longer stands at a switch until what
     it moved has stopped, but heads for the door, lift or rising floor at once and waits there.
     Times: MAP03 40.0 -> 34.2 s, MAP05 33.0 -> 30.7 s, MAP12 84.9 -> 77.1 s (MAP01 and MAP10
     have no switches on the way). It took three more changes: a door already opening counts as
     open for the way out of it (MAP12's route went on through a door still rising), rides work
     on any rising floor and are judged for width on arrival (MAP03's strip), and a teleporter
     reached by a ride waits for the ride first.
   - MAP16: passed, 40.3 s: blue key (top of the spiral staircase in the nukage), the blue door,
     the red key, two tag-18 lifts and the red-key pillar to the exit. Three fixes:
     - At the top of the first staircase the bot pushed into the end of an 8-unit wall stub
       beside it: wall avoidance now measures with the player's square box (3.4).
     - The red-key pillar (a 32x32 door, sector 109) in the mouth of the corridor to the exit
       counted as open, like every manual door, so the gaps beside it looked wide and the bot
       went for the exit without the red key. Doors now count as open only where the player opens
       them on the way (3.2.1): the gaps are exactly 32, too narrow, and the pillar is a locked
       door, so the red key comes first.
     - The red key's room lies behind the blue door, a one-way door with a strip 8 deep behind it
       that then looked too narrow, so the red key looked out of reach. A door the player
       would be standing over all along a crossing now counts as open there (3.2.1), and the
       brain goes for the blue key first.
     Also seen: having ridden one tag-18 lift up, the bot found the second one back up and
     pressed another tag-18 switch for it, which works out. Wall avoidance is now box-measured on
     every map; the regression maps pass at their earlier times (MAP12 79.9 s, lift timing).
   - MAP17: the red key lies past a zig-zag bridge over a pit, each zig a step of 16 down; at full
     speed the bot flew off a turn into the pit, with no way back. That led to careful speed near
     edges (3.4), which first broke MAP16 (a leg along a landing's open edge, now routed through
     the cell, 3.3) and showed that wall avoidance steered the player off ledges (now judged from
     the floor it stands on, 3.4). The bot now crosses the bridge, takes the red key and works
     through five switches and two lift rides. Also fixed: after a walk-over line it could not
     reach (line 375 is only crossable from its high side, 144 up), the goal waited 15 s for
     moving sectors that could not bring the line back (3.5); it now gives up at once. Then the
     bot sticks on a **barrel** on a staircase (four barrels, a way past them 12 units wide), and
     the engine does not slide the player along things. **Needs solid things** (follow-up 3).
     Skipped for now, to come back to. Also seen: walk-over line 375 counted as reachable because
     the route to the spot past it went round its end; only nav found the near side out of reach.
     Falls and push-backs are now logged: "dropped N units", "back in route cell".
   - MAP03, again: now stuck at a torch on the way to switch 445, at (3572,3424). With the slower,
     careful approach the bot no longer slides past it at the old speed and angle. An expected
     regression: **needs solid things** (follow-up 3). MAP01 8.1 s, MAP05 31.0 s, MAP10 45.5 s,
     MAP12 80.5 s, MAP16 40.9 s still pass.
   - MAP18: passed, 32.5 s. The way on starts behind a door opened by **shooting** its face (line
     39, special 46, GR door open stay), which Karp did not know: the passage in front looked
     "too narrow" (the closed door 8 units in), with nothing to fix it. Gun switches are now
     triggers like switches, shot with a hitscan weapon (3.4). The bot shot it with the pistol in
     hand, then took the yellow and blue keys (a teleporter, a stair switch, a lift ride and a
     teleporter back) to the exit. The weapon change was not needed there, so it is untested in
     play. The map load reports 2 small holes (8 units) and 43 cells apart from the rest; they did
     not matter.
   - MAP19: the route to the exit crosses a river-shaped sector lined by a ring of blue torches
     that together form a wall: open in the geometry, impassable with the things. The bot sticks
     on a torch at (-1394,669) and every exit route leads there. **Needs solid things**, and not
     only steering round them: the pathfinder must plan round them too (follow-up 3). Skipped for
     now, to come back to.
   - MAP20: no way to the exit from the start: every route to the raised parts (the walkway with
     walk-over line 557, tag 15, which lowers the way to the exit; the room with line 271, which
     opens the door to a teleport pad) climbs out of the big floor at -72 by a step of 144 or
     264. The way up takes a **jump** over a gap, per the user (follow-up 7). Skipped for now, to
     come back to. (Finished since, see the jumps below: the way up is a teleporter onto a block
     that sinks to the walkway; the jump is on the way to it.) Seen on the way: the pad (lines 874-877, tag 16) sits inside walk-over lines
     300-303 that lower the block it teleports onto, from 400 (above the walkway's ceiling) to
     176, so stepping onto the pad does both, in the right order.
   - MAP21: after the first teleporter the route ran past a yellow-key block (sector 58, doors on
     three faces, a plain fourth) through a strip exactly 32 units wide, and the bot stuck there.
     The narrow check only looked at crossings, and those on either side of the block were 24
     units off: gaps inside cells are now checked too (3.2.1, 3.3). The route then tried the gap
     between two yellow blocks (24 units diagonally), which looked open because the blocks' faces
     are door lines: a locked door now counts as open across its face only with the key (3.2.1).
     Then the bot went for the yellow key: four one-shot stair builders (lines 110-113, tag 18)
     each raise a staircase 16 units, and the first step (sector 51) is also a lift worked from
     its side walls (lines 133, 134). The fourth press was refused (at most 3 triggers per sector,
     now per line, 3.5); with it, the bot called the lift, rode it up the stairs, teleported, took
     the yellow key (24.2 s) and headed for the exit. A red-key door is in the way, and the red
     key lies on a raised lift (sector 16) lowered only by a switch on a platform 96 units up
     (sector 15), reached by a **jump**, per the user (follow-up 7). Skipped for now, to come back
     to. The regression maps pass at their times.
   - MAP22: ten switches, two teleporters and two lift rides went well, and the bot had the blue
     key after 17 s. The red key's door opens from switch 299 (tag 12) on a ledge (sector 16,
     floor -136) 88 units above a room; the lift in the room (sector 25, tag 11, lowered by switch
     289 behind door 23, tag 10) rises to -136 too, but 16 units short of the ledge, with room
     floor in between. The player's box walks across such a gap (its floor is the highest under
     it); Karp has no link there, so the ledge looked out of reach. The brain kept opening door 23
     and lowering the lift, found no way from the lift to the switch, and gave up once switch 276
     had been used three times. **Needs gap links** (follow-up 7). Skipped for now, to come back
     to. (Finished since, see the jumps below.)
   - MAP23: the starting area is full of barrels, and the bot sticks among them within 2 seconds,
     on its way to the first switch (line 9, tag 2). **Needs solid things**: going round barrels,
     or blowing them up (follow-up 3). Skipped for now, to come back to.
   - MAP24: blue key after 8 s, then a long run over 8-unit ledges at right angles above a nukage
     pit (sector 24 over sector 0, 512 lower), where the bot fell at a corner, rode a pad in the pit
     back to the start and fell again, round and round. Careful corners now brake earlier and
     cancel drift first (3.4): the bot takes the corners within a unit of the ledge's middle, and
     had the red key at 40 s, past two teleporters and switches 1004 and 990. Then it looped on
     the way out. The key's platform (sector 86, tag 25, lowered by switch 984 from sector 83)
     tops out at 128 under a ceiling of 176: with the player on it, it rises only to 120, where
     the player's head meets the ceiling, and turns back (3.2.1). Karp took it to reach its top,
     where 48 units of headroom left no way off, so the 64-unit step to sector 83 looked blocked.
     The brain pushed goals for both lifts; while the platform was high, it spent the time on goals
     already met, set off late, found the way closed again, and wrote off switch 978, the only way
     out of the room. Now a rising floor stops at head height and the way off is judged where the
     player can first step off: the bot rides the platform up, steps off at 43 s, presses 978 and
     teleports out over line 1013 while lift 69 is down, and **finished in 60.4 s**. Also new:
     a trigger goal whose crossing has opened ends before it is planned (3.5), and a lift that
     turns back on the player is never given up on (3.4; tested by holding the bot on the
     platform past its turn: it replanned and stepped off on the way down, 61.0 s). MAP01 8.2 s,
     MAP05 31.0 s, MAP10 45.9 s, MAP12 75.1 s, MAP16 42.2 s, MAP18 32.9 s pass, and MAP17 still
     gets its red key (then sticks at the barrels, as before).
   - MAP25: no way off the start platform (floor 280). Its only two ways down are drops through
     niches 16 units wide (sectors 41 and 47, floor -72) onto teleporter pads (38 and 46, the
     lower level's way back up; entered from the back of their lines, so they do not teleport).
     The player's box keeps it on the walkway until it has cleared the edge, then it falls onto
     the pad, never standing in the niche; Karp judges walkway-niche-pad as two crossings, and
     standing in the niche the walkway's face is 16 away: too narrow. GO TO EXIT failed at 0 s.
     **Needs gap links** (follow-up 7): a link from the walkway's end straight to the pad.
     Skipped for now, to come back to. (Finished since, see the jumps below: a drop past the
     niche.)
   - MAP26: all three keys by 42 s, then stuck 300 units from the exit, against a yellow-key
     pillar (sector 113): a free-standing door 16 square with door lines (34) all round, in the
     middle of a corridor 64 wide, leaving 24 units on either side. With the key, the pillar
     counted as open seen across any face, so the route squeezed past it, never through it, and
     nothing opened it. Now only doors set in a wall count as open across a face that opens them
     (3.2.1); the bot opens the pillar and **finished in 49.9 s**. On the way: simply dropping
     that rule broke MAP01 (a light sector before the exit door looked pinched) and MAP24 (an
     alcove 17 deep before an exit door looked too narrow), and judging chords near doors more
     loosely let MAP21's route slip past its locked red door. MAP01 8.2 s, MAP05 31.0 s, MAP10
     45.9 s, MAP12 75.1 s, MAP16 42.2 s, MAP18 32.9 s, MAP24 60.4 s pass; MAP03, MAP17 and MAP21
     end as before. Then, seen by the user: on the ledge round the pit in the big semicircular
     room (sector 13, up the spiral stairs), the bot turned back mid-ledge, went a few steps and
     turned again. Its centre had drifted a unit or two into a sliver of a cell along the pit edge
     (cell 96), which the route had already passed through, and that counted as being pushed
     back (3.4). Now it carries on: yellow key 1.4 s sooner, **48.5 s**.
   - MAP27: the red skull key sits on a central pillar (sector 50, floor 192) between four arms
     (sectors 51, 52, 58, 60, floor 128). About 28 walk-over lines (38, seven per arm, spread
     over the map and round the pillar) lower the arms to 0; switch 727 (71, S1, turbo lower)
     lowers the pillar to its highest neighbouring floor plus 8, and sits behind the blue door.
     First run: the bot pressed 727 at the blue door without the key (the door took the press),
     gave the switch up as doing nothing, then went after the step from an arm up onto the
     pillar by lowering that arm again: three minutes of walk-over lines that moved nothing, a
     yellow key fetched for one of them, past the blue key without picking it up. Now fixes go
     the right way, and a switch behind a locked door needs that key (3.5): yellow key, blue
     key, switch 727, red key, **finished in 80.9 s**. Pressed with an arm still up, 727 would
     leave the pillar at 136, out of reach for good (the arms only go down, and 727 is the only
     line tagged 32): a softlock a human avoids by crossing the arm lines on the way, as the
     bot's routes did too. Not handled: predicting where such a one-shot lowering leaves the
     sector, and lowering its neighbours first. MAP17 no longer chases walk-over line 375: it
     opens a door (sector 147) whose floor is 224 above the bot's, and a ceiling going up does
     nothing for a step. The rest pass as before.
   - MAP28: the red key is up a step of 64 from lift 82 (tag 10), which starts at the bottom,
     level with the room. Taking a lift for something that raises its floor, the brain pressed
     its switches (719-722, special 62): a lift at the bottom has nowhere to go, but the engine
     still sets it waiting, which counted as moved, so round it went, three times on each line,
     then failed. Now lifts only lower (3.5), the far walk-over line 402 that raises the lift is
     chosen, and a line after which no heights changed is tried no more. Then the gun switch for
     the exit door (line 573) "did nothing": the bot held a chainsaw, picked up on the way, which
     reads fire only every 4 tics, and each shot was a 1-tic press; fire is now held 5 tics (3.4).
     **Finished in 72.5 s**, no jump needed. The rest pass as before.
   - MAP29: GO TO EXIT failed at 10 s, "a step 320 units high at line 36". The exit hall (sector
     46) is reached only up a winding staircase (sectors 93-98, 296 to 568) from sector 93, where
     the tag 37 teleporter lands. Its pad (sector 40) is on an island (sectors 38 and 39, floor
     480-488) in a courtyard (sector 33, floor 400), with nothing to climb onto it: three pillars
     (sectors 41, 42, 44, floor 560, lowered to the courtyard by one-shot switches 825, 837 and
     975 elsewhere) stand between it and a ledge (sector 43, floor 528) about 180 units away.
     **Needs a running jump** from that ledge onto the island (follow-up 7). Skipped for now.
   - MAP30 (Icon of Sin): not tried. The boss brain spawns even with `-nomonsters`, and the
     level ends only when it dies: rockets fired into it from the top of a lift. **Needs combat
     and a hardcoded route** for that special path (by the user's choice, map-specific tricks
     are hardcoded per map, not built into the brain). Skipped for now.
   - MAP31: **finished in 41.6 s** at the first try, through twelve doors to the normal exit
     switch (line 549); the secret exit to MAP32 was the longer way.
   - MAP32: not tried. The exit opens (the doors tagged 666) when the last of four Commander
     Keens dies (`A_KeenDie`). Keens hang still and never fight back, a first target for
     aiming and shooting, but with `-nomonsters` they never spawn (they count as kills,
     `P_SpawnMapThing`), and with monsters there are 28 Wolfenstein SS and a Cyberdemon.
     **Needs combat**, efficient enough for a Cyberdemon. Skipped for now.

   **Where Doom II stands** after the first pass, with `-nomonsters`: 11 maps finish (MAP01,
   05, 10, 12, 16, 18, 24, 26, 27, 28, 31); 14 need gaps or jumps (follow-up 7: gap links for
   MAP04, 22, 25; running jumps for MAP02, 06, 08, 09, 11, 13, 14, 15, 20, 21, 29); 4 need solid
   things (follow-up 3: MAP03, 17, 19, 23); 3 need monsters and combat (follow-up 10 and later
   stages: MAP07, 30, 32).

   **Solid things** (follow-up 3, first part: blocks in the map, 3.2, 3.2.1, 3.4):
   - MAP03: **finished in 33.6 s**: the route goes round the torch on the way to switch 445.
   - MAP27 broke twice on the way and was fixed. A skull rock stands inside a diamond of
     walk-over lines, 11 units from each: every spot past a line's middle lay under the rock, so
     the second line of the diamond had no way to it; walk-over lines are now tried along their
     length (3.4). Then a leg ran along the edge of a skull pile's square and the bot stood stuck
     22 units off it, head on: solid things are now gone round in steering (3.4). Finished in
     80.3 s, as before. Watched one by one, two things to improve (not fixed yet): the lift
     beside the skull rock is lowered at the start long before it is any use (follow-up 12),
     and a one-way door that closes before the bot gets back to it costs a switch (follow-up
     13).
   - MAP17: the barrels on the staircase are planned round now, and the bot gets all three keys
     (blue at 63 s, yellow at 84 s), working seven switches and five lift rides. Then the way to
     the exit (floor 600) is a step 112 high (line 935) into a room that is also reached
     through a block 24 wide (sector 80, tag 30) that a switch far off lowers (line 1101). The
     route's first blocked crossing is the step, which nothing fixes, so the brain never looks
     further along the route; not a solid-things problem. Watched one by one (the user: a nice
     slalom between the barrels), two more things:
     - **The ditch.** Switch 491 (tag 19) sits in a 48-unit alcove at the end of a ditch 64
       wide and 288 deep (sector 40). The bot drops in to press it, and the switch raises the
       ditch floor too, at half a unit a tic, so it rides 15 s back up. With jumps (follow-up 7)
       the bot could keep out of the ditch (the user's note, optional). Also possible without
       jumps: in vanilla, use ignores height (`PTR_UseTraverse` only needs an opening on the way,
       here 168 and 48 units), so the switch can be pressed from the ditch's edge, 288 above.
       The line goal spot (3.4) only looks straight out from the switch, which is all ditch; a
       spot on higher floor within use range would save the drop and the ride. An idea, for the
       user to decide.
     - **South staircase, then north** after the blue door: not a detour. The yellow key lies on
       lift 164 (floor 224), ringed by a walkway at the same height (sector 165) that everything
       around is 80-160 below, so the only way on is to lower the lift and step on from the west
       (floor 64). That floor is reached by dropping past walk-over line 722 from the area
       behind door 153, and door 153 opens only from switch 677, at the top of the south
       staircase, a dead end. So: up the south stairs for the switch, back north through the
       door, down past line 722 (which lowers the lift), onto the lift. The brain chose the door
       route because no route avoided the door (one with the lift alone would have cost less).
   - MAP19: the rows of blue torches along the river are walls (3.2.1), so the old route is
     closed, and now every route left passes a gate of three key bars (sectors 12-14, 8 and 16
     wide with 8-unit gaps; their door faces look north, the side the player comes from) that no
     single door opens wide enough. GO TO EXIT fails at once. The map's real way round is still
     to be found.
   - MAP23: the start hall holds 208 barrels: a fence north of the start (12-unit gaps), rows
     with 44-unit gaps down the hall (passable). The planner prefers the route east over a
     128-unit step at line 9, since every route out crosses something unfixable further on,
     presumably a barrel fence to blow up (it was not: a gap link, see "MAP23 played through by
     hand" below). Earlier
     the brain took the door switch at line 9 as the fix for that step, which it is not (it
     raises the strip's ceiling and leaves its floor 128 up); since the fixes go by direction
     (3.5), it no longer does.
   Regression set unchanged in time (MAP26 49.1 s, MAP28 72.7 s, MAP12 77.8 s), MAP21 ends as
   before. Now 12 maps finish (MAP03 added to the regression set).

   **Bars that must be opened together** (3.2.1, 3.5): MAP19's gate, the way to the exit, is a
   passage 64 wide (x 192-256) holding a blue bar (8 wide), a red one (16) and a yellow one (8),
   with 8-unit gaps. One bar open leaves 24 or 32 units; the red one and either other leave 48.
   A debug dump of the gate showed the crossings between the bars as open (both bars "near all
   along", so counted open) while the chords there saw them closed, so the route ran into an
   8-unit gap and stopped at a pinch, which has no fix. Now free-standing doors count as closed,
   and a door that narrows a gap is opened from its face. With the user, no working out of door
   combinations at level load: the bot responds as it goes, one key, one bar, still too narrow,
   the next key.
   - MAP19: **finished in 100.9 s**. The blue bar was the cheapest first (the trip to its key and
     on to the gate), but GET BLUE KEY found no way (a 40-unit step at line 666 that nothing
     lowers) and failed for the level. The red key took three switches (lines 1205, 419 and gun
     switch 618); back at the gate the bot opened the red bar (51.6 s), the gap was still too
     narrow, so it fetched the yellow key (walk-over lines 443 and 504) and opened the yellow bar
     (100.1 s), then walked through to the exit. The worst case the user described, as designed.
     Two things seen, not fixed: the blue key may have been reachable after the red key's
     switches (it lies 570 units from the red one), but it was given up for good (follow-up 11);
     and the red key in hand made the red bar cost nothing, so the bot carried it straight back to
     the gate, though the red bar alone could never be enough (seeing that would take the
     combinations the user ruled out).
   - Regression set unchanged in time; MAP19 added to it. MAP21 ends at the same point, with a
     different reason: the red door at line 210, whose key it cannot reach, instead of a gap next
     to it.

   **MAP23 played through by hand** (the player trace, 3.10; 171 s, with some detours). Route
   experiments first showed that barrels were not what stopped the planner: with barrel crossings
   counted as fixable, every route to the exit still climbed the 128-unit step at line 9, and the
   teleporter behind the south door only led back into the hall. The way, from the trace:
   - Off the start square (line 0 opens the shotgun closet), south through the slalom, door 5,
     line 52 (opens the east strip, sector 35), the teleporter (tag 3) to a landing among barrels
     (448,-576), north between two rows of barrels to sector 16, a teleporter to the west room
     (floor 192). There line 113 opens the strip door into the hall (sector 53) and switch 111
     raises the hall's south triangle (sector 46) to 128, making it a lift (switches 108 and 109).
   - From the triangle at 128 into the east strip (sector 35, 128) at its corner: the only line
     between them (114) is 16 units long, beside a wall, and the player's box crosses a sliver of
     hall floor (0) with its centre (lines 108 and 9 crossed in one tic) without ever leaving the
     128 floors. For the point model it is a drop, and line 114 too narrow: **a gap link**
     (follow-up 7). The user confirms there is no other way into the east part.
   - East stairs, sector 4, the pit (floor -128, damaging) and its teleporters to the west part
     and to sector 5; from there, the yellow skull key (walk-over lines 386, 230 and 289 work the
     doors on the way); back by teleporters to sector 13, door 350, the yellow door (line 359),
     and the exit room.
   - Barrels: the start hall's need no shooting (the slalom is passable), nor the landing's (gaps
     of 44-76 units; the user shot them from the pad and lost 73 health to four blasts, a
     berserk pack nearby put it back to 100). One must go: barrel (1184,-320) stands in the
     middle of the 64-unit way into the exit room, 22 units from each wall, and it chains to
     three barrels on a ledge beside the corridor, the last 64 units from the yellow door: from
     the corridor that is about 80 health. The user shot the ledge barrel from outside the yellow
     door (966,-356); the others went off out of sight and did no damage. A blast only hurts what
     the barrel can see, and the bot must know that (follow-up 3, second part).
   So MAP23 waits for gap links first, then barrels. Both done: MAP23 finishes without monsters
   in 68.7 s with 103 health, the exit barrel set off through its chain (7.9), and is in the
   regression set.

   **Jumps** (3.2.2, follow-up 7). MAP02 played through by hand first (the trace): the red key's
   area is reached by a running jump west over a pit 96 wide (sector 73, floor -40, 8 below the
   takeoff floor) into a window 96 wide (line 248) with a ceiling 72 high; flown 64 units, at
   least 9.1 a tic, where running gives 16.7. Agreed with the user: one model, straight jumps
   only, a margin, monsters cleared first (later); measured: no bloat (3.2.2).
   - MAP02: the jump worked at once (off the edge at (1453,251) at 13.0 a tic, landed at
     (1388,251)). Two older gaps showed up behind it, on ground the bot had never reached: it
     waited 2 s at each switch that lowers a bar (sectors 15 and 16), since a floor going down was
     no crossing to wait at, and the bars' far faces made the crossing look too narrow until they
     were down (3.2.1, floors that come down); and the fast door between the switches shut while
     it waited, so the blue key was given up for good (3.5, a way that shut on the way).
     **Finished in 42.2 s.**
   - MAP24 (in the regression set, 60.4 s) found a shortcut by jump: from a teleporter's arrival
     platform over the nukage onto a walkway 16 wide, and fell off it, again and again. Three
     things: the check stopped at touchdown (now it brakes and must stop on the landing); the
     run-up crossed an earlier route cell, which sent the bot back from the edge; and flying over
     a later route cell cut the corner after the landing, straight over the nukage (3.4, jumps on
     the route). **Finished in 62.1 s**, by the jump.
   - Regressions: everything finishes. New: MAP02 42.2 s, MAP21 62.5 s, MAP17 152.3 s (it now
     gets past the step that stopped it). MAP12 74.1 s (77.8). The rest unchanged. Seen by the
     user, not looked into yet: on MAP21 the bot lowered a lift in a nukage pit, did not step on,
     called it again, and only then rode it.

   **The maps waiting for jumps, one by one** (watched by the user; findings noted, fixed after
   the run-through):
   - MAP04: stalled before the jumps, at a walk-over switch in a corner. The red key's lift
     (sector 38, tag 15) is lowered by crossing lines 408/409, two sides of a box 16 square and 16
     high in room 50's north-west corner, 8 units from each wall. Crossing them puts the player's
     centre in an 8x8 spot on the box, exactly its width from both walls; with Karp's 17 units of
     clearance that is no way at all ("a gap narrower than the player at (-632,1884)"). A human
     runs into the corner and the walls slide it onto the box: the last step across a walk-over
     line could aim a few units past it and drive straight in, without the clearance margin.
     Also a loop: with no way, the brain waits while sectors move, and the only one moving was
     the fast door it had just opened itself (sector 77, special 114, shut after 4 s), so it
     pressed door switch 388 every 5 s. A door the bot opened and that will only close again
     should not count as a reason to wait. (The spot was enough, the goal on it was not: see
     "MAP04 finishes" below.)
   - MAP06: **finished in 79.3 s**, after two fixes. The blue key is reached by a long jump from a
     lift (sector 122) south over a pit, 304 units, which was not found: a run straight south
     touches down on a pillar's top 16 square level with the lift and could not stop there, so
     the check threw it away, where the engine carries the player on (now it runs on, 3.2.2). And
     the walk-over line onto the lift (183, WR) lowers it, so the jump works only once it is back
     up (the user): now a ride, waited at the run-up's start. The red key takes a second jump.
   - MAP08 ("Tricks and Traps"): **finished in 26.9 s**, after five runs and a hand-played trace
     (the user). Four jumps were not found or not taken: the hop off the strip behind the yellow
     door needs no run-up to speak of (22 units of floor: no minimum run-up now); walk-over line
     599, crossed on the way to the red key, lowers the island the way back starts from (sector
     80) into the slime, so that jump did not work, with no fix sought (now a blocked crossing,
     fixed by switch 572, which raises it); the jump back from the yellow key's ledge only exists
     once its door is open (a search again when a sector stops moving); and the corridor of
     sinking pillars to the exit starts from a strip 8 wide behind the red door, closed at level
     load (doors count open on the takeoff floor). Then the pillars: each sinks a unit a tic once
     stepped on, and the bot backed up along each for its run-up and braked after each landing;
     now it hops on with a run-up of 8 and does not stop on a sinking floor, turning north at the
     end as the user described (3.2.2, 3.4).
     Seen, not fixed: the bot pressed switch 572 while the island was still finishing its way
     down from line 599. The engine ignores a switch on a busy sector and leaves it usable (S1
     changes its texture only if it starts the mover), but the brain counted the old mover as the
     press working, found the jump still not working, and walked back to press again (about 2.3 s
     lost). A switch whose sector is still moving should be waited for before it is pressed, or a
     press that did not take (the line kept its special) should not count as done.
   - MAP09 ("The Pit"): **finished in 105.2 s**, after a hand-played trace (the user). At first the
     bot gave up at once: the yellow key is reached over three jumps that only exist once a
     sector has moved (floor 6 raised by switch 126, door 33 opened by switch 157, the stairs from
     line 380 with door 101 opened by switch 455), so it saw no way at all. Now they are found as
     if those sectors had moved, and their fixes are the switches (3.2.2, 3.5). Two more things
     were needed: rays at 45 degrees (the jump out of door 33 runs along its wall onto a ledge off
     to the side), and wall sliding in the run (floors 6 and 4 touch only at a corner of door 8,
     closed until a line past floor 4 opens it; the player slides along the door's face to get
     across). Stairs were already known (k_specials follows the chain). The bot built the stairs,
     raised floor 6, rode lift 12 and jumped onto it, crossed at the corner, opened doors 8, 3 and
     33, jumped out of 33, got the blue key, opened door 101 from switch 455 and went up the
     stairs onto its sill, as the user did.
     Seen, not fixed: the jump out of door 33 left the edge at 3.8 units a tic, where the check
     has 13.5, 38 units off its line along the door's north wall, and fell short; the bot walked
     round (6 s) and made it the second time at 4.4, landing on the corner of the ledge. And on
     the way to the exit it worked switches 442, 403 and 428 twice each (the user): lift 123,
     lowered first, was back up by the time door 130 further on was open again. Fixed by "lifts
     last" (3.5): **94.6 s**, every switch once.
   - MAP11 ("Circle of Death"): **finished in 91.2 s**, after a hand-played trace (the user). At
     first the bot gave up at once: switch 615, which lowers the way to the exit, stands on a
     ledge 136 above the nukage, reached up spiral stairs behind the red door and a fence of
     pillars 16 apart (sectors 23-27, 34, 35). Walk-over line 516 opens the four pillar doors
     (blazing, they shut again) and line 539 lowers the three pillar lifts; either leaves gaps 56
     wide. The gap between two pillars is a crossing narrowed by them, which the brain could fix,
     but each gap is 24 long and pinched inside its own cell too, and a pinch cost as a wall, so
     the cheapest route was the unfixable step from the nukage. Now a pinch is fixed like a narrow
     crossing (3.2.1, 3.5). The bot got the blue key, worked switches 433 and 462, jumped onto the
     red key's ledge, crossed line 516, went through the fence and up the stairs to switch 615,
     and on to the exit over two more jumps.
     Seen: after switch 615, USE TRIGGER for sector 4 failed ("no line moves the sector any
     more"): the switch had moved it too, though not low enough to step onto. Harmless, the exit
     goal found its way by jumps.
   - MAP13 ("Downtown"): **finished in 98.3 s** as it was, then **93.2 s**. The red key lies on a
     platform (sector 165, 392) in a pit (164, 200) ringed by a ledge (163, 448), which walk-over
     line 902 lowers for good. Right after crossing it, the bot planned to teleport into the pit,
     wait for the ring to come down within a step of the pit, get on it and jump onto the
     platform: but the jump needs the ring high. Now a jump off a floor sinking away is a gap
     (3.2.2), and the bot goes for the blue key and the teleporter onto the platform at once.
     Not a fault: the yellow key is reached over a perpetual lift (sector 20, lines 918 and 952
     start and stop it) that runs 384 units at a unit a tic, about 25 s down and up.
     Seen, not fixed: after the jump towards the blue door (line 1077), the bot stood at the door
     for a second, stuck, before a replan opened it; perhaps a waypoint in front of the door that
     the box cannot quite reach after the landing.
   - MAP14 ("The Inmost Dens"): **finished in 59.9 s**, after a hand-played trace (the user; 2:02
     with some wandering). The bot looped among self-closing doors (WR blazing doors opened by
     the walk-over lines in front of them) and switches. Three things: the red key is reached by
     a jump out of a window (sill 118, 16 deep, 64 wide) over a courtyard, a fence and water,
     with the run-up in the corridor a step below, and the margin's side starts always hit the
     low sills beside the opening (3.2.2: run-ups from a step below, starts moved to the middle);
     once switch 416 had opened the door on the way, the goal on top was still a switch for
     another way round (3.5: goals below with an open way drop those above); and a sub-goal
     whose switch was behind the red door being fetched kept opening the doors in front (3.5:
     no fix past a dead end, lifts last only without a missing key). Now: switch 416, the red
     key over the window, switches 533 and 1500, the blue key, doors 155 and 71, the exit.
     The jump search on MAP14 takes 160 ms (152 jumps, 21 more as if a sector had moved).
   - **Regression after MAP06-MAP14** (22 maps in parallel: the 16 of the set and MAP06, 08, 09,
     11, 13, 14). 19 finished: MAP01 8.2 s, MAP02 42.2, MAP03 33.5, MAP05 31.1, MAP06 80.4, MAP08
     27.0, MAP09 97.6, MAP10 45.9, MAP12 80.1, MAP13 93.3, MAP14 59.9, MAP16 42.0, MAP17 152.7,
     MAP18 32.9, MAP19 101.9, MAP21 56.1, MAP26 49.2, MAP27 79.8, MAP31 41.4. Three did not (the
     user watched and quit them), all from jumps found as if a sector had moved, starting from a
     cell far below where they take off (3.2.2), which the routes had not met before:
     - MAP11 (91.2 s before): after both keys, a loop of "running up for the jump to (504,2429)",
       "missed the jump: down at (589,2339), 112 below", until the player died in the nukage.
       The jump off strip 20 (lowered by switch 615) started from the nukage's cell, its centre
       over the nukage; dropping needless goals now has the bot at switch 615 30 s earlier, from
       where the way on went through the nukage to that cell.
     - MAP24 (62.1 s before): the same after the red key, the jump to (-1060,1385) missed 128
       below. The user saw the bot leave the last teleporter and wade through the nukage pool
       instead of keeping to the ledge: the jump found as if line 332 had raised the pool starts
       from the pool's cell, its box standing on the strip beside it, so it worked as things
       were.
     - MAP28: stuck at (-2,-857) by lift 82, which line 402 had raised; GET RED KEY failed after
       three stucks, then GO TO EXIT. The jump found as if line 402 had raised the lift, a step
       onto its edge, started from the floor round it, 64 below, and the bot pushed against the
       lift instead of calling it.
     Fixed both ways (3.2.2): the jump's cells are those the player stands on by the floors of the
     search, and a jump from a cell more than a step below its takeoff is no jump yet (a ride off
     a lift coming back up, else a gap). Either alone fixes MAP28. Again all 22: all finish, MAP11
     in 64.9 s, MAP12 74.2 s (was 80.1), MAP24 59.4 s, MAP28 72.7 s, the rest within 0.1 s. That
     also covers the "missed the jump" loop: a route no longer starts with a jump whose start the
     player is below. Jotted: a run that never leaves the ground still counts as a jump when its
     centre passes over a floor more than a step below while its box stands on the takeoff
     (MAP28: from the lift's edge onto the lift, cell 432 to 429, both at floor 0). Harmless with
     the right cells (a walk does it too), but it is no jump.
   - MAP15: **finished in 48.6 s** with no changes, through the secret exit (lines 1666-1669, a
     W1 box to MAP31): the yellow key, switch 634 (the stairs), switch 1135 reached by a jump,
     walk-over line 1199, and a second jump on the way to the exit. At the end 4 of 8 exit lines
     were reachable, presumably the secret box's four, so the normal exit (lines 1686-1689) looked
     out of reach; not looked into, either exit is fine for now (follow-up 14).
   - MAP20: GO TO EXIT failed at once (line 557, which lowers the way to the exit, behind a step of
     264). The user played it through (the trace, 3.10, 82.9 s): line 271 opens door 187 to a
     teleporter pad inside walk-over lines 300-303, which lower block 30 from 399 to the walkway
     (176) as the pad teleports the player onto it; the block rides the player down, and line 557
     is a few steps away. On the way to line 271, the jump the user remembered: off the foot of a
     walkway stepping down to 160, over 240 units of blood, onto a ledge at 72. It needed long
     run-ups down steps with a smaller margin (3.2.2, the user's choice over strafe-running or
     skipping the map). Then the bot walked to it over the blood floor and died: floors that hurt
     now cost what they take (3.3). **Finished in 67.2 s**, by the user's way: switch 73 for door
     120, the teleporter, the jump (off at 16.7 a tic), line 271, the pad onto block 30, line
     557, lines 513 and 512, the teleporter to the exit. Seen, not fixed: after line 557 the bot
     dropped into the blood strip in front of sector 26 and waited there 10.4 s for it to come
     down (the user waited on the walkway); the wait is only possible from the blood side, so
     where to wait is for nav to choose. And the route to line 380 on MAP09 reads "about 63 health
     off floors that hurt" (no dry way, so taken anyway): to be checked whether that is real or
     an overestimate of a lift wait. (It was the lift: see the MAP29 fixes below.)
   - Regression with MAP15 and MAP20 (24 maps; the long run-ups and floors that hurt): all finish.
     Unchanged within 0.1 s: MAP01-05, 06, 08, 10, 11 (64.9), 12, 13, 14, 16, 17, 18, 19, 27, 31.
     Slower: MAP09 101.9 s (97.6; the missed hop out of door 33 in 3.4), MAP21 56.9 (56.1), MAP24
     60.2 (59.4), MAP26 50.7 (49.2), MAP28 73.9 (72.7). MAP15 48.4 s, MAP20 67.2 s. Both added
     to the script's default list.
   - MAP22: **finished in 42.7 s** with no changes: switch 535, switch 14 (twice), the blue key
     past a lift ride and two teleporters, switches 188, 269 and 289, then lift 25 ridden back up
     and the 16-unit hop onto the red key's ledge that stopped the first pass (a jump across a gap
     narrower than the player, 3.2.2), and the exit switch past two more teleporters and a lift.
     Seen: the routes to the blue key and to the exit were planned with about 38 and 26 health
     off floors that hurt, each under half the health then, so taken; together about 70 with no
     monsters about. Radiation suits (follow-up 15) and keeping count of health would help.
   - MAP25: GO TO EXIT failed at once, as in the first pass (the niche at line 523). Drops past a
     cell with no room to stand in (3.2.2) fixed it: **finished in 59.9 s**. The drop off the
     channel's end into the pit, switch 410 and lift 111, a teleporter, the blue key; the long way
     to walk-over line 622 goes back up by the pad's teleporter and down the drop again, then
     lift 111, door 528, lift 105, line 622, switch 645 and its lift to the exit.
   - Regression, 26 maps (MAP22 and MAP25 added to the script's default list): all finish, every
     time as in the run before drop links.
   - MAP25 again, the user: the drop looks awkward, planned through a solid wall and down only by
     sliding along it, where the geometry is a plain step off the ledge (the niche's floor runs on
     into the pad's). Drop links removed; cells too thin to stand in (3.2) instead: the bot walks
     off the channel's end and drops 344 at line 523, **finished in 54.3 s** (5.6 s faster), 28
     jumps again. On the way, two fixes from the regression maps: lifts left out (MAP12's
     perpetual lifts, MAP05's strip in front of a raised lift), and the crossings judged by the
     same floor (MAP22: on a strip round a crate that had sunk 8 below it, the bot was told of an
     80 step). MAP03, 05, 06, 11, 12 and 22 as before. MAP09 96.2 s (101.9): after the same jump
     that does not work, the new plan finds another jump and gets the blue key 6 s sooner. MAP14
     68.9 s (59.9): the way to switch 393 now walks along a raised strip and works the first time;
     before, a jump on it failed, and on the replan the bot crossed walk-over lines 1366 and 1383,
     whose doors happened to open a shorter way to the blue key. With a way already there, the
     brain does not look for shortcuts behind triggers (follow-up 16).
   - Regression, 26 maps, with cells too thin to stand in: all finish. As before but MAP09 96.2
     s, MAP14 68.9 s, MAP19 101.1 s, MAP22 42.8 s, MAP25 54.3 s, MAP27 79.4 s.
   - MAP29: **finished in 162.7 s** at the first try with jumps, through the normal exit (it
     failed in the first pass for want of the running jump onto the island). Line 10, a long
     walk with two teleporters to line 350, switch 395, a jump onto a ledge at 600 and switch
     508, then lift 116 (13 s) and switches 686, 696, 688, 758, 583, 655 and 666 among lifts;
     then the three pillar switches 975, 825 and 837, with six jumps between them, and the
     running jump from the ledge at 528 onto the island at 480 (2:27.8), its teleporter and the
     staircase to the exit hall. Seen: (1) dropping 476 off the ledge at 600 into sector 116, a
     blood channel about 100 across that switch 508 raises a unit a tic, the bot flew on out of
     it into the blood pit beside it (sector 0, level with the channel then), and the only way
     back was the long way round by both teleporters and the jump again: about 11 s; a long fall
     carries the speed of the run-in. (2) The route to the exit was planned with about 117
     health off floors that hurt, more than the player has; the steep search found no drier
     way. The bot lived (no monsters, the guess counts waits it did not make), but with
     monsters, or less health, it would not (follow-up 15). Added to the script's default list
     (cap 200 s).
   - MAP29's two issues, fixed. (1) Drops that the fall could carry off the floor the route
     lands on are left slowly (3.4): the bot lands in the channel and rides it up 24 s (no time
     saved, since the channel rises no faster; the detour had fitted into the wait). Slowing
     every drop over 48 was tried first and cost the regression maps 25 s; slowing only those
     with a further edge below the landing missed MAP29's, since the pit was level with the
     channel when judged (the user saw the bot fly into the pit again). (2) A lift lowered by
     its switch had its whole round trip put down as waiting in the cell it is called from;
     its wait at the bottom and the ride up are spent aboard (3.3): the route to the exit reads
     about 43 health. That was also MAP09's "about 63 health" to line 380, now 23 by a way 89
     units shorter. The ride up the blood channel itself (24 s, some 130 health) was planned
     as about 15; the route is right (the user: the other way, by the lifts in the south-west,
     is far longer), so it was let be. Regression, 27 maps: all finish, as before but MAP09
     96.7 s, MAP17 152.4 s, MAP26 51.1 s (its 216 drop beside a teleporter is now slowed),
     MAP29 162.6 s.
   - MAP04 finishes (35.4 s): of the maps that did not, only those needing monsters or barrels
     shot are left (MAP07, 23, 30, 32). The box in the corner
     (lines 408 and 409) could be crossed all along; the goal for crossing was 24 units past a
     line's middle, which was on a wall, and the way to it went through the 8-unit gap between
     the box and the wall. Now a spot past a walk-over line is one the player can stand on, as
     near as 4 units past it, and arriving there means having crossed (3.4, line goals). The
     stepping stones to the red key needed nothing new: the jump finder hops them (9 units off
     each edge), after the bot rides lift 38 back up. Then the user saw the bot open door 32 (a
     fast door, shut after 4 s), go back past the start for switch 244, and press 32 again on
     its way to the blue key: a door that closes again is now fixed last, like a lift, and a
     door further on opened only by switches needing a key counts as a locked door, its key
     first (3.5); the bot goes door 64, switch 244, door 32, blue key (10.4 s, was 12.6), and
     takes the yellow key before the exit's lift. Regression, 28 maps (MAP04 added): all
     finish; as before but MAP02 41.9 s (the red key a step earlier), MAP17 152.9 s (walk-over
     line 1200 instead of 1201, for the new spots), MAP19 101.7 s (the same route).
   - Waiting dry (follow-up 15.3, 3.4): the bot no longer idles on a floor that hurts in front of
     a crossing that opens by itself when a dry floor lies on the way before it. MAP20 waits 8.2 s
     on the walkway instead of 10.4 s in the blood for floor 26. The level's end now logs the
     health left, and the regression prints it. Regression, 28 maps, against the same build with
     the change off: the same in all but MAP20 (67.4 s, 95 health; was 67.2 s, 50) and MAP21
     (88 health, was 93: the same route, a tic earlier from the first seconds, from the build
     alone, as without the change; a hit of nukage falls differently). Tried and left out (3.3):
     counting such waits as less in the route's damage and time (MAP12, MAP27 and MAP29 went
     other ways; MAP29's south leg, whose tricky jump failed, the user).

   **Doors and lifts** (manual ones) came first, ahead of the follow-ups below (sections 3.2.1,
   3.4). The edge cases noted for them: doors move at different speeds and lifts can take long,
   so the bot waits for as long as the sector moves; a door may not open high enough, and how
   high depends on the neighbouring ceilings, which can move, so the open height is judged live
   and a door that falls short makes the route replan. Remote doors and switches come later.

   **M6 follow-ups**, each in its own commit and re-measured with the drive test (section 3.4):
   1. **Narrow gaps.** Done (3.2.1): a crossing narrower than 34 units is "too narrow" (32 proved
      too tight, as expected), and waypoints keep 24 units from obstacles where the portal allows.
   2. **Impassable lines** (`ML_BLOCKING`). Done: the clearance check treats them as walls, and
      portals are split per line (3.2.1), so one along several collinear lines no longer misses
      an impassable one among them.
   3. **Solid things.** Torches, lamps, barrels, columns, trees and the like block the player but
      are not part of the geometry. In the engine a solid thing is a box of its radius, of any
      height (no heights are checked), and the player does not slide along it as along a wall:
      it stops dead. Planned with the user in three parts:
      1. **Things that stay put go into the map.** Done (3.2, 3.2.1, 3.4): every solid thing
         that is not a monster is a block, its square cut out of the cells like a pillar, the
         cells under it judged live (a barrel blown up opens the way); steering goes round
         them. Doom II MAP03 finishes; MAP17 gets all its keys; MAP19 finished once its key bars
         could be opened together; MAP23 needs more (see the playtests above).
      2. **Shooting barrels**: a wall of things that can be destroyed. Barrels block like
         torches, but the brain knows the wall can go. Designed with the user (the first combat
         code); the user's points, with what the engine says:
         - **Avoid it unless it pays.** A crossing into a barrel's cell, and a gap or pinch a
           barrel narrows (MAP23's exit: the barrel stands mid-way, not in the way's cell), is
           no longer unfixable: it costs time like a door, the aiming and shooting, the wait for
           the chain, a reluctance penalty (about 10 s, tunable) and the predicted damage turned
           into time. So a 30 s detour loses to blowing the barrels, a 5 s one wins.
         - **The blast** (`A_Explode`, `P_RadiusAttack`): a barrel (20 health, radius 10)
           explodes 15 tics after it dies, damaging every shootable thing it can see whose box is
           within 128: 128 less the larger of the x and y distances, less the thing's radius.
           The player (radius 16) is hurt within 144; a barrel takes 20 or more within 118, so
           it dies too and goes off 15 tics later: the chain, and its timing, follow from that.
           Armour takes a third (green) or half (blue). Karp may not call `P_CheckSight` (2.4),
           so it needs a sight check of its own on its map data.
         - **Mind the distance; the chain.** Shoot from where the predicted damage is least: out
           of the chain's sight (round a corner, through a doorway, as the user did on MAP23),
           else far enough. Keep away while the chain runs, without spending long on it: chains
           usually run away from the player, and it outruns them (16.7 units a tic against one
           barrel every 15 tics).
         - **If the way needs it, do it**, even with barrels close: accept the damage while
           health stays above a margin; else it is not fixable yet. Later: fetch health first
           when low.
         - **Weapon**: the pistol or the chaingun (the first shot of a burst is accurate), the
           shotgun up close; never the fist or the chainsaw.
         - Done as a nav action at the crossing, like a door: walk to the firing spot (a clear
           shot, the least predicted damage), aim, fire until the barrel is gone, wait or keep
           away while the chain runs, replan.
         - **For later, with monsters:** shoot a barrel when monsters are near it (and not in
           the line of fire) for its blast; keep a bit away from barrels while monsters are
           about; monsters can set barrels off too.
         - First test before MAP23 can be finished: a click into the shotgun closet north of the
           start, behind a fence of barrels with 12-unit gaps, to be shot from 64-96 units away
           with the whole hall chaining.
         MAP23's start hall was thought to need a hardcoded route or a soulsphere (the user's
         first note); played through, it needs one barrel shot, from a spot out of sight.
         **Done** (7.9, with combat), simpler than above: no damage is accepted, only safe spots
         (every barrel of the chain 160 off or out of sight), and any barrel of the chain may be
         the one shot (the user: MAP23's are placed so that shooting the one in the way hurts).
         The crossing costs what any fixable one does.
      3. **Monsters** are never built into the map: they move. When one is in the way and is not
         to be killed, the steering that goes round blocks goes round it too, with some random
         strafing against the randomness of how monsters move (the user's note), then waiting
         for it to move, then a replan round it. Built with combat, since `-nomonsters` leaves
         nothing to test it on.
   4. **Downhill and drops.** Going down stairs the player keeps gaining speed: each step down
      leaves it briefly airborne, with no friction and no control, so it overshoots the target,
      and next to a pit that can mean falling in. Slow down earlier for crossings that drop
      (like a corner), and brake harder where it matters. Partly done (3.4): near an edge, the
      waypoints where the route turns or steps down are taken carefully. Not yet: braking that
      knows it cannot brake while airborne, on a long stairway down.
   5. **Narrow paths.** Some maps need narrow walkways and bridges, e.g. Doom II MAP24's long
      ledges only 4-8 units wide over the nukage. Entering a narrow portal or cell, slow down
      enough to stay on it. Doom II MAP03's raised strip to the teleporter is exactly the
      player's width: once the bot drifted a unit off it (and still stood on it), once it fell
      off and had to go round. Partly done (3.4): careful corners near edges, braked for early and
      taken drift first (MAP24's 8-unit ledges now hold), and wall avoidance no longer pushes the
      player off a ledge it hangs over (likely MAP03's fall too).
   6. **Stuck recovery.** Before replanning when stuck, block the crossing ahead for a while, so
      the new route really differs. If the player stays stuck too long, try semi-random moves in
      different directions, strafing included, to work free (done: a step aside or back before
      each replan, 3.4). Also loops that are not stuck:
      dropped back into an earlier route cell, the player follows the same route again
      ("back in route cell" in the log), so a fall that repeats repeats forever (MAP16 before
      the ledge fix in 3.3). Count them, and plan round the place after a few.
   7. **Running jumps.** Some maps can only be finished by running off a ledge at full speed and
      clearing a gap to a floor on the other side (at least one Doom II map; which one will turn up
      in playtesting). The graph then needs "jump" links between cells that share no border,
      where the gap, the drop and the run-up allow it: the player must reach top speed before the
      edge (16.7 units/tic running, about 21 when strafe-running), falls while it flies, and can
      land only on a floor at most 24 units above where it is by then. Gaps narrower than the
      player need no jump at all: its floor is the highest one under its 32x32 box, so it walks
      across. Following a jump link means a straight, full-speed run-up and no braking. Doom II
      MAP02's red key needs one.
      **Gap links** are the simpler half: two cells whose edges face each other across a gap
      narrower than the player (say up to 28 units, leaving margin), overlapping along the edge,
      with nothing in between that stops the player and a lower floor there. Judged live like a
      portal (far floor within 24, headroom; a lift that is down rides up first), crossed
      straight over the middle of the overlap without cutting corners. Doom II MAP04's red key
      needs them: stepping stones with 24-unit gaps, one overlapping the next by only 8 units.
      So does MAP22: from a raised lift to a ledge at the same height, 16 units away. And
      MAP25: off the start platform, across a 16-unit niche, dropping 344 onto a teleporter pad.
      And MAP23: from the raised triangle (sector 46, a lift at 128) into the east strip (sector
      35, 128) at its corner, over a sliver of hall floor; the line between them is 16 units long
      beside a wall, so the player's centre passes over the sliver while its box stays on the
      128 floors (the user: the only way into the east part).
      By the user's choice, gaps and jumps were to come **last**, after the other follow-ups.
      But twelve of the first twenty-two Doom II maps need them (MAP02, MAP04, MAP06, MAP08,
      MAP09, MAP11, MAP13, MAP14, MAP15, MAP20, MAP21, MAP22; MAP14's over several gaps in a
      row), and so do MAP25 (a gap) and MAP29 (a running jump onto an island, about 180 units
      from a ledge 48 higher), so they will probably have to come sooner. Jumps would also save
      time where falling in is not needed: Doom II MAP17's ditch at switch 491 costs a 15 s ride
      back up (optional, the user's note; see the MAP17 playtest).
      **Done as one model** (3.2.2, 3.3, 3.4): gap links and running jumps are both straight runs
      checked by the engine's rules, found at level load and judged live. MAP02 and MAP21 finish
      (MAP24 takes a jump too). MAP06, MAP08, MAP09, MAP11, MAP13 and MAP14 finish too; jumps that
      only appear once a sector has moved are searched for again when it stops, and at level load
      as if it had moved (3.2.2). MAP15, MAP20, MAP22 and MAP25 finish too (MAP20 with long
      run-ups down steps, MAP25 walking over a cell too thin to stand in, 3.2), and so does
      MAP29 (its running jump onto the island), and MAP04 (its stepping stones, once the bot
      could get onto the box that lowers their lift; see the playtests).
   8. **Teleporters.** Done (3.2.1, 3.3, 3.4): crossing a teleport line from its front side leads
      to the destination, judged live; the pathfinder's heuristic allows for the shortcut, and nav
      runs across the line and carries on from the destination, knowing the 18-tic freeze. Not
      yet: a route that only passes near a teleport line can still clip it by accident.
   9. **Walk-over lifts and timing.** A lift lowered by crossing a line (Doom II MAP03 has fast
      ones, special 120) goes down, waits 3 seconds and comes back up, so the bot must head for it
      right after crossing: finish the lower-the-lift goal as soon as the lift starts moving, and
      treat a lift on its way down, or waiting at the bottom, as a crossing to wait at (like a door
      that is already opening). Missing the window makes it cross the line again (3 times at most).
      Done (3.2.1, 3.5): a lift on its way down, or a perpetual one, is waited for, and a trigger
      goal ends as soon as the way it was pushed for opens or starts opening, so the bot heads
      for the lift right away. Other floors on their way down (`T_MoveFloor`, not a lift) were
      not judged as crossings to wait at, but when no way is left while anything still moves,
      the brain waits and plans again (3.5), so the bot no longer gives up on a step that is
      shrinking (Doom II MAP13). Now they are (3.2.1, floors that come down): Doom II MAP02's
      bars lowered by switches had the bot standing 2 s at each switch.
   10. **Boss-death triggers** (needs monsters and combat, so a later stage). Some levels move
       sectors when the last monster of a kind dies, not from any line (`A_BossDeath` and
       `A_KeenDie` in `p_enemy.c`):
       - Doom II MAP07: the last Mancubus (`MT_FATSO`) lowers the sectors tagged 666 to the
         lowest neighbouring floor; the last Arachnotron (`MT_BABY`) raises those tagged 667
         (`raiseToTexture`). crispy applies the same rule to some Master Levels maps
         (`P_CheckMapTag666`).
       - Doom II MAP32: when the last Commander Keen dies, the door tagged 666 opens.
       - Doom: E1M8 (the last Baron of Hell lowers tag 666), E4M6 (the last Cyberdemon
         blaze-opens door 666), E4M8 (the last Spider Mastermind lowers tag 666); E2M8 and E3M8
         end the level when the boss dies. Doom II MAP30 ends when the Icon of Sin's brain dies.
       The brain would need a goal like KILL ALL <kind>, pushed when a route is blocked by a
       sector only such a death moves. Without monsters those levels cannot be finished.
   11. **Never stuck for good** (the user's rule). The bot never decides it is stuck for good:
       it keeps looking for a way, and when there is none it idles (later: fetches weapons and
       ammo meanwhile) and tries again. A map can look blocked and still open later through
       something out of the bot's hands: a monster in a distant room crossing a walk-over line,
       a very long moving floor, a lift a queue of monsters keeps turning back (3.4 already never
       gives up on a ride). Limits against thrashing stay, but they pause and retry instead of
       ending things. What still gives up for good today, all in the brain:
       - a goal whose candidates all fail is failed for the rest of the level, never pushed
         again; a failed GO TO EXIT is not added again, and the bot stands idle until a click
         (Doom II MAP19: GET BLUE KEY failed at the start, and the blue key was never tried
         again after the red key's switches, though it lies 570 units from the red one);
       - a candidate that did not work out (nav failed, stuck, presses that moved nothing) is
         never chosen again for that goal;
       - a line is worked at most 3 times a level;
       - waiting while sectors move ends after 15 seconds with a failure.
       Done (by time only, not yet when the world changes): a failed goal may go on the stack
       again after 30 s, twice that each time it fails again, up to 4 minutes; a candidate that
       did not work out is tried again after 30 s; a line's uses count for 30 s after the last
       one; GO TO EXIT never fails, and with no way it waits and plans again every 5 s (logged
       once). The console lists the failures with when each comes back. Doom II MAP02 with
       monsters: stuck by a barrel, the blue key was given up for good, then the exit, and the
       bot stood idle. Still to do: retry sooner when the world changes (a sector moved, a door
       opened, the player is somewhere new), and fetch weapons and ammo while waiting.
   12. **Lasting fixes first, passing ones last.** The brain works the first blocked crossing on
       a route, and only then sees the next one. When that first fix does not last (a lift goes
       back up after 3 s, a door closes after 4) and a later crossing needs a long way round
       first, the first fix is wasted. Doom II MAP27: the route to the red key is blocked first by
       an 8-unit gap beside the raised lift 185 (tag 18), then by a 192-unit step whose switch
       (line 727) is behind the blue door, with the blue key behind the yellow one. The bot spent
       4.6 s going to the walk-over lines round the skull rock, lowered the lift, then turned
       away for the yellow key (switch 90), and the lift was long back up when it next came by.
       It lowered the lift again at 13 s, for the blue key, and that time went on through. The
       key-first rule (3.5) already covers a locked door further along the route. The same is
       wanted for any later blocked crossing: look at the whole route, and work a fix that does
       not last only when nothing after it needs work first. Seen in a one-by-one run. Agreed
       with the user, but for later: not worth risking a regression now.
   13. **Doors that close before the player gets there.** A door that is open now counts as
       open wherever the player is, but a normal door (DR) closes about 4 s after it opens, and
       from a side it cannot be opened from (a one-way door) the way is then shut. Doom II MAP27:
       going north for the blue key, the bot opened the yellow door at line 626 (sector 27; its
       north face, line 751, has no special) at 31.7 s. At 35.2 s it planned the way back south
       through it, to switch 610, and arrived at 38.1 s with the door closing (46 units of
       headroom), found no way and gave the switch up. The brain then found another way, so the
       map still finished, but the switch stays given up for the level (follow-up 11). **By the
       user's choice, closing times are not predicted:** if the door shuts first, so be it, the
       bot plans again as a human would. A door can also stay open longer than its timer says:
       a closing door goes back up when it meets a monster, so a prediction would give up on
       doors too early once monsters are in. What is left to do is only that a way shut like
       this is not given up on for good (follow-up 11). Partly done (3.5): when nav's way shuts
       on the way and a blocked route is still there, the goal is planned again, which pushes
       the switch (Doom II MAP02's fast door, its only blue key given up before). A one-way
       door like MAP27's has no switch to push from behind, so that case still falls to
       follow-up 11.
   14. **Which exit.** GO TO EXIT takes every exit line or switch as a candidate, normal or
       secret, and goes for the cheapest it can reach (Doom II MAP15 finished through the secret
       exit to MAP31, the normal one looking out of reach). Either is fine for now (the user).
       Later, perhaps a command line switch: prefer the secret exit, prefer the normal one, or
       let the bot choose (as now).
   15. **Floors that hurt, next steps** (the user's list, after the stand-in cost of 3.3; the
       user had not meant to do the nukage logic yet, but keeps it):
       1. A jump over a floor that hurts can still hurt (an engine quirk): marginal, since jumps
          are short, but when one hit from that floor (5, 10 or 20) could kill the player, such
          a jump should cost so much that it is taken only as a last resort.
       2. A radiation suit can leak (another engine quirk, far rarer): no code for it.
       3. Setting off right after a press (3.5) sends the bot to the lift or floor it moved, to
          wait there; where that is on a floor that hurts, it is better to wait by the switch, or
          anywhere dry, until the wait is nearly over. Seen in MAP11's starting pit, and at the
          slowly sinking floor by the blood lake on MAP20 (10 s in the blood for sector 26). The
          bot should not idle on a floor that hurts. Done for the way ahead (3.4, waiting dry):
          the user's point, that sometimes the only way out is a run through the nukage at once
          to catch a lift, is kept by judging it every tic. MAP11's pit no longer waits (its lift
          is fast, down in 0.3 s; the whole pit is nukage anyway). Going back to a dry spot from
          a floor that hurts was measured and left out: over the regression set the bot stands
          still on such a floor 6 times, for 0.3-1.5 s, at most a hit each, and the nearest dry
          floor is up a ledge it dropped from (MAP09's second visit to the pit) or further than
          the wait pays back (MAP09's start: the platform some 190 units off, the lift down 0.7 s
          after the switch). Still to do: the brain's waits for moving sectors, and the route's
          damage counting waits nav spends dry (3.3).
       4. Radiation suits as something to fetch when the way crosses a floor that hurts: MAP24's
          bot drops into the big nukage pit and runs across it to the teleporter, past a suit
          nearby that would save health. Suits often lie on the floor that hurts themselves, so
          not all damage can be avoided.
   16. **Shortcuts behind triggers.** The brain looks for a trigger only when a goal has no way;
       with a long way already open, it never asks whether a nearby walk-over line or switch
       would open a shorter one. Doom II MAP14: after switch 393 the blue key is 2077 units off,
       by two lifts; crossing lines 1366 and 1383 opens doors to a way of 1452 (found only by
       luck, on a replan after a failed jump: 9 s).
   17. **Salt** (the user, jotted). The bot is deterministic: the same build on the same map
       plays the same game to the tic (Doom's random numbers start over with each level, and
       the bot's choices follow from the game). Good for demos and for comparing builds, but a
       viewer may take it for a demo played back rather than a level solved live. A bot
       parameter (say `-karpsalt [seed]`), off by default, adds salt: small variations in
       strafe timing, the step aside when stuck, steering and aim within their tolerances,
       reaction times. Drawn from the bot's own generator, never `P_Random` (2.4), seeded from
       the value given or else the clock, and logged, so a run can be repeated. The first
       different command changes how every monster moves, so runs diverge from there. Demos
       still record the commands and play back exactly. Also useful for testing with monsters:
       several seeds a map give rates (finished, died, health, time) instead of one run (7.6).
       Done (`k_salt.c`): `-karpsalt [seed]`, the seed given or else from the clock, logged
       ("-karpsalt N repeats this run"). With it: a pause of up to half a second before setting
       off on each level (logged), the strafing's timing in fights, the order of the ways tried
       when stepping aside, and the aim wandering across a monster, up to 0.4 of its radius
       either side, a new point every 8 tics (it fires within 0.8). Without it nothing changes.
       MAP01 with monsters: unsalted 28.3 s, 95 health, as before; seed 1 31.8 s, 100 health,
       twice; seed 2 26.6 s, 89 health. The regression script passes it with `-Salt N`.
8. **M7 Priorities tab** - the goal stack shown in the console is done (3.5, 3.7); still to come:
   history, cancel, polish.

## 5. Verification

- Build: VS Code task **build crispy-doom** (Release x64, output in `build/src/Release/`).
- Run (Doom II):
  `build\src\Release\crispy-doom.exe -iwad $env:DOOM_IWAD -warp 01 -nomonsters -autoplay -karpconsole`
  (Doom 1: `-warp 1 1`).
- Map regressions: `karp\tools\regress.ps1 -Iwad <DOOM2.WAD>` (or set `DOOM2_IWAD`) runs MAP01,
  02, 03, 04, 05, 06, 08, 09, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
  27, 28, 29, 31 (all finish, in about 165 s) in parallel, with
  `-quitonexit -nosound` added, and prints per map the finish time and health left, keys and
  first failure; the
  logs land in `build\karp-regress\logs`. Each instance runs from its own folder holding a copy
  of the exe, its DLLs and cfgs: crispy keeps `karp.log`, `karp.cfg` and `crispy-doom.cfg` in the
  exe's folder, which instances sharing it would overwrite. Seven maps take 77 s instead of over
  five minutes, with the same results to the tenth of a second as one at a time. `-Maps '24'
  -Seconds 150` runs other maps. A build that only computes differently (the same decisions)
  can still shift a map by a tic, a tenth of a second or a hit of nukage (MAP14, MAP21).
- Regression (no Karp params): no console window, mouse grabbed as usual, closing the window
  behaves as before.
- `-autoplay` alone: no console window; log lines in stdout and `karp.log`.
- `-karpconsole` alone: map view works, a click draws a path, the human keeps full control.
- Fullscreen with `-karpconsole`: Alt+Tab reaches the console, Alt+Enter toggles windowed mode, and
  the console can be dragged to a second display.
- Config: copy `crispy-doom.cfg` before an `-autoplay -karpconsole` session in which no settings
  are changed, then diff it after quitting. Expect no difference.
- Console placement:
  - drag the console to monitor 2, resize it, quit, relaunch: it reopens on monitor 2 at the same
    position and size;
  - maximize it on monitor 2, quit, relaunch: it reopens maximized on monitor 2, and un-maximizing
    restores the previous size;
  - move it, then kill the process (Task Manager) a few seconds later: the new placement survives;
  - edit `karp.cfg` to an off-screen position (or disconnect monitor 2): it falls back to the
    default placement with a log line.
- Map checks: walls match the in-game automap (Tab, with IDDT). The Map tab and log show 0
  degenerate polygons and ~0 centroid mismatches on E1M1, MAP01, and a PWAD built with ZDBSP
  extended nodes.
- Behaviour checks:
  - click across an open room: the bot runs there and stops within ~16 units without overshooting;
  - click up a staircase: the path climbs the steps;
  - click on a ledge higher than 24 units: the path goes around, or "no path" if it is unreachable;
  - drop off a ledge, then click back above it: the path avoids the unclimbable step;
  - click in the void: rejected with a log line;
  - click a new target while moving: immediate replan;
  - pause (Pause key) and open the menu (Esc): the bot stops, then resumes cleanly;
  - every decision above shows up in the rolling log and in `karp.log`.
- Input-only check (proves the bot acts purely through commands): record a GOTO run with
  `-record test -longtics`, then play it back **without** `-autoplay` (`-playdemo test`). Playback
  must follow the same route and end at the same spot. A demo contains only ticcmds, so this is
  the same guarantee a netgame needs.

## 6. Out of scope (later stages)

Monsters and combat (the next stage, section 7); remote doors and lifts, switches, walk-over triggers and collecting keys
(manual doors and lifts work, section 3.2.1; the rest builds on the same live crossings); item
priorities (medkits, ammo);
path smoothing with player radius (beyond the M6 follow-ups); damaging-floor costs; lifting the
netgame guard; Heretic/Hexen.

### 6.1 Ideas for a late stage

- **Navigation checkpoints (TODO).** Spend time at map load precomputing "checkpoints": points
  that help the bot find its way through complex maps. Routes between them are tested and
  confirmed in advance (how is open; for example by simulating the movement, or by remembering
  legs that worked in play). When the bot plans a route, it checks for checkpoints that could
  guide it and **tries** to go through them, but they are never obligatory. The aim is not to save
  processing power (there is plenty) but better routes: from here to there it can be better to
  pass four confirmed checkpoints than to take a shorter route through a complex maze, along
  narrow ledges or past awkward obstacles.

## 7. Combat (the next stage)

> Status: C0, C1, C2 (but monsters in the way), C4 and barrels done (7.9): Doom II MAP01 and
> MAP02 finish with monsters, MAP23 without. Monsters are back (no `-nomonsters`), tested at
> `-skill 3`. Next: C3.

Four Doom II maps do not finish with `-nomonsters`: MAP07 and MAP32 open their way only when
monsters die (follow-up 10), MAP30 ends when the boss brain dies, and MAP23 needs a barrel shot
(follow-up 3.2; done with the barrels, 7.3 point 9). And once monsters are in, every map needs fighting. Combat is more than shooting
on sight: the bot has to manage ammo and weapons, choose what to fight and what to leave, and stay
alive. None of it can be computed exactly at runtime, and it need not be: heuristics, survivable
rather than perfect (the user). Perfect missile avoidance while dancing on a narrow ledge is not
the aim. The design below is the user's, with the engine facts that shape it.

Two new parts of the brain, on top of the goal stack (3.5) and nav (3.4):
- the **condition** (7.1): how the player is doing (ammo, health, armour), which steers how bold
  the bot is and which detours it takes;
- **combat** (7.2-7.4): what the bot sees, what it fights and with what, and how it moves in a
  fight.

Files: `k_sight.c` (sight checks, 7.2), `k_combat.c` (perception, targets, weapons, battle mode)
and `k_condition.c`, with plain C headers for the console like the others. Their decisions go to
the log under `COMBAT` (3.8), the condition's changes and the pickups under `BRAIN`. Items are
`k_items.c` (7.5).

### 7.1 The condition

Three needs, each judged on its own, each with an urgency:
- **ammo**: OK or LOW, for the weapons the player holds;
- **health**: OK, LOW or CRITICAL;
- **armour**: OK or LOW (none, or worn down).

The **condition** is the worst of them, in the user's order from the lowest priority to the top:

| Condition | When | What the bot does |
|---|---|---|
| COMFY | every need OK | runs, fights, solves the puzzles, goes to the exit; takes pickups on the way (7.5) |
| LOW AMMO | ammo LOW | carries on, but detours for ammo and weapons; thinks more about switching weapons, and melee where it works |
| LOW HEALTH | health LOW | as LOW AMMO, and detours for health and armour |
| CRITICAL | health CRITICAL | survival: health is the top goal, fights are escaped |

Armour LOW alone does not change the condition: it makes armour worth a detour once health is low,
and a pickup on the way always. A single ladder would hide needs: low on health and on ammo at
once, LOW HEALTH would walk past the shells it badly needs, so the needs stay separate and each is
weighed where it matters. The console shows every need side by side next to the condition (the
user), e.g. `COMFY - ammo OK, health OK, armour LOW`, and the log says when one changes.

- **Hysteresis**: a need goes LOW below one threshold and back to OK only above a higher one
  (say below 30 health, above 45), so a stimpack does not flip it back and forth.
- **CRITICAL with no health to get** (none left, or none reachable) must not mean running about
  for good, against the never-give-up rule (follow-up 11): careful play instead, fighting from
  cover, starting no new fights, carrying on with the goals. For now fights go on as usual then:
  running to nowhere is no safer, and cover comes with C3.
- **Invulnerability**: while it lasts nothing hurts the player (`P_DamageMobj` ignores damage
  under 1000, floors that hurt included), so the health need waits until it runs out.
- **The health budget**: the cost of floors that hurt (3.3) is a stand-in until the bot knows its
  health, armour and suits. The condition gives that budget: how much health the route can spend.

Until C4 the needs were only worked out and shown (the user); since C4 they steer the pickups
and detours (7.5) and fleeing (7.4).

### 7.2 What the bot sees

- **Monsters**: the bot knows every one, as most players know where the monsters stand on the
  classic maps (the user): no exploring to uncover them. Each tic, a list from the thinkers (reading
  mobjs is allowed, 2.4): type, position, velocity, health, awake or asleep (it has a target), what
  it is doing (walking, winding up an attack, in pain, dead), and whether the player can see it.
  The bot plans with all of them, but aims and fires only at the ones it can see.
- **Projectiles** (`MF_MISSILE`): position, velocity, who fired them, the damage they do.
- **Sight checks of our own**: `P_CheckSight` bumps `validcount`, so Karp may not call it (2.4).
  Done as a copy of it: the REJECT table first, then the trace through the BSP, in the engine's
  fixed-point maths, reading the level read-only and marking lines with marks of its own. Barrels
  need the same (follow-up 3.2).
- **Seeing is not hitting**: a monster is a target only if the player's shots would find it -
  from the gun's height (8 above the player's middle, not the eyes), within the autoaim's reach up
  and down (`P_AimLineAttack`: a slope of 100/160), through the openings on the way. Seen only by
  the eyes, a row of a monster's pixels over a ledge, below a window or through a gap in a floor
  drew shot after shot into the wall (the user, Doom II MAP02).
- **Console**: monsters on the map (awake, asleep, seen), projectiles, the current target and the
  line of fire.

### 7.3 Fighting

The user's points, with what the engine says:

1. **Ammo supply.** Counted per type. The bot keeps a shot or two for gun switches still to work,
   but only for those the fist cannot reach: the fist sets them off too (`P_LineAttack` at
   `MELEERANGE`, 3.4), so only gun switches high up or across a pit need bullets or shells. The
   brain counts them from the lines still ahead.
2. **Weapons.** A table per weapon: damage, hitscan or projectile, splash, the range it is good
   at, ammo per shot.
   - A switch costs about 0.9 s (`A_Lower` and `A_Raise` move the weapon 96 units at 6 a tic, 16
     tics down and 16 up), so weapons are chosen with hysteresis, or fights are spent switching.
   - The pistol's and the chaingun's first shot after the trigger was let go is dead accurate
     (`P_GunShot` with `!player->refire`): single taps far off, bursts up close.
   - Vertical aim is automatic (vanilla autoaim, `P_AimLineAttack`): only the angle matters.
   - Melee (the chainsaw, the berserk fist) against weak monsters when ammo runs low.
   - **No rockets at anything closer than about 160 units**, monsters and walls alike (the blast
     reaches 128 from where it hits), nor near barrels by the player. The exception: while
     invulnerable, rockets everywhere (the user), as long as enough of it is left for the rocket
     to land.
3. **Fight or avoid.** A Cyberdemon with only the pistol in hand is not fought: avoiding means not
   starting the fight, keeping moving, getting out of its sight. **Far monsters are ignored** (the
   user): chasing a far hitscanner wastes time and ammo. If a far one keeps hitting the bot, the
   bot gets out of its sight rather than going after it. Firing wakes monsters wherever the sound
   reaches (`P_NoiseAlert` in `P_FireWeapon`, the fist too); that matters for sneaking past, later.
   **A fight that looks hard to win** is left, or not started, even with health still OK (jotted,
   C5): the health it would take - each attacker's damage rate times how long the bot needs to
   kill them all with the ammo it has - against the health left, with a margin; or ammo that
   cannot kill them at all. Built on the same per-kind costs as the danger around items (7.5).
   Done for one monster at a time, by the ammo and how long it takes (7.8, "Ammo kept for tough
   monsters, and fights it cannot win"); not yet for a crowd, nor by the health it would take.
4. **Target priority.** Hitscanners first: the zombieman, shotgunner, chaingunner and Spider
   Mastermind, whose bullets cannot be dodged. Then arch-viles (they raise the dead, and their
   flame), pain elementals (they spawn lost souls; ahead of their souls, 7.8 "Pain elementals
   first"), then by threat: the damage a monster can do, how close it is, how soon it would die.
   A monster within melee reach goes before that.
5. **Dodging, projectiles only.** A hitscan hit is decided the moment the monster fires. Against
   hitscanners: kill them first, keep the distance (their spread is an angle, so fewer hits far
   off), break line of sight (6). Projectiles (imps, cacodemons, barons and knights, mancubi,
   arachnotrons, revenants, the Cyberdemon) can be seen coming: for each one heading at the
   player, its closest approach and how soon; if it would hit soon, step to the free side. Never
   off a ledge or into a floor that hurts (`K_Graph_Clearance`, `K_Graph_DropDistance`): on a
   narrow ledge, take the hit. A revenant's homing missile: break sight, or step aside late.
   Done, each way judged against all of them at once (7.8, "Missile avoidance").
6. **Breaking line of sight**, against hitscanners and arch-viles; arachnotrons' streams and
   revenants' missiles in the open too (the user, 7.8 "Line of sight").
   - A zombieman winds up for 10 tics before it fires, so only cover right beside the player
     works then; between fights, keep cover near.
   - The arch-vile's flame does nothing if it loses sight of the player before it lands, 66 tics
     after the attack starts (`A_VileAttack` checks sight).
   - Cover spots: nearby floor out of the threat's sight, sampled and sight-checked a few times a
     second. Peek, shoot, step back.
7. **Never stand still** in the sight of awake monsters, the more so when there are more than the
   bot can manage: running about semi-randomly is a good way to survive in Doom (the user).
8. **A bullet or two for gun switches**: point 1.
9. **Barrels** (the user, on Doom II MAP02, whose barrels are placed to teach how they behave:
   not "always shoot", but judged as items are). Engine facts: 20 health; dead, one blows up 12
   to 15 tics later, hurting what can see it for 128 less the distance (the larger of the x and
   y distances, less the victim's radius), never a Cyberdemon or Spider Mastermind; a dead
   barrel is a quarter of its height; barrels under 118 apart set each other off; a blast is
   credited to whoever set the barrel off, so survivors turn on that one (infighting for free
   when a monster does it). Four parts:
   - **A hazard**, always: no shot that could graze a barrel whose chain would reach the player
     (within 160 and in sight), counting the weapon's spread and barrels behind the target; no
     fist or chainsaw near one; in battle, spots near barrels score less, near ones about to go
     off far less; out of a fight, a blast about to go off that could reach the player holds the
     route while it steps away.
   - **A weapon**: a barrel whose blast is worth 1.5 times a shot at the target (each monster
     hurt by its kind's cost and the share of its health taken, a walking one as if it walked
     away during the fuse, times the odds a shot pops it); another only at 1.5 times the worth;
     none with a monster in the line of fire (the shot, and the autoaim, find it first); in a
     fight only with a weapon that pops it at one go (the user: with the pistol, the shots go to
     the shotgun guy and things change before it goes off). Only the barrel shot counts, not
     the chain (the user: too much).
   - **A trap**: one within blast reach of the route ahead that a live monster could see (MAP02:
     the shotgun guys nearly always set one off as the player passes) is popped first, but only
     when cheap: nothing else to shoot, ammo not LOW, a hitscan weapon in hand.
   - **In the way** (follow-up 3.2): SHOOT BARREL, a fix like a switch: from a safe spot round
     any barrel of its chain, shot until it goes off; the way is taken only once the chain is
     over (a blast pushes a barrel off its square before it goes off itself).

### 7.4 Battle mode

Who controls the player in a fight (the user's model):
- **On the way**, nav follows the route as now. Combat may aim and fire at a monster in sight, but
  only where nav does not need the facing: never during running jumps, presses (use, gun
  switches) or careful legs along a ledge. The facing also changes the top speed: 16.7 units a
  tic forward, 13.3 strafing alone, about 21 both at once. Nav's speed model must use the real top
  speed for the current facing, or jump run-ups, waits on a dry floor and lift timing go wrong.
- **Battle mode**: when awake monsters close enough to matter can see the bot, or monsters stand
  in the way, the bot switches to battle mode. It leaves the route and clears the area: combat
  controls movement and facing, target by target, strafing, dodging, using cover. A leash keeps
  it from wandering far after monsters. Once the area is clear (or what is left is far, asleep,
  or to be avoided), the bot goes back to its goals: the brain plans the top goal again from where
  the player stands, since the chase may have taken it well off the route (the user).
- **Strafe movement** (the user): circling a target, side to side, backing off, all while facing
  it. The controller already moves the player in any direction whatever the facing (3.4: the
  thrust is split into forward and side), so these are new movement patterns on top of it, not a
  new controller: battle mode hands it a velocity and a facing.
- **Monsters in the way** when not fighting: follow-up 3.3 (steer round them with some random
  strafing, wait for them to move, plan round them).
- **Fleeing** (CRITICAL): a goal pushed for health, or for a spot out of sight. Done for health:
  while health is CRITICAL and the goal on top is health, combat starts no fight and breaks off
  the one going on at once; the player runs for it, shooting on the way at what it sees. At
  CRITICAL, health is looked for during fights too. The player outruns every walking monster;
  hitscanners shoot it in the back, so out of their sight comes with C3. With no health to go
  for, fights go on as usual. A dash is the same for a weapon not held, or the ammo running out,
  within 400 units (7.9).

### 7.5 Goals combat adds

- **Pickups on the way**, in every condition: items within a small detour that are useful now.
  Weapons and backpacks always, ammo when not full, armour when better than what is worn, health
  only when not wasted (no medikit at 95). Cheap, natural, and the LOW conditions come less often.
- **Detours** for the needs (the temporary goals in front of the chain, 3.5): GET <item>, its
  candidates every item of the kind in the level, scored by route and by danger (a guarded
  medikit loses to a lonely one further away). Danger counts the monsters at the item only, not
  those on the way there (the user: they are met and fought anyway, and move about); added later
  if runs show the bot walking into big fights on its way to an item that looked safe.
- **KILL ALL <kind>** (follow-up 10): Doom II MAP07 and MAP32, Doom's E1M8, E4M6, E4M8. Done as
  KILL EVERY <kind> (7.8, "Boss levels"), but for MAP32's Keens.
- **Barrels** that block the way are removed by shooting them (follow-up 3.2), with the same
  sight, aiming and firing. MAP23 needs nothing of its own (the user).

### 7.6 Testing

- **`-skill 3`** (Hurt Me Plenty, the game's default), the neutral level (the user): `-skill 1`
  halves the damage and doubles ammo pickups, `-skill 5` doubles them too and brings fast,
  respawning monsters; skills 1-2 place the easy set of monsters, 3 the medium, 4-5 the hard.
- **On death, stop**, and log the cause: what hit the player, from where, the health over the last
  seconds. Later, once the bot plays fairly well, it restarts a few times by itself and the logs
  are compared for improvements (the user).
- **Runs with monsters cannot be compared exactly across builds**: a tic's difference changes how
  every monster moves (they draw from the same random numbers as everything else). Compare rates
  over several runs instead: finished, died, health, time.
- **The `-nomonsters` regression stays**, and guards: with nothing to fight, combat code must leave
  it identical, until pickups on the way (C4) change routes on purpose.

### 7.7 Order

1. **C0 What the bot sees**: monsters, projectiles, the sight check, the console overlay. No change
   in behaviour. Done.
2. **C1 Shooting on the way**: pick a target, aim where nav allows, fire, the weapon table, the
   rocket rule. Death handling, and runs with monsters on a few early maps. Done.
3. **C2 Battle mode**: clearing the area, strafing, never standing still in sight, monsters in the
   way, back to the goals. Done but for monsters in the way.
4. **C4 The condition** (the user, after MAP02: health and dodging will take the bot much
   further, health first): the needs, pickups on the way, detours, CRITICAL. Done.
5. **C3 Dodging and cover**: projectiles (on MAP02 the bot stood in slow imp fireballs), done;
   breaking line of sight against hitscanners, arch-viles, arachnotrons and revenants' missiles.
6. **C5 The rest**: fight or avoid; barrels that block the way (MAP23, done with all of the
   barrels, 7.3 point 9); KILL ALL goals (MAP07, MAP32); MAP30.

### 7.8 Later, or left out

- **EXPLORER** (the user's idea, jotted): when nothing is left to do but leave, the bot may choose
  to explore: secret areas, far bonuses, to finish the map with full health and armour. A goal in
  front of GO TO EXIT, taken when the condition and the time allow. Done (2026-11-18, below:
  "Which exit, and an explorer"), as -karpattitude explorer.
- **Infighting** (the user, jotted): an advanced technique, so never provoked on purpose, but when
  it happens by accident it is not broken, it is used. A powerful monster (a Cyberdemon, Spider
  Mastermind, baron, perhaps a cacodemon) whose target is another monster, not the player
  (`mobj_t.target`, readable), is not shot: it is left to kill as many others as it can. In the
  engine a monster hurt by another turns on it (`P_DamageMobj`; never on an arch-vile, and
  projectiles of its own kind do not hurt it), and keeps to it while its `threshold` runs down
  (100 of its chase steps, `A_Chase`), but any damage after that turns it on whoever did it, so a
  stray shot at it ends the fight between them and brings it after the player. Done
  (2026-11-10, below: "Invulnerability, infighting, telefrags"), for any monster whose target
  is another (the user: for simplicity).
- **Turning speed when aiming** (the user, jotted): the bot turns to a target faster than a human
  could, which looks unnatural. Noticed and left alone for now (the user).
- **Barrel chains set off by others** (the user, jotted): monsters and stray missiles set barrels
  off too. Today the bot steps away from a barrel already shot only when that barrel's own blast
  could reach it, and only out of a fight (in battle, strafing scores spots near it lower). A
  chain going off nearby: every live barrel of its chain will follow, 12 to 15 tics apart, so
  the bot should step away from the whole chain at once, ahead of the blasts, before the fight
  and the route.
- **Weapon use** (the user, jotted, MAP03): a module of its own later. Rockets at demons from afar
  nearly always miss (slow rockets, fast demons): the weapon choice should weigh how likely the
  shot is to land, not only its damage. Pistol fights with imps far off are slow but right; left
  as they are (the user). Once the super shotgun is held, the plain shotgun is never used: in
  vanilla it is key 3 pressed again with the super shotgun up (`G_BuildTiccmd`), and against
  zombiemen and shotgun guys it wastes less and fires faster. The ranges of the shotgun and the
  super shotgun want another look (the user, MAP02): the super shotgun was used far off where
  the plain one would do better; enough against zombiemen, but against a baron far off, with a
  fraction of the pellets landing, it wastes shells.
- **The fist when only rockets are held** (the user, jotted 2026-11-16, Doom II MAP15): with no
  weapon but the rocket launcher, the bot pressed on a shotgun guy in its way, trying to get
  past it, rightly holding the rockets at that range (the blast), but never brought up the fist
  to hit it in the face, so the shotgun guy had shot after shot. An exception to "no fist"
  wanted: against a weak monster in reach, when every gun held is barred at that range (or has
  no ammo), punch rather than stand under fire. Probably a small change in the weapon rating.
  Done: melee is the last resort (MeleeLast) against one of the weakest - 70 health at spawn or
  less: zombiemen, shotgun guys, chaingunners, SS, imps - 16 inside its reach, when no gun held
  can hurt it from there (out of ammo, rockets too close, a lost soul near): the bare fist too,
  whatever ammo lies about, or the chainsaw if held. Not demons, spectres or lost souls (they
  bite: backed off from for the rockets, as before), nor anything tougher (E2M8: the fist up for
  the cyberdemon 104 off). The target of any melee weapon, not backed off from as before, is now
  also stepped in on while out of reach (2 for each way toward it): strafing alone soon left
  its reach. Rare in real runs (MAP15, six salts, all dead before the launcher; E3M5/E3M6 the
  same as before); with rockets only forced (E1M2, E1M3, MAP02, MAP04, three salts each): the
  fist up 42 times, 33 of those monsters punched dead, most within 1 to 3 s.
- **Seen in salted runs, to look into with logs** (the user, jotted, Doom and Doom II):
  1. The fist brought up at close range, once even against a baron of hell, with ammo full. A
     guess: a berserk pack in hand, which makes the fist rate ten times and skips its quarter
     share - but even then a baron (1000 health) is a long fight in reach of its blows. Done:
     any melee, the berserk fist and the chainsaw too, rates a quarter against a monster with
     more than 200 health left.
  2. Four shells right by the route left lying with 18 shells (25 is comfortable): worth about 9,
     allowing about 100 units of detour, so a detour there and back to the route's end may have
     cost more. Items that close should simply be picked up. Done with "room for ammo" below.
  3. A health bonus 3400 units out of the way gone for with health left, a shotgun near the
     route ignored with only the pistol in hand. 3400 is past the 3000 cap, so health counted at
     CRITICAL (any length), likely bonuses lying together (their worth summed); and the item with
     most slack wins, which favours the unlimited one. A weapon at a pistol start should come
     first. Done: a weapon better than the pistol, at a pistol start, is looked at by route
     before any other item and goes before them when in reach, but for health when CRITICAL;
     and health is worth breaking a fight off for at CRITICAL only if it gives 10 at least,
     with what lies beside it (not a lone health bonus). Of two such weapons, the one in hand
     soonest - the shorter way there, a fix's work counted - not the smaller detour (the user,
     time to acquire; Doom II MAP10: a chaingun on the way to the key, behind a switch and a
     lift, over a shotgun back by the start, a 465-unit run, and 20 s of pistol fighting; now
     the shotgun at 2.7 s). At CRITICAL health goes first the same way, the nearest (MAP10:
     at 23 health a berserk 5322 units off over a medikit near, the bot died on the way; now
     the nearest stimpacks, out of CRITICAL in 4 s); and an item detour on, not for health,
     is dropped with its fixes (MAP10: an armour bonus behind a gun switch, one detour at a
     time, kept every health item from being looked at, and the bot fought on at 20 health
     until it died, a medikit in reach). One such already gone for gives way to another whose
     way there is 256 shorter (E2M5: a chaingun behind a walk-over line 2788 off was gone for
     at the start, and the shotgun a shotgun guy then dropped beside the bot was never looked
     at, one detour at a time; the bot fought demons with the pistol and died at 30 s; now the
     shotgun at 3.9 s, dead at 56 s). Still open: the guards on the way to an item, not
     only at it (MAP10: the chaingun's platform out of sight of the crowd below that the
     switch and the lift wait met).
- **Low ammo is the usual trouble** (the user, jotted, the scheme in nearly all the salted
  runs). Doom E2M7: low on ammo, the bot fought cacodemons with the pistol and the fist rather
  than fetch more; ammo on a crate, reachable up steps, was left; later it punched on beside a
  box of ammo, and picked the box up only when it was too late. Ammo needs a higher priority:
  near dry, the bot should not start or carry on a fight it cannot win with what is in hand,
  but break off and run for ammo, even far away (with the fight-or-avoid of 7.3 point 3).
  Partly done (below, room for ammo, and play safe): out of a fight, the ammo running out is
  gone for at any length; in a fight, when ammo is LOW, too (escape); fights are not yet
  avoided.
- **Leave distant non-hitscan monsters be** (the user, jotted; saves ammo, lets it pile up). A
  cacodemon, baron or the like across a large room (not horizon-far, just the other side of it)
  is little threat: its missiles can be sidestepped. Do not fight it; carry on through the level,
  pick up what lies on the way, and fight it later if it comes close or stands in the way. Often
  seen: the last bullets spent on a caco that was no threat, then death to a shotgun guy.
  Hitscanners (zombiemen, shotgun guys, chaingunners, SS) still count at any range. Done: a
  monster with no bullets and more than 100 health left is no target beyond 512 (640 for the
  target already); not the arch-vile (no sidestep escapes its flame) nor the pain elemental
  (its lost souls keep coming).
- **Room for ammo means pick it up** (the user, jotted). After killing many zombiemen and shotgun
  guys, their clips and shotguns were left lying; Doom II MAP31: SS killed with the chaingun, and
  their clips picked up only when the bot happened to run over the bodies, almost never on
  purpose, even very close. Ammo now counts as worth having only below the comfort marks (80
  bullets, 25 shells, ...), which is too light: any ammo there is room for is worth grabbing,
  above all what the monsters just dropped close by once a fight is over. Done: ammo for a
  weapon held, a weapon or a backpack pays for 512 units of detour at least, whatever the ammo
  held, and 1024 when a monster dropped it (the user: killing monsters is an investment their
  ammo pays back; MAP31, where the SS are most of the ammo, their clips lay 500 to 800 off to
  the sides of the route and were left while ammo ran LOW at 26 s); less the more it is
  guarded, none from 20 health at risk (it was none from 1, and clips with 1.5 at risk were
  left; then 10, one SS that could see them, and the clips of a room just cleared were left).
  The ammo running out (the best weapon's below its LOW mark with nothing as good left, or any
  while ammo is LOW) pays for any detour at all, nearest first, back into rooms cleared before
  too, until ammo is OK again (the user, MAP31: ammo LOW from 44 s to 1:52, clips left lying,
  a moment at 1 health; finished in 114.7 s, 58 health). MAP31 then: 96.5 s, 73 health, 40
  clips picked up for 45 kills, ammo LOW three times for 3 to 8 s each, ended by going for
  clips. Once an item is picked up, the next is looked for as soon as
  the goal below is planned again (the look used to be spent on the unplanned goal, and came a second
  later); and the items routed are picked by the distance as the crow flies or twice that from
  the route ahead (1024 along it), whichever is less (MAP31: the clips of two SS just killed
  lay on the route 340 off, past the 256 then allowed as the crow flies, and were run past;
  now both are picked up, 0 units out of the way).
- **Play safe: top up health and ammo** (the user, Doom II MAP10). The bot cannot tell a fight
  it will win from one it will not - a human fights on at 10 health against slow imps, and
  leaves at 50 when a dozen hitscanners show - so it plays safe. Done: while monsters are left,
  health below 100, health worth a stimpack or more (with what lies beside it) pays for 1024
  units of detour, fading with danger as ammo does; when LOW or CRITICAL any detour at all,
  unguarded. And health when LOW or CRITICAL, and the ammo when ammo is LOW, are worth leaving
  a fight for however far (escape), the nearest first, the fixes pushed for them part of the
  run (MAP10: going for a medikit, the bot fought an arachnotron at the walk-over line pushed
  for it); another item detour on is dropped for health then, but for a weapon at a pistol
  start or ammo when LOW. MAP10 then: 99 s and 82 s alive (38 s before), 55 and 57 kills, the
  yellow key once; at LOW the bot broke off fights for stimpacks, and once toured the map for
  ten of them (10 each, LOW until above 85), trips up to 5000 units through rooms not cleared,
  where new monsters met it. Not done: the guards on the way to an item (above); a vanilla
  weapon pickup switches to the new weapon (the user, MAP10: stepping on a chaingun mid-fight
  put the shotgun away as a chaingunner fired).
- **Safe areas: escape into rooms already cleared** (the user, jotted, Doom II MAP10; the next
  session starts here). Escaping for health or ammo, and backing away in a fight, the bot
  pushes itself into new fights. The big hitscanner fight on MAP10 began so: the bot opened a
  door and shot from a distance, a zombieman came from behind, the bot turned to kill it and,
  backing away, walked into the room full of hitscanners. The bot needs a map of the safe
  areas - cleared, no monster awake in sight - and leans toward them in a pinch: escapes run
  through and to them, battle mode backs away into them, never into a room not yet seen.
  With the guards on the way to an item (above), this also stops the long health trips
  through rooms not cleared.
- **Detours are sticky** (the user, jotted). Going for a soulsphere far off, through fights,
  escapes and top-ups, the bot left blue armour very close by its way. One detour at a time
  (MAP04: an item and its fix re-added every second) means nothing else is looked at while one
  is on; it is given up only once picked up, worth nothing, or guarded or out of reach - never
  weighed again against what has come up (but for health at LOW or CRITICAL, and one that goes
  first giving way to another clearly sooner in hand). Two parts:
  1. **Stacked detours**: while an item is gone for, the route ends at it, so a candidate's
     detour is already its extra way to that item; one small enough (a few hundred units) goes
     on top of it, and the item below is planned again once it is picked up. Two deep at most;
     fixes counted only above the topmost item, as now. Done (below, "Monsters that shoot from
     where they stand, bosses, stacked detours").
  2. **Weighing again**: now and then the detour on is set against the candidates, and one
     clearly worse, by a margin, is dropped (it may have grown long through fights and escapes).
- **Seen on MAP10, for later** (the user, jotted): going for a chaingun, the bot lowered the
  lift with two spectres on it, fought them with the shotgun, then escaped and left the
  chaingun. Revenants and arachnotrons need real tactics (cover, dodging, distance); shooting
  alone mostly loses. On the good side: the bot killed every hitscanner in the big fight and
  then swept the room of clips and shotguns.
- **Sniping was dead** (the user, jotted; done, see the end of this point). The pistol
  snipes only a monster not hunting the player, but asleep monsters are targets only within 512
  and sniping starts at 640, so whatever is targeted that far off is awake, and an awake monster
  in single player hunts the player: only an infighting one qualifies, and those are left alone
  (7.8, infighting). The fix in mind: drop "not hunting" for "not closing in" - its distance has
  not shrunk over the last second or so - and keep the 3 s of calm (no fight on, no awake
  monster in sight within 512). That keeps sniping for a quiet area and a distant monster
  standing off (a zombieman or chaingunner on a far ledge, behind a window), while an
  approaching one is left to the weapon in hand (MAP02: shotgun guys sniped at 650 to 730 off
  walked into a fight within a second or two, two switches each). Done: closing in is coming 32
  units nearer or more in the last second of itself (the player's own moves aside), or not yet
  watched for a second.
- **Monsters that cannot reach the player** (the user, jotted, MAP04): melee-only monsters with
  no way to the player - the spectres in the pit on the way to the blue key - are not shot at:
  a waste of ammo. Needs a check that the monster has a walkable way up, or none. Done (the
  user, Doom 1: monsters shut in behind bars for good were fought; they need killing some day,
  so the rule is a judgement, not a ban): a monster can come at the player if the straight line
  from it to the player crosses no wall, no line that blocks monsters, no opening too low for
  it and, for one that walks, no step up or drop over 24 (doors it can open count as open; one
  that flies heeds no floors), or it is within 96. One that cannot is shot on the way, two
  shots, then left alone 10 s; never fought (the route goes on), never shot asleep, nor if it
  only bites (demon, spectre, lost soul). Gunmen are cleared always, as before (the user). And
  when comfy - health OK and the weapon in hand's ammo at 3/4 of what the player can carry,
  until under half - the bot fights them as any. So it does one standing in an area the route
  goes into within 1024 units along it: there it can come at the player, which crosses what
  stops it (2026-11-22, 7.8: "E4, the user's explorer run").
- **Barrels in the way, and barrels hit already** (the user, Doom 1 E1M5). Barrels in a doorway
  the map shows room to pass held the bot for seconds before it squeezed by. Done: following a
  route, kept within 48 units of one spot for 2.5 s with a standing barrel within 24 of its box,
  the bot shoots that barrel from a safe spot (the goal that shoots barrels the map shows in
  the way). The death on E1M5 at 12.4 s was no shot of the bot's: an imp's fireballs hit a
  barrel in the doorway beside it twice (18, then 3), and from standing a player covers some 50
  units in the 12 to 15 tics before a blast. Done: a barrel hit already (less than 20 health
  left) is primed - kept away from in battle as one going off; out of a fight, with an awake
  monster in sight of it, stepped away from (3 s at the most per barrel); and popped first,
  ahead of the target, from where the player is, once its chain is clear of the player. E1M5
  then: finished in 197 s, 91 of 91 killed, 100 health.
- **The rocket launcher is a suicide** (the user, Doom 1: once the bot had it, it killed itself
  sooner or later on most levels). It fired at anything 160 off or more, but the blast measures
  the larger of the x and y distances: diagonally, 160 left about 50 damage. Done: a rocket goes
  only where it would burst 192 off the player measured that way (blast, box, a margin), at the
  target's front less what it closes in during the flight, or at another monster in its path;
  its path clear of walls by its radius either side as far as a burst would hurt; never at a
  lost soul, nor with one within 384. The weapon is wanted only where that holds whichever way
  the player faces. And rockets are dear: against a monster with 100 health or less, alone (no
  other within 96, in the blast), they rate a quarter - no rockets for zombiemen and imps.
- **Floors that hurt, and radiation suits** (the user, Doom 1: stimpacks chased across large
  pools of nukage cost more health than they gave). Done: an item's detour counts the health
  the floors take there and on, less what the route takes anyway, each point as 100 units (as
  the pathfinder counts it), and health whose floors would take more than half of what it gives
  is left. Ways count their waits at doors, lifts and teleporters too (16 units a tic). A suit
  worn keeps the floors out only while it lasts (less 5 s), not for the whole way; the wait for
  a door or lift that opens by itself costs no floor damage, as nav waits off the floor (Doom II
  MAP20: a lift wait counted 245 health on the blood). The wait of a sector already on its way
  (a lift coming, a floor or door moving, a ride) is timed from now, so only what is left of it
  when the player gets there counts (MAP20: the lift at line 537 down in 358 tics and back up in
  382, the ride on it counted as 382 more on the blood; the way left came to 740 tics and 124
  health, where the bot, waiting dry, lost about 10; now 365 tics and 12). A radiation suit is
  worth a detour when going on by it - there, then on with it worn - costs about 5 health (500)
  less than going on without: long stretches of nukage, or a way round a pool cut short (the
  user, MAP24: the suit by the nukage run below the ledge, a second away, was passed; now taken,
  saving 768, and the bot keeps 100 health through the run, 70 before). Seen: MAP21's megasphere,
  2743 units off behind a floor to raise, was gone for before the waits counted; now its way
  passes the 3000 any item pays for at most, and it is left (no monsters there; with monsters a
  megasphere may deserve more).
- **Doors shut on a timer** (the user, E1M6: the bot stood idle after the red key). Line 206
  shuts the door at line 1150 behind the player for 30 s (special 16, close30ThenOpen); no line
  opens it. The brain waited 15 s for the moving sector, gave the blue key up for 30 s, then
  the yellow key for 30 s more, and stood idle about 30 s with the door open again (never giving
  up worked, slowly). Done: a door shut, or shutting, on a timer that opens it again (lines 16
  and 76; sector 14, 5 minutes) is a door crossing that opens by itself, its wait what is left
  of the timer and the opening, timed from now; standing in one counts as open. Nav walks up and
  waits - no pressing, no giving up while it stands still, and a fight may break the wait off.
  An item whose way there waits more than 8 s at doors and lifts is not gone for, for now (at
  LOW health, any detour paying, the bot stood 25.6 s at the second timer door, line 867, for a
  stimpack). E1M6 then: finished in 185 s, 89 of 118 killed, 100 health (not finished before).
- **Left alone, but clawing** (the user, E1M6: an imp scratched the bot on the stairs, unshot).
  An imp up the stairs was left alone 10 s as one that could not come at the player, came down
  and clawed it from 83 health to 12; still on the list, it was never a target. Done: a monster
  within 96 is never left alone, whatever put it on the list; and one left as unable to come at
  the player comes off as soon as it can.
- **Armour while LOW** (the user, E1M5: green armour in plain sight by the start, at 0%, was left;
  worth 33, it paid for some 470 units with a sleeping shotgun guy near). Done, a little less
  eager than health and ammo: while monsters are left and armour is LOW (below 25 until above
  40), green or blue armour pays for 1024 units of detour at least, less the more it is guarded
  (none from 20 health at risk); never any detour at all, not armour bonuses. E1M5 then: the
  armour picked up at 9.4 s, right after the shells.
- **Shots leave late** (the user, E1M7: the bot set off a barrel in its face with the shotgun,
  76 damage at 4.4 s). Running past a barrel 40 units off, it pressed fire at a zombieman far
  off with the barrel clear of the shotgun's spread; the pellets left three tics and 20 units
  later (`A_FireShotgun` comes 3 tics after the press: the pistol and the fist 4, the rocket 8,
  the BFG 30), the barrel inside the spread then. Done: a shot is checked for barrels, and a
  rocket for its burst, both where the press is read and where the shot leaves - the player
  running on as fast, the aim on the target there by then; and the aim holds on what was fired
  at until the shot leaves (a barrel pressed at was dropped the next tic, and the pellets went
  along the route). Before that, at 2.9 s, the bot had shot at a barrel 104 off through a door
  going up: the gun could hit it while its blast could not see the player yet. Done: a barrel
  the gun could hit counts as near too, and none is shot from where the shot leaves near its
  chain. Seen, left: a barrel by the route popped from far enough, the bot walked on toward it
  and a fight stopped it stepping away (7 damage).
- **Keys on ledges** (E1M7: stuck at 50 s with the yellow key). The blue key lies on a rim 32
  high, between a walkway and nukage; the route to the rim needs the red key and then a step
  too high, and nothing fixes the step, so the red key was never gone for. The engine picks the
  key up from the walkway: the boxes overlap, and a thing up to the player's height above its
  feet is in reach (`P_TouchSpecialThing`). Done: a key is also a goal from the nearest spot
  touching it on each floor around it that reaches it, and the route picks; the blue key is then
  "blocked by a door that needs the red key", and the red key is gone for. E1M7 then: finished
  in 211 s, 79 of 84 killed, 100 health. Items still have only the spot where they lie (a detour
  missed, never a stall).
- **Boss levels** (the user, E1M8: "the map has no exit line", and the bot stood at the start).
  E1M8 ends on a floor (sector special 11: god mode off, 20 damage a second, the level ends once
  health is down to 10, the player often dying in that tic). That floor, sector 66, is a box
  reached by a teleporter, and the way there runs through sector 30, a star-shaped wall that
  lowers only when both barons are dead (A_BossDeath, tag 666). Done: a floor that ends the
  level is an exit candidate (any of its cells, the route picks); once on it the player stays,
  no detours, until the level ends, and a death that ends the level counts as finishing it.
  A_BossDeath's rules (Ultimate Doom's: E1M8 barons lower tag 666, E4M6's cyberdemon opens it,
  E4M8's spider lowers it, E2M8 and E3M8 end the level; Doom II MAP07, mancubi lower 666 and
  arachnotrons raise 667) give a new goal, KILL EVERY <kind>: a fix for a crossing those sectors
  block where no line moves them, and the exit itself on maps that end with the boss. Its
  candidates are where each of the kind stands now, planned again when the one gone for has
  moved 256 off; once in sight, combat fights it. E1M8 then: the barons' door opened at 41.5 s,
  both dead at 1:04.6, the lift and the teleporter, on the exit floor at 1:27.9, finished in
  90.5 s. MAP07 plans right (arachnotrons, behind walls the mancubi lower; mancubi first) and
  dies at 9.3 s in the open among four mancubi: a fight, not a plan. Left: MAP32's Keens (tag
  666 opens when they all die, any map, A_KeenDie), which combat never shoots (no cost).
- **Missile avoidance** (the user: the bot stood soaking fireballs, and ran into ones fired
  earlier; rockets always, imp fireballs at full health matter little, lost souls fly like
  projectiles). Nothing used the projectiles before: the battle strafe, turning back at random
  every 20 to 50 tics, dodged by luck. Engine facts: projectiles fly straight at a steady speed;
  monsters never lead a shot (`P_SpawnMissile` aims at where the player is), so moving steadily
  across the line of fire beats them, and standing, turning back or running along it gets hit;
  a sidestep of 30 units takes about 7 tics from standing, plus the 1 to 3 before a command
  runs. A hit does 1 to 8 times the projectile's damage (imp 3; cacodemon and arachnotron 5;
  baron, knight and mancubus 8; revenant 10; a rocket 20 and its own burst, about 200 in all).
  Done (`k_threat.c`): what could hit the player in the next 32 tics - projectiles flying to
  their first wall, lost souls charging, the shots monsters in sight wind up for (found in their
  states, aimed at where the way puts the player when fired), revenant missiles that home
  (`A_Tracer` turns them at most 16.875 degrees every 4 tics, and only on tics a multiple of 4:
  about half never turn), followed tic by tic, walls and all, and a rocket's burst where it
  stops - is set against each way the player could take, followed as nav would steer it
  (`K_Nav_Simulate`), held where it could not step. A hit costs the health it takes on average,
  armour and skill counted, the more the less is left, and 200 more times the chance it kills.
  In battle each of the 16 strafing ways scores a tenth of a point less for each unit of that (an
  imp's fireball at full health about what losing the target from sight costs), tried at
  strafing and at full speed; with something coming the strafe does not turn back on its timer;
  with nothing to shoot for now, the player steps out of the way of what is in the air. Out of a
  fight the route's way is judged, and when it would be hit the cheapest of 16 ways at full speed
  is taken: walking, a sidestep on the way, no more than 90 degrees off it; if a hit could kill,
  or standing (at a door, lift or switch, or with no goal), any way, the route waiting. Never
  riding a lift up, nor running a jump. Each projectile hit is logged with how long it was seen
  coming and what the player was doing, and a level's toll at its end or at death. MAP07 then:
  finished in 103.6 s, 102 health, all 12 killed (it died at 9.3 s before); E1M1 to E1M8: 0 to
  4 projectile hits a level, 42 health at the most, seven of eight finished. Left: hits from
  close by - an imp 80 off, an arachnotron 150 off, a ball there in 3 to 6 tics, too soon to
  sidestep from a run (MAP07: four plasma balls in 0.7 s) - which line of sight answers (below).
- **Dodging measured** (the user: finish missile avoidance before cover). Added: a mancubus's
  side shots (11.25 degrees one way, then 22.5 the other, then 5.6 either way: `A_FatAttack1` to
  3) and the lost soul a pain elemental spits out (74.5 ahead of it, charging at once) among the
  shots wound up for; and a little leeway up and down (MAP11: a cacodemon's ball falling 6 a tic
  passed under the feet of a player on a step, in the reckoning, a tic before it hit). Each
  projectile hit is logged with how long it was seen coming. One seen 12 tics or more before
  came in time to step aside from standing, and is told apart: foreseen (the way taken expected
  it: every way cost more), not foreseen (a miss of the reckoning), or no way judged (riding a
  lift up, a jump). Sweep with monsters - E2M1 to E2M7, E3M1 to E3M8, E4M6, Doom II MAP07, 08,
  10 to 15 and 20: 89 projectile hits for 1398 health; 57 of them (908) seen under 12 tics
  before, from close by, left for line of sight and cover (7.7, C3); of the 32 seen in time, 30
  foreseen and taken (most in fights at good health, imps' and cacodemons' balls - the trade the
  user asked for - the rest where every way was hit: a revenant's missile in the open, an
  arachnotron's stream, hemmed in by a baron), 2 riding a lift, none not foreseen. The reckoning
  takes 0.04 to 0.22 ms a tic on average, 11.5 at the most (E3M6, with 25 games at once). Seen,
  left for other work: E2M8 stuck at the start (a gap 64 wide between floors of one height
  judged narrower than the player), so its cyberdemon is untried; MAP10, a door opened onto a
  cyberdemon 64 off (the route counts no danger on the way); deaths to demons, to cacodemons'
  and barons' blows up close, and to arch-viles (line of sight).
- **Pain elementals first** (the user). A pain elemental scored as a revenant, and a lost soul
  within 96 four times more, so the souls were shot while it spat out more. Now it scores as an
  arch-vile, and while one the shots can find is within 1024 and not left alone, lost souls
  score a quarter, close by or not. MAP15: the pain elementals were the targets through the
  fight there, one killed.
- **Line of sight** (the user, jotted, for the cover work, 7.7 C3): some threats are answered by
  getting out of sight, not by dodging. Arch-viles: the flame lands 66 tics after the attack
  starts (20, and a blast of 70), only if the vile still sees the player then (`A_VileAttack`);
  and they raise the dead, so they come first as targets. Arachnotrons: after 20 tics' wind-up
  a plasma ball every 9 tics, 5 to 40 each, until they lose sight (`A_SpidRefire`); duck when
  the stream starts, peek when it stops. Revenants: in a cramped room a homing missile meets a
  wall after a sidestep, which the simulation finds already; in the open it turns back for pass
  after pass (a circle about 270 across; the player outruns it, 16.7 a tic to its 10), so get a
  wall between it and the player. Hitscanners as ever.
- **Fights the bot walks into** (the user, after the sweep). Sticky detours: MAP10, out of shells
  with bullets plenty (ammo not LOW), the shotguns dropped 30 to 100 off were passed for a cell
  charge 2000 off, and the bot fought lost souls, demons and a pain elemental with the pistol.
  Damaging floors: MAP15, fights in the middle of large lava pits. No safe areas: a detour, or a
  door opened onto a room, takes the bot into fresh fights on many fronts, waking monsters,
  surrounded. Planned, in this order:
  - **C1**: a firepower need - the best weapon with ammo far weaker than a weapon held without
    (the pistol, a shotgun held empty) - whose ammo goes first: it replaces a detour on, and is
    dashed for in a fight; no fight begun on a floor that hurts (shooting on the way, the route
    carrying on to dry floor), and in a fight dry floor first. Done: firepower is a need of the
    condition (7.9); the ammo that matters running out is now the ammo of a strong weapon held
    while firepower is LOW, and strong weapons lying about (not at a pistol start: weapons go
    first there anyway), no longer the best weapon's ammo while another strong weapon fires
    (MAP10: cells below a BFG shot, the shotgun loaded, paid for 6467 units of detour). That ammo,
    like health, is worth leaving a fight for, goes before other items and drops a detour on,
    but for health CRITICAL, when only health goes first (MAP15: a clip was added over the
    medikits at 9 health and dropped for them every second). A fight is neither begun nor kept
    on a floor that hurts: it is broken off, the route goes on, shooting on the way (E1M5,
    MAP15). MAP15 then finished (144.9 s, 90 health; it had died twice), three fights broken off
    on the lava; the cell charge hunts of MAP10 gone. Seen, left: MAP10's door onto the
    Cyberdemon (C3), deaths to hitscanners met on the way (C2, C3), E1M7 stuck in a gap
    (navigation, later).
  - **C2**: areas - rooms split at doors, lifts, teleporters and narrow openings, and large open
    spaces cut into pieces of bounded size (cells, not sectors: the user, large open maps) -
    with a live danger per area: monsters inside (asleep at half), awake ones that can see in,
    by distance and sight, not by being in the same sector; missiles not counted (they pass);
    floors that hurt make an area no place to hold, not a dangerous one; cleared once visited
    and empty, unsafe again when monsters turn up (teleported in, raised, spat out). A console
    overlay. First use: a detour costs the danger of the areas it enters that the route would
    not. Done (`k_area.c`): cells join where the floor goes on across the crossing both ways
    (open; a solid thing over it; within a sector a BSP sliver too narrow to cross - half of
    MAP04's crossings, which at first left most areas a single cell), within a step, not into a
    door, a lift or a sector shut at load (a door a switch opens, bars: passages, areas of
    their own); two sectors meeting over less than 128 of open border all told only touch.
    Areas grow from the cell furthest south-west, breadth first, up to 768 across; areas under
    128 by 128 of floor join the neighbour they share most border with, touching or joined (a
    light strip, a pillar's foot), up to 960. A single huge cell stays one area (MAP20's open
    ground, 2611 across). MAP04 comes out at 67 areas (30 doors, lifts and bars), MAP15 202 (49),
    MAP20 196 (25), in 2 to 6 ms. Live: the monsters inside each area every tic, the asleep at
    half; its danger, a few areas a tic, each about once a second - every live monster within
    1024 that stands in it or can see one of up to 4 of its cells' middles, spread over it, by
    its kind's cost, in full within 512; whether the player has stood in it; the share of its
    floor that hurts. Safe: no monster inside, danger below a lone zombieman's. A detour costs
    the monsters inside the areas it goes through that the route does not (not the item's own
    area: its guards count already), each point of health as 100 units of detour, as floors
    that hurt; an item any detour pays for (health LOW, the ammo running out) pays for 3000 at
    the most while they come to 20 or more, but for health CRITICAL (MAP10: a stimpack at LOW
    health, 18062 units out of the way through 125 health of monsters). The console's Areas
    overlay: green safe (faint until visited, violet where the floor hurts), yellow to red by
    danger with the number and the monsters inside, blue for passages, the borders between
    areas; the area in the cell's tooltip; the count in the Map tab.
  - **C3**: fighting from safety (the user: by default stay in safe areas; open a door and hold
    outside, cherry-picking, instead of rushing in to be surrounded): hold at the safe side of
    the way into an area that is not safe, fight what comes or can be seen from there, go in
    once it is quiet (never stuck: in after a while anyway); fall back to the nearest safe area
    when a fight goes badly; cover (line of sight, above); a soft cost on routes through areas
    with awake strong monsters in sight (the user: soft only). Done but for cover (C4):
    - Holding (`k_combat.c`): walking the route out of a safe area (or a door's or lift's
      cells), with an area ahead within 512 along it that is not safe and holds 20 or more of
      monsters inside (those that can come out: not monsters elsewhere seeing into it, E1M8),
      no door or lift on the way there shut (it is opened first), the route waits while the
      player stands 96 short of the way in along the route (further back out of a door's or
      lift's cells, up to 384), facing it and fighting what comes or shows itself. Kept as the
      monsters come and make the player's own area unsafe (E1M5, E1M8: holds first dropped
      within half a second of the monsters showing, and the bot walked into the fight), and
      wherever the fight takes the player, judged from the spot (MAP02: begun 500 off the way
      in, it was over the next tic, and begun again, tic after tic). With nothing to shoot for
      half a second the spot creeps on at 3 a tic to the way in and 64 past it (the user:
      slowly, so monsters round the corners see the player one by one - not stand, then rush
      in); once there with still nothing to shoot, or the area safe, or after 20 s, the area is
      gone into, and not held off from again for 20 s.
    - Falling back (`k_brain.c`, a GO TO on top, the fight broken off, shooting on the way): in
      a fight going badly - 25 health or more lost over 3 s with 15 or more of awake monsters in
      sight, or more of them than health left - in an area that is not safe, to the nearest
      safe area within 1024 of route (of the 6 nearest; visited ones counted at three
      quarters) whose way there goes through no other area with monsters inside; there,
      holding takes over. Only against a crowd (3 or more) or gunmen worth 10 or more: a few
      tough chasers follow anywhere (E1M8: falling back from the two barons, it died 3 s
      later, where it had stood and won before); not while holding (MAP10: holding short of
      ten monsters, it fell back 1331 units and died on the way); not again for 8 s. There
      with health not OK and nothing to go for first, the player rests (2026-11-23, 7.8: "E4,
      the user's explorer run").
    - Routes: going into an area costs 20 units a point of the danger of its awake monsters
      (`K_Path_SetEnterCost`), soft: never a route refused, the length the way walked.
    Seen, left for navigation: MAP05 riding a lift up and dropping off it, over and over (the
    user closed it); E1M7 stuck in a gap.
  - **C3 follow-up** (the user, MAP14 and E2M5: the bot opened the blue door and was shot up by
    two chaingunners, no creeping; it ran past three imps in a corridor for a box of shells;
    few creeps seen at all). Found: no hold ever began at a door with monsters close behind
    it - shut, it was opened first; opening, the nav was busy; open, they saw the player's area,
    which was then not safe; and a route planned at the door had the spot 16 off it. And runs
    for items (escape, dash) shut holds and fights off, so they went straight through rooms of
    monsters (E2M5 at firepower LOW; MAP14, a hold that had killed five broken off for a
    medikit among the monsters). Done:
    - Holds begin from an area with no monsters inside (seen or not), in a fight or not; a
      door on the way is pressed and the hold begins as it rises (`K_Nav_CanPause`: a door
      pressed already is as a timer door), the player backing off while it opens; shut again
      while holding, it is opened again and the hold taken up again, its time going on. Past
      the route's start the spot goes straight on back. Begun only within 192 of the way in,
      so the route walks the player up to the spot, not a straight line (MAP04: begun 290
      short, the bot walked over a floor that hurts and crept on before it got there - 40
      health, then dead); the spot never on a floor that hurts, creeping stopping short of
      one. A fight while holding is leashed to the spot (64). Creeping goes on while nothing
      is worth fighting (a far or unreachable target shot at on the way holds nothing up),
      the player at the spot, logged once a hold; 10 of monsters inside is enough (was 20). A
      running hold is judged on its own area only (MAP14: a shotgun guy on the border of the
      area before it swapped holds every few tics).
    - Falling back only along a way open now - no door or lift to work or wait for (E1M6: a
      fall-back through a door that opened by itself in 29 s; the bot stood at it 16 s, no
      fight started, and died).
    - Runs for items wait while the way goes into an area with monsters inside, ahead
      (`K_Combat_MonstersAhead`; not the player's own): fought for there, held short of; not
      for health at CRITICAL.
    - The console draws the spot held at (cyan ring, dashed to where creeping ends, filled
      while creeping).
    - Idle no longer waits out the failures (the user, MAP14: every goal failed at once and the
      bot stood still 30 s): while GO TO EXIT has no way, a failed goal is tried again after
      5 s, doubling to 40.
    MAP14's blue door: held 80 back, the two chaingunners fought from 134-192 for 11 health (52
    before). Left for C4: an arch-vile seeing the spot held at (MAP14: two flames for 86 in a
    7.4 s hold, the vile out of reach and left alone).
  - **C4**: cover - line of sight (above). Done (`k_combat.c`):
    - Ducking: an arch-vile winding up its flame (it lands as the vile enters A_VileAttack, 66
      tics after the attack starts, if the vile still sees the player), an arachnotron or the
      spider mastermind winding up its stream or firing it (it stops once they lose sight), a
      revenant's homing missile coming within 512 (`K_Threat_Homes`). Sight as the monster
      sees (MAP14: riding a lift, the player did not see the vile that saw it). From when the
      blow is coming, cover is looked for every 4 tics: the nearest spot out of its sight -
      the missile's where it will be when the player gets there, on its way to the player -
      along 16 straight rays, every 8 units on floor the player can step on, out to 512; with
      none, the cells reached through open crossings, nearest first, out to 768, the way there
      by the portals' middles (MAP14: a hold in a pocket off a door, ledges on three sides, the
      cover back through the door and to the side). In time: from standing, strafing (top
      speed 13.3), 3 tics a corner, 4 tics of commands already sent (reckoned at 16 a tic from
      the start, the bot got to cover after the flame). Spots other monsters see, and ways
      something flies along, count as further off. The player shoots on till the time left is
      the time to get there and 6 tics, then steps there, the route waiting, the fight going on;
      over a quarter second after the blow is past (3 s at most). Logged: "ducking out of the
      arch-vile's sight (flame in 22 tics), 184 units to (x,y)[, round a corner]", "out of
      the ...'s sight for 0.8 s", "no cover from the ... in reach".
    - Exposure: in battle each way the player could step scores less by what the 6 costliest
      awake monsters in sight but the target (not those that only bite) would see of it there
      (0.05 a point of what they cost): it fights from where the fewest can shoot it.
    - The rocket launcher and the BFG fire only on a fresh press (`A_WeaponReady`: not while
      `attackdown`): fire held on from before is let go for a tic first (the user, MAP10 2:05:
      fire held on from the shotgun through the BFG picked up, it never fired while a demon
      bit the bot for 5 s).
    Hard Doom II set (MAP06, 08, 11, 13, 14, 15, 17, 19, 20) against the build before: finished
    MAP06, 11 and 14 (before: 06 and 11), alive at the end of MAP17 (before: dead); died on 08,
    13, 15, 19, 20 (before: those and 14, 17) - MAP15 on a baron's roll (55 where the build
    before rolled 24, same spot), MAP20 at a crusher both builds die at. 28 ducks, 5 round a
    corner, 17 times no cover. Standard sets: Doom II MAP01-05 and 10 finished (MAP10 with the
    BFG firing: 100 health, 92 kills), E1 as before, no monsters 29/29. Left: holds across a
    lift (MAP20: the lift lowered by line 671, the hold short of the area beyond it outlasted
    the lift's wait, it rose again, three times over - no hold should begin across a lift); a
    revenant's missiles in the open (MAP06: nothing hides from one
    turning after the player there; the sidestep is all); the escape/fight flip-flop
    (MAP11: out of shells, running for a box past an arachnotron, stuck at its side); own
    rockets in the mastermind fight (E3M8: 28 and 42 from its own blasts); E4M8 stuck.
- **Tough monsters** (the user, jotted for later):
  - The Cyberdemon: never close to it if it can be helped - from up close it is nearly
    impossible to beat, even at 200% health and armour with a full BFG.
  - Invulnerability used well (MAP10: the bot beat a Cyberdemon with the BFG, and picked up the
    invulnerability sphere after the fight). Map designers often leave one for the Cyberdemon:
    plan to have it for the fight.
  - Barons and arch-viles: stay away from them too - though one BFG shot point blank settles it.
  - With tough monsters alive (Cyberdemon, Spider Mastermind, barons, arch-viles), keep plasma
    cells in reserve for them; the low tier monsters are cleared with low tier weapons.
  Done: keeping them off (below, "Keeping tough monsters off"), the reserve and fight or avoid
  (below, "Ammo kept for tough monsters, and fights it cannot win"); invulnerability planned
  for (below, "Invulnerability, infighting, telefrags").
- **Shooting on a jump ride** (the user, jotted for later): a lift ride that ends in a jump
  holds the facing on the jump's line the whole way up (`action.jump_ride`, after MAP02's run-up
  begun facing a shotgun guy fell short), so the bot neither shoots nor fights while monsters
  shoot it (MAP04's red key room: three imp fireballs, 64 health to 22, in the 2 s ride). Aim
  until the lift is about a quarter second from where the jump works, then face the jump (45
  degrees a tic: 4 tics at most).
- **Waits on detours** (the user, E1M2 played on from E1M1: the shotgun never gone for, the bot
  fought on into E1M3 with the pistol). Ways count their waits at 16 units a tic (floors that
  hurt, above: MAP21's megasphere behind a floor to raise, no monsters there). The shotgun up
  lift 109 by E1M2's start, 1039 units off, waited 204 tics: 4303, past the 3000 any item paid
  for, so it was left - at every start of E1M2, not only the one played on to. Patched
  (2026-11-04): a first weapon at a pistol start pays for 6000 (`FIRST_REACH`); every other item
  behind a lift still pays the whole wait. The user: waits should cost much less, enough to keep
  off very long ones only - a short lift as on E1M2 is a no-brainer, the more so at firepower
  LOW (a pistol full of bullets is LOW still). The bot is no speedrunner: it survives by picking
  up health, armour and ammo whenever it can, and the safe areas and guards keep detours out of
  trouble. To do: a much cheaper wait (a few units a tic, or free up to a few seconds), and more
  reach for ammo and weapons at firepower LOW.
- **Creeping** (the user, after a few runs: a troublemaker). Seen: creeping into a jump, too slow
  for its run-up, and failing it; creeping toward a chaingunner with no ammo and only the fist,
  where it should run in and punch him. Ideas: creep only into an area a door, lift or other
  barrier opens for the first time - or drop creeping altogether. Fixed meanwhile (2026-11-04):
  creeping cut corners (E1M3, area 9: the spot crept straight through a corner's walls, the
  player stood against them too far from it to creep on, 20 s until `HOLD_MOST`); it now creeps
  along the route's waypoints, the player facing the corner. With that build Doom II MAP04, 05,
  06 and 14 died where the build before finished (one run each, eight at once; MAP04 at 32.9 s,
  killed by an imp, in both runs); not looked into - the weapon detours there were short, so
  likely the creep.
- **Crushers** (the user, E2M2: the bot stopped for good at a corridor of four crushers). Line
  1564 sets crushers 2, 21, 23, 46 and 48 going (tag 16, fast) as the bot walks in; judged by
  the heights of the moment, the corridor was a wall whenever a ceiling was down, the route
  went round by the blue door, and every goal failed. Done:
  - A crossing into a crusher that runs for good (`K_CROSS_CRUSHER`, k_graph.c) is judged at
    its top, with a wait for the pathfinder: half the rest of its round once a run under it
    from 96 short is taken off what it leaves open (its depth from its bounding box); none
    if the run never fits. Crossings under one or out of it are judged at its top too.
  - Nav (`K_ACTION_CRUSHER`): stops 96 short of it along the route, facing it, and runs once
    the ceiling, worked out tic by tic as `T_MoveCeiling` moves it
    (`K_Graph_CrusherClear`), stays the player's height up from when its box gets under it to
    when it is out, timed from where it stands and how fast it goes (`K_Graph_RunTics`), 2
    tics late, 3 to spare; at speed it runs on without stopping if that fits already. Facing
    the way while running; nothing pauses the route under a crusher (fights, dodges, holds).
    Given up after 10 s of waiting.
  E2M2 finished (144 s, 188 health): waited for two crushers, ran straight under three, no
  hit. E2M1-5 finished; no-monsters Doom II 29/29.
- **A detour swapped every second** (the user, E2M5 at 2:30: the bot turned back from the
  exit and went to and fro). The box of shells behind a door opened by walk-over line 389
  replaced the shells nearer; the next second, walking to the line, the box counted as out of
  reach - its fix, the door, was not `Allowed`, being on the stack already - so the shells
  won back, and so on for 12 s. Done: the detour on is measured through the fixes pushed for
  it.
- **A crusher sprung by creeping** (the user, E2M4 at 3:20). The yellow key lies in sector
  65, whose fast crusher lines 1113-1116 (a square round it, in sector 58) set going. A hold
  short of area 40 crept on over line 1113 at 3 units a tic; the ceiling, down to the
  player's height in 36 tics, caught the bot (about 25 health, stuck 35 tics), and it got
  the key once the ceiling rose. Done:
  - Creeping ends 24 short of a crossing that is not open but for a door (a jump, a crusher)
    and of a walk-over line that does something (`CreepStops`; the user also saw creeping
    into jumps, and failing them).
  - A line that sets a crusher at rest going (`K_Specials_CrusherStart`: 6, 25, 73, 77, 141;
    its special live, a tagged sector at rest or stopped in stasis, room under it at its top)
    is a crusher crossing too: nav steps over it slowly, 8 past it, and times the crusher once
    it runs. A route that stops under a crusher (an item, a key) is timed there, stopping
    (10 tics), and back out the way in from standing.
  - A crusher's faces count at its top, as its crossings do (the strip between line 1113 and
    the platform, 16 wide, was too narrow while the ceiling was down; the way in was planned
    again from all sides).
  E2M4: stepped over line 1113, waited, ran under, the key in 3 s, no hit.
- **Crushers stopped low** (E2M2: on the way back west, a stop line, 74, left crusher 2 in
  stasis with 40 of headroom; the way back to the blue key was shut for good). Done: lines that
  set a crusher going are triggers that raise its ceiling (`K_Specials_MoverTrigger`,
  `MoverMoves`), so the brain goes and crosses line 1564 to set it going again; and a mover in
  stasis (its thinker doing nothing) is no mover (`K_Graph_SectorMover`: the trigger goal took
  sector 2 as moving already, stopped, waited, and gave the line up as moving nothing). E2M2
  finished, 165 s.
- **A start cell too thin to stand in** (the user, E1M7: stuck after picking up the shotgun at
  (448,-1872)). Cells split along a lamp's square left one 16 deep along the wall; the player,
  its centre on the shared edge, box touching the wall, was put in it, where every way out is
  narrower than the player. Done: `K_Map_CellAt` gives a point on an edge two cells share to
  the thicker. E1 1-7 and 9 finished.
- **E2M8's start** (the bot never left the start room). Each face of the pillar by the start
  builds a stair of three strips 16 deep up to an alcove 32 high, whose door line lets the
  player out; down, the last strip is too shallow to stand in, the way to the door line too
  narrow, and the fix looked for opened gaps only (a floor down, a ceiling up). Done: a gap
  narrowed by a floor too high to step onto beside it is also fixed by raising the floor
  beyond (`FixFor`). The bot presses line 20, climbs, crosses line 17 and is out in 3 s; the
  cyberdemon fight is left for its own work (dies to it, or to its own rockets).
- **Melee** (the user: the fist brought up and put away again a second later, the switches
  costing the time to shoot and leaving the player open). A melee weapon rated nothing just
  out of reach and something just in it, so a monster stepping to and fro across its reach
  switched it in and out; it came up against monsters that do not stay in reach; a rocket
  launcher too close rated nothing, so the fist was all that "could hurt" (E2M8: the fist for
  the cyberdemon 104 off); and on a tie the fist came first in the table. Done, the user's
  three weapons:
  - the chainsaw for demons, spectres, lost souls, and a cacodemon or pain elemental with no
    other awake monster within 512 (it keeps them in pain, hardly able to attack): twice its
    damage (it saves ammo), never less for their health, brought up 16 inside its reach, kept
    while they stay within 128; worth 60 as an item (was 15), a detour worth taking;
  - the berserk fist for zombiemen and imps only, 16 inside its reach (a miss lets anything
    tougher answer hard);
  - the bare fist only when nothing else can fire and no ammo lies in reach.
  With nothing else to fire, the chainsaw and the berserk fist go against anything. On a tie
  a weapon that shoots wins. E1: the chainsaw up for a spectre at 78, kept, the spectre dead;
  E2M4: the berserk fist for a cacodemon only with the ammo gone.
- **Rockets that hurt the bot** (the user: E1M9 at 1:58.5, 63 health off its own rocket;
  E2M6, 64). Traced with the rocket's spawn and burst logged (E1M9, E2M4-6, salts 443 and 71:
  before, own rockets for 38, 57, 32 - killed -, 67, 37, 42 and 84 - killed): three causes.
  - The player ran after its rocket: shots on the way at 400-500 off, the player running on
    at 13-16 a tic behind a rocket at 20, so any burst - the target, a barrel, a ledge - was
    near it. Done: the rocket gains only 20 less the player's run along its way on it
    (`RocketGain`; on the way, the route's heading at full run; in a fight, the run now), every
    burst distance and the wall check's reach scaled by that; the weapon choice too.
  - The wind-up: the rocket leaves 8 tics after the press; held fire refired it from
    A_ReFire unchecked, and the aim held on a target only while it lived (one left 33 degrees
    off, the target dead, into a wall 93 off). Done: the launcher is pressed only from its
    ready state, and the held aim keeps the last place of what was shot at.
  - Level flight: with nothing found along the facing, the engine fires level; the wall check
    climbed toward an imp up on a ledge, the rocket flew into the ledge's face 120 off. Done:
    the path is checked climbing and level. And rockets at barrels go through the same check.
  After: no own-rocket hit in the same 8 games.
- **Barrel chains pushed** (E1M9, salt 71): a chain shot on purpose (400, 448, 496 along a
  corridor); the blasts pushed the last barrel to 560, 77 from the player, 67 health. The chain
  is judged where the barrels stand; a blast's thrust moves the next one toward the player.
  To look at: the chain's far end judged with room for that push.
- **Escape into a monster in the way** (E1M9, default salt): at CRITICAL health running for a
  far medikit, a spectre in a doorway on the way; no fight while escaping, the bot pushed
  against it ("stuck ... stepping aside") until it died. To look at: an escape that is stuck
  on a monster fights it.
- **Switches and lifts** (the Episode 2 regression):
  - E2M6's exit switch at the back of an alcove exactly as wide as the player, 24 deep: the
    use spot in its mouth, which the player fits only dead centre; stuck 20 short, 43 from the
    switch - inside use range - the goal failed and was tried again for minutes. Done: stuck
    on the last leg within use range of the switch, it is pressed from there.
  - E2M5's lift 199 rises to door 1115 at its far end: with the door shut the ride read as a
    step 132 high, so the route failed as soon as the lift was down, and the lift went back up
    without the player, over and over (earlier runs got on by luck). Done: for a ride, a door at
    the top the player opens from the lift is judged open; once up, the ride ends and the
    door is worked.
- **Episode 2 run-through** (the user, salt 443, E2M1 on into E2M9 by the secret exit; E2M9's
  monsters all killed):
  - E2M9 stuck at the exit rooms: the yellow key lies behind the red door (line 132, a door
    sector 8 deep), and its pickup spot was put in front of the door - a spot's box reaching
    into a door counted it open, so the way there crossed no door and the bot pushed against
    it for two minutes. Done: for a spot to stand at (`K_Graph_Clearance`) a door is open only
    where the spot is in it; the key is now behind the red door, which needs the red key, so
    the bot gets the blue and red keys first (E2M9 without monsters: 16 s). And the stuck
    count started over at every step aside (up to 72 units, the reset was at 64 away), so the
    goal never failed: it now starts over only 64 further along the way.
  - E2M5, 0:53: with 7 or 9 shells the firepower was OK (LOW below 5), 4 shells were passed and
    the bot later fought with the pistol ("even more aggressive collecting ammo"). Done:
    firepower is LOW below 10 shells (40 bullets for the chaingun, 60 cells, 5 rockets; OK from
    16, 60, 100, 8) - the strong weapons' ammo is then worth any detour unguarded and a dash in
    a fight; the old marks are CRITICAL, which breaks fights off for ammo however far.
  - E2M9 A: out of plasma and shells, the bot held short of three barons with the pistol for 20
    s - the rocket launcher, 534 off, lay beyond them; the chaingun at (-448,128) behind it was
    never taken. Done: of the items that go first (escapes, a first weapon), the soonest in hand
    counts the monsters inside the areas on the way there, the route's too, 100 units a point
    of health (`WayThrough`); in a fight four are looked at by route, not two.
  - E2M9 B: the soulsphere's pit (sector 0, 128 square, 48 down in a ring of slime 64 wide in
    the middle of an open room): the fight begun there stayed there - every step out was onto
    the slime - then a hold began in the pit, short of another piece of the same open room,
    cacodemons and barons coming from all sides (164 health down to 65). Done: a hold needs a
    narrow way into the area ahead (a door or lift, a narrow opening - `K_Area_OpenFloor`), and
    no fight or hold begins on an island (dry floor within 192 either way, slime round it); the
    route takes the player off it first, shooting on the way. Left for C4: where to stand in an
    open room (backing off to keep distance, edges and corners).
- **Episode 3 run-through** (the user, salt 443, E3M1 on):
  - E3M4 stuck at the bars to the yellow key: two sets of bars, sector 147 (opened by walk-over
    line 492) and sector 146 (opened by WR line 491, closed by WR line 703), with four lines
    meeting at (960,-1600) in front of them. After a detour past door 141 (shells, armour), the
    way back to the bars crossed 703 and shut 146 again; line 491 was then crossed while 146 was
    still closing, which the engine ignores (`EV_DoDoor` skips a sector already moving), counted
    as not working; the third time the line was used up and every goal behind the bars failed
    (without monsters it got through on the second try). Done: a route that crosses a
    walk-over line shutting a sector the route goes through further on (`K_Specials_LineShuts`:
    doors that close, crushing ceilings and floors; not a door the player opens by hand) is
    planned again with every crossing of that line costing 1e5 (`k_path.c`: SHUT_PENALTY), so
    the way back to the bars goes round by 491, 492 and 495; and a walk-over line crossed while
    its sector was still moving is crossed again once it stops, without counting as failed.
    Not done: a pass right by the point where the lines meet sets off all four in whatever order
    the engine finds them; routes cross lines at their portals' middles, which keeps clear of
    it (the waypoint corner cut of 24 leaves 4 to 16 units here).
- **Keeping tough monsters off** (the user, 2026-11-08: a baron fought point blank, not in an
  open space nor a cramped one, cornered the bot against a wall and clawed it to death; another,
  in a cramped place, it could hardly step aside from, and then a demon in its way killed it
  while the bot brought up the rocket launcher and the shotgun again at once; "a baron shot
  from a long way off, even with the shotgun, is easy" - stay away from barons, arch-viles, to
  some extent cacodemons, something gradual). Seen in the logs too: E3M3, running for shells
  at firepower CRITICAL, a fight with a baron begun and broken off eight times in 4 s, the run
  taking the bot into its claws (35, 25); E3M4, at 39 health, a fight with a demon 50 off broken
  off for health bonuses beside it, stuck on the demon; E3M3 and E3M9, the rocket launcher up
  for imps 650 to 800 off, or for the cyberdemon, and away again within a second or two for the
  shotgun or the pistol (E3M9, the user: the bullets gone on the cyberdemon and cacodemons with
  the pistol, the red key's room of hitscanners gone into with rockets only). Done (`k_combat.c`,
  folded into the fight's per-way score, `ChooseMove`):
  - Each kind keeps the player its own distance off when it can come at the player (`kind_t`:
    keep; 192 as before for the weak ones and lost souls): demons, spectres, cacodemons 256;
    hell knights, revenants, arachnotrons, pain elementals 320; barons, mancubi, arch-viles
    384; the Cyberdemon and the spider mastermind 512 - monsters fire less the further off,
    least past 264 with blows and 392 without (`P_CheckMissileRange`). The push is 2 for each
    192 nearer than that, so the tougher the kind, the further and harder.
  - Nearer than its own distance it presses the player: no leash while pressed, where the
    fight began moving along; each way scores more for the room on along it to back off further
    (out to 160), so a cornered player slips along the wall and round, not into the corner. No
    step in a fight crosses a walk-over line that does something. Logged: "backing off from the
    baron of hell, 184 units off - kept 384 off"; the console: "..., backing off".
  - Rockets: rated in a fight as if the player stood (it does not run at the target with them
    wanted; fired only as it really runs); wanted, or the only gun but the pistol against what
    they are for (tough or bunched), they keep the target 64 beyond where they stop, and no way
    goes toward it; kept in hand while it is too near for a moment, unless within 192; brought
    up only with room (the target 64 beyond, no other monster that can come at the player that
    near), never for one weak monster alone while another gun can fire.
  - A run for an item held for a room of monsters ahead stays held while the fight goes on; and
    no run for an item turns away from an awake monster within 96 (192 once fighting).
  - The target of a melee weapon (the chainsaw against what it is for, the berserk fist against
    zombiemen and imps) is not backed off from.
  Runs, salt 443, against the build before: E3M1-7, E3M9 and E1M8 finished 7 of 9 both (before:
  E3M6 and E3M9 died; after: E3M6 to the same crusher or floor, E3M9 later, 228 s against 216);
  E3M3 in 97 s against 197; E1M8's two barons killed in 26 s without a hit from them; the
  E3M9 cyberdemon fight with no pistol in it once the launcher was up. Doom II MAP01-06, 10,
  13, 15, 19: 5 of 10 both (MAP04 now, MAP06 before). Tried and dropped: no pistol against a
  monster with more than 300 left - with nothing to hurt the cyberdemon no fight began, so
  nothing kept the bot off it, and it walked its route in the cyberdemon's sight and died to
  the splash (E3M9, 103 s). Left: keeping off a monster with no weapon that hurts it (plan
  7.2: fight or avoid - get out of its sight); the dash for a weapon still flip-flops with
  fights (E3M3: 15 broken off for the shotgun in 15 s, a monster in and out of 128); the fight
  ending as a baron backed off from goes out of sight, the route then walking back at it.
- **Ammo kept for tough monsters, and fights it cannot win** (the user, 2026-11-08: ammo kept
  for the big monsters; "avoid what it can't hurt"; then, watching E3M9, barons fought in a
  cramped room with a bigger one nearby, and after the teleport among three cacodemons, a
  fight in place where the big entrance room was better). Done (`k_combat.c`, `k_items.c`,
  `k_brain.c`):
  - Tiers by spawn health: weak up to 150 (zombiemen to spectres), tough from 600 (mancubi,
    arch-viles, barons, the spider mastermind, the Cyberdemon), the rest between.
  - The reserve: while what the rocket launcher, plasma rifle and BFG held could do with the
    rockets and cells there are (0.8 of their damage a round) is no more than the health of
    the tough monsters alive in the level, nor than half of what as many as the player can
    carry could do, those weapons rate nothing against a weak monster while another gun can
    fire, the pistol too, nor against one between while another gun but the pistol can.
    Logged: "rockets and cells kept for the tough monsters left - ...", "... for anything
    again". Since 2026-11-27 rockets and cells are judged each on their own ("cells kept for
    the tough monsters left - ...").
  - Hopeless (7.3 point 3, fight or avoid): a monster that is not weak the guns held cannot
    kill - the rounds there are would not take half the health it has left (a quarter for
    the target of a fight on), or none would kill it within 60 s of firing on - each round
    counted from as far as a fight keeps the kind off (a projectile's 0.8, bullets and
    pellets as spread and range allow); never while invulnerable. It is no target. Awake and
    in sight within its kind's distance (128 more once kept off), it is kept off - a
    standoff, battle mode with nothing to shoot, the player facing it, backing off toward
    room and out of its sight, the route waiting - whether it can come at the player or
    shoots from where it stands (E3M8: the spider mastermind shot the bot dead beside a
    rocket); after 10 s of that in all it is passed for 10 s, the route going on, but kept
    off still within 96. Once met, the ammo and weapons that would kill it in time are
    running out (`K_Combat_Beats`): any detour, unguarded, a dash close by - but not worth
    leaving a fight for however far (Doom II MAP10: outgunned by the cyberdemon, every clip
    for the chaingun broke a fight off, six in 20 s). First tried at 1.1 times its health: a wounded
    cacodemon with a little less in hand was kept off, passed, and bit the bot from 81 to 21
    (E3M9). Logged: "the cyberdemon, 944 units off, is beyond what the player holds - 0 of
    its 4000 health in hand; not fought, kept off", "keeping off the ...", "passing the
    ...", "the ... can be fought now".
  - A gun too slow to kill one that is not weak in 60 s rates nothing against it (E2M8: the
    pistol brought up whenever the cyberdemon came too near for rockets, and put away as the
    player backed off); such a target is still fought - kept off - when nothing can fire at
    it for the moment.
  - Retreating to open floor (the user's E3M9 rooms): pressed by a monster 96 or more inside
    its kind's distance for half a second, off open floor (a wall within 128), the player
    retreats to the nearest cell's middle with no wall within 128, 128 further from what
    presses it, through open crossings within 768, the way and the spot never nearer to any
    awake monster than 128 (than now, if nearer: E3M5, a retreat from a demon past three imps,
    clawed and burned from 84 to 15); not from one that only bites, which keeps up with the
    run and bites it from behind (E3M5: a demon 74 off, from 100 to dead in 2 s; backing off,
    the player shoots it); the fight goes on, shooting on the way, a step that
    something flying would hit left to the fight's own move. Over there, once nothing
    presses for half a second, or after 4 s; not again for 3 s. Logged: "retreating from the
    baron of hell, 162 units off - to open floor at (113,3222), 328 units, round a corner",
    "retreat over after 1.1 s - on open floor"; the console: "..., retreating".
  - The dash for a weapon or ammo, stopped for a monster within 128, waits until none is
    within 384 or the fight begun is over (E3M3: 7 fights broken off and begun again in
    15 s).
  Runs, salt 443, against the build before: E3M1-7, E3M9, E1M8 7 of 9 both - E3M9 finished
  (265.7 s; dead at 228 s before), E3M4 dead (a baron at a doorway hold, 10 to 14 awake
  monsters round, no way out clear of them; finished before), E3M6 at the same crusher or
  floor; in the runs on the way E3M9 finished twice in five, E3M6 twice. E2M8 (not run
  before): the cyberdemon hopeless at the start, the rocket launcher fetched, the cyberdemon
  killed in two runs of five; in the others a door shut on the way to the launcher, or its
  rockets at close range. E3M8: dead to the spider mastermind (34.9 s, then 73 s). Doom II
  MAP01-06, 10, 13, 15, 19: 7 of 10 (5 before: MAP06 and MAP10 now finished, MAP10 with 122
  health; MAP13 alive to 120 s, 35 before, a pistol start among revenants and arachnotrons
  kept off as hopeless; MAP15 and MAP19 dead as before).
  Left: getting out of the sight of a monster that cannot come at the player but shoots, when
  it is no hopeless one (E3M9: a switch worked in the cyberdemon's sight, with rockets in
  hand, the cyberdemon left alone as one that cannot come; dead); choosing where to fight
  before a fight (the user, E3M9 after the teleport: to the big entrance room early, then the
  hitscanners one by one) - the retreat goes to open floor only once pressed; a hopeless
  monster on the way to a goal that needs it dead or past it is passed every 10 s, the route
  walking into it (E2M8, a door shut on the way to the rocket launcher); invulnerability
  planned for.
- **Monsters that shoot from where they stand, bosses, stacked detours** (the user, 2026-11-09:
  on with what was left open; not every fight is won, nor need be - most vanilla fights over a
  few salts, few stupid moves, no map-specific plans; then: E3M8's middle room and E1M8's
  soulsphere never gone for, one reason?). Done:
  - A hopeless monster in sight that is kept off and sees the player half a second is hidden
    from: a retreat to the nearest cell's middle out of its sight within 1024 through open
    crossings, the way clear of awake monsters (E3M8: the spider mastermind at 500 in an open
    arena shot the bot from 100 to dead in 3 s; the duck's cover had to be reached before the
    next burst, and none could). Logged: "hiding from the ...". Kept off for 3 s more once
    out of its sight, while it is near (Doom II MAP10: hidden round a corner, the route walked
    straight back at the cyberdemon, which had followed to 163 off; two rockets, dead).
  - The boss a level needs dead (KILL EVERY <kind> on the chain: `K_Combat_Needed`), met as
    hopeless, is fought with what there is once nothing that would beat it lies in reach to
    fetch (`k_item_t.beats`). Tried first: the KILL goal waiting while its boss was hopeless -
    E2M8 and E3M8 froze at the start (the user: "completely stuck"): items are looked for only
    while a route is followed, and the boss, never met, made nothing worth fetching.
  - An item whose way shut on the way pushes the fix (E2M8: a door shut behind the player
    going for the rocket launcher, given up for 30 s, the bot walked up to the cyberdemon).
  - A door that stays open (D1), gone through on the way to an item, is open for the way on
    from it (`K_Graph_AssumeOpen`; E3M8: the plasma rifle's room, four doors opened from
    outside and walk-over lines inside, read as shut in from within: no way on, so the rifle
    was never gone for - with it, rockets and cells come to about 4400 of the spider's 3000;
    with rockets alone 2160).
  - A weapon not held that beats a monster met is a first item, before the rest (E3M8: the
    plasma rifle passed, one rocket nearer at a time, all over the arena).
  - Stacked detours ("Detours are sticky", 1; the user, E1M8: the soulsphere behind the secret
    door by the stairs, passed 140 off while going for the first shotgun, one detour at a
    time): while an item is gone for, out of a fight, another goes on top of it whose extra way
    to it is no more than half its own reach and 1536 (the soulsphere: 1178, round by the
    stairs and a second at its door), through no fix, two items on the chain at the most; on
    top of one that goes first only health and armour (a box of bullets 1052 out of the way put
    the first shotgun off from 29 s to 52). A replacement for the one on that goes first, when
    refused, leaves the place to the best of these (the other shotgun had shut the soulsphere
    out). Logged: "added GET SOULSPHERE ... - 1178 units out of the way, on the way to GET
    SHOTGUN".
  - Stalls while creeping (the user, MAP03 played on from MAP01, salt 4: crept a bit before the
    blue key, then stood staring at it for seconds; found in 4 runs of 6, the build before too):
    - Walls to steer off are judged from the floor the player stands on (`K_Graph_ObstaclesNear`):
      on the edge of the stairs to the key, the box up on the first step (56), its centre over
      the floor below (32, the cell it plans from), the next riser (64) counted as a wall 32
      high touching the box, and every step toward it was taken off; at a run the momentum
      carried the player over, at creeping speed it stood until HOLD_MOST, 20 s.
    - A hold whose player comes no nearer to the spot for 2 s, out of a fight, is over and the
      route planned again (MAP03: a floor rose on the way creeping went, a step of 184; 10 s
      standing short of the spot).
    MAP03 then: no stall in six salts, 4 to 20 s sooner.
  The user's two rooms had two reasons: E3M8's a judging bug (the way out of the room judged
  by its doors as they are, shut, though they stay open once used), E1M8's the one-detour rule
  (and, in the fights on the stairs, only items worth breaking a fight off for being looked
  at - left so).
  A/B against the build before (the commit), salts 443, 71 and 7, Doom II MAP01-06, 10, 13,
  15, 19 and E3M1-9, E1M8, E2M8: 47 of 63 finished against 39 - MAP05 3 against 2, MAP10 2/1,
  E3M4 3/0, E3M5 3/2, E3M6 3/2, E3M9 2/1, E2M8 3/2, MAP06 2/2, E3M2 2/3 (out of ammo, a
  hopeless cacodemon passed 53 off, bitten); E3M8, MAP13, MAP15, MAP19 none either. No
  monsters 29/29. Tried and dropped on the way: a cacodemon or tougher that cannot come at the
  player but shoots at it fought as any (E3M9: the cyberdemon on a ledge rocketed the bot at a
  switch) - 39 of 63, MAP06 none of 3: its hell knights up on a ledge, passed before, were
  fought from below for 25 s, the ammo gone.
  Left: E3M8 (the spider mastermind fought with the plasma rifle now, but never killed); a
  hopeless monster passed while within reach of its blows; getting out of the sight of one
  that cannot come at the player but shoots, when it is no hopeless one.
- **Invulnerability, infighting, telefrags** (the user, 2026-11-10: low-hanging fruit - grab
  invulnerability for tough fights, a Cyberdemon or masses of monsters; leave infighting
  alone; telefrag a powerful monster stuck on a teleporter's landing spot, E4M2). Done
  (`k_combat.c`, `k_items.c`, `k_brain.c`):
  - Infighting: a monster whose target is another monster, alive, is no target (a shot
    would turn it on the player) - kept off still, as any. The engine leaves it on that one
    until one of them dies or something else hurts it, so leaving it is stable. Logged:
    "leaving the baron of hell alone, 300 units off - it fights the cacodemon".
  - A hard fight (`K_Combat_HardFight`): awake in sight within 1024, not infighting, a
    monster whose kind costs 50 or more (the Cyberdemon, the spider mastermind, the
    arch-vile) or a hopeless one, or monsters costing 80 in all; lasting 5 s after. An
    invulnerability sphere is worth nothing but then (it was 30 whenever cheap, and spent:
    MAP10 picked it up after the Cyberdemon fight); then it is worth 100, 1536 of detour
    whoever guards it, and in a fight a dash within 400 (urgent), run through monsters.
    Walked over on the way, it is picked up as any item (the user: no item avoidance).
  - Invulnerable with 4 s or more left, the player fights the target out to 1024, far and
    dodgeable or not, and begins no hold; rockets fire whatever the burst (as before).
  - Tried and dropped (E3M9, 0 of 3 against 3): the sphere worth leaving a fight for however
    far (escape) - a run of 2063 for it past the Cyberdemon, the bot's own rocket killed it on
    the way; a second sphere out of reach counted as one in reach and dropped every other
    detour, the boxes of rockets for the Cyberdemon and first weapons too ("GET SHOTGUN
    dropped - a hard fight, invulnerability goes first"); and keeping nothing off while
    invulnerable, closing in - 24 rockets took the Cyberdemon (4000, no splash) to half in
    the 30 s, and as it wore off the bot stood 190 from it and died to its rockets.
  - Telefrags (`GOAL_TELEFRAG`): a tough monster (spawn health 600 or more; the user: the
    middle tier only by chance) whose box a player landing on a teleporter's spot would
    overlap (`K_Combat_OnSpot`, as `PIT_StompThing`), the teleporter open to the player now
    and the way there ending by it, a way on from the spot to where the route goes - goes on
    top as a detour, within 512 of it; any length for the Cyberdemon, the spider mastermind
    and the arch-vile (the user: too big a threat). Looked for every second while a route is
    followed, in a fight too (a standoff with the very monster); never through a fix. The
    monster is left alone meanwhile - no target, not kept off nor hidden from, its area no
    hold's. Done on landing; with nothing tough on the spot for 1 s, it fails - 30 s before
    it is looked at again, then longer (the user: never replanning in a loop). Logged:
    "added TELEFRAG THE CYBERDEMON - on the landing spot of the teleporter (tag 13) at
    (-192,1728), ...", "TELEFRAG THE CYBERDEMON done - landed on the spot".
    The bot knows where every monster is, as an experienced player knows the map (the user).
  Tested with the tier lowered to any monster for a run: MAP17 (a cacodemon, 13.8 s, dead
  the tic it landed) and E4M6 (two imps); the misses were monsters that walked off the spot,
  then left alone for 30 s. E4M2 itself cannot be played yet (below: navigation).
  A/B against the build before (the commit), salts 443, 71 and 7, Doom II MAP01-06, 10, 13,
  15, 19 and E3M1-9, E1M8, E2M8: 46 of 63 finished against 45 - MAP06 3 against 2, E3M2 3/2,
  E3M4 3/2, MAP04 2/3 and E3M9 2/3 (both salt 443, the runs parting on the way: a zombieman
  left alone at 35 s as it turned on a shotgun guy, then a spectre 22 s later; the sphere
  not gone for before the Cyberdemon was seen, then a cacodemon two minutes later). E3M9
  salt 7: the sphere at 1:57, the Cyberdemon dead at 2:09. 220 infights left alone, all
  real (lost souls charging each other, zombiemen shooting each other).
- **The BFG's spray** (the user, 2026-11-10, Doom II MAP15: a ball fired at a baron in the
  tower room, then the bot turned for a pain elemental - which way the player faces does not
  matter for the tracers, the line of sight does). `A_BFGSpray` runs 16 tics after the ball
  bursts; its 40 tracers leave from the player, 45 degrees either way of the way the ball
  flew, out to 1024. Done (`k_combat.c`, BFG_HOLD): from the press (the ball leaves 30 tics
  later) to the spray, where the ball bursts - the monster it was fired at, the burst once it
  has - is kept in sight, within 40 degrees of its way and 960: a fight step losing it scores
  3 less, whatever the target now; a fight is begun or kept on meanwhile (the route waits),
  no retreat begun. The BFG is pressed only when ready, as rockets (held, `A_ReFire` fired
  a second ball with no aim held), and only with the ball's path clear by its radius, 13,
  either side (MAP10: through a window at the Cyberdemon, two balls burst on the frame 39
  and 55 off). Logged the tic before: "BFG spray next tic - the burst 168 units off, in
  sight; 3 monsters in its cone and sight". MAP10, MAP15, E3M3, E3M7 (salts 443, 71, 7):
  8 of 11 sprays with the burst in sight; of the rest, a ball that missed the Cyberdemon
  and one whose lost soul died first. Finishes as before (MAP10 salt 7, E3M3 and E3M7 all).
- **MAP15's tower room** (the user: fights it cannot win - run?): in all 12 runs the bot
  walks in at about 25 s (health LOW, 65, the BFG and yellow key there), the walk-over lines
  open the doors, a baron, pain elementals and their lost souls come, and it dies 8 to 40 s
  later, 10 times of 12 to lost souls. Falling back never happens: it wants a safe area
  (none inside, none awake seeing it, the way through no area with monsters), and with lost
  souls flying about there is none. And the way out is shut: the bot teleports in, and the
  stairs out (west, to x 416) are built by a switch beside the landing (line 634, special 127)
  - the user: better pressed before the fight than in it, or the escape planned through it.
  Done, both (`k_brain.c`):
  - Falling back through a fix (`FallBackWay`): with no safe area whose way is open now, one
    whose way one switch or walk-over line opens (no key, no barrel), the way to its nearest
    spot open now and through no area with monsters, on from there blocked only by what it
    fixes, within 1024 in all, its work counted 300; the fix pushed on the FALL BACK by its
    planning, worked as part of the run (the fight broken off, no item detour, not dropped as
    needless). Logged: "added FALL BACK TO ... units away through what blocks it".
  - A way back (`ConsiderWayBack`): brought somewhere by a teleporter, with monsters about
    (alive, awake or not, seen or not, within 1024, worth 30 or more - two cacodemons), the
    player looks at the way back to the cell it stood on before; blocked by what a switch or
    walk-over line fixes and keeps fixed (no key, no lift, no door that shuts again), its
    nearest spot within 512, it is worked first - once no awake monster is in sight, within
    10 s of getting there, out of a fight, following a route; no item detour meanwhile
    (MAP15 salt 71: the switch added on landing went the next tic with the BFG, dropped for
    health). Logged: "the way back to (160,-2472), where the player stood before, is blocked
    by a step 128 units high at line 618 - opened first: added USE TRIGGER for sector 238
    (tag 14)". First built for drops too, any fix, monsters or not: on MAP04 the bot, dropped
    into a room, went back to press open the bars it had come over; on MAP03, teleported, it
    crossed a walk-over line beside the landing that lowered a lift, which carried it back
    where it came from (16 s, no monsters); MAP22 and MAP24 without monsters opened doors
    behind them (MAP22 4.5 s).
  - Lost souls stop rockets only when they could charge the player: awake, in sight, not
    fighting another (the user, MAP15: out of bullets and shells, the rocket launcher just
    picked up, souls all about charging each other, the bot stood looking at a shotgun guy
    302 off with nothing it would fire, shot from 76 to 26; the bare fist is no answer with
    the launcher loaded).
  MAP15, six salts: the stairs switch pressed on landing in all; dead at 34 to 156 s (44
  kills at the most), 34 to 60 s before; two falls back, one through a switch. Falling back
  through a fix takes no gap fix, nor one whose sector moves already (MAP04 salt 71: a gap
  narrowing the way, its sector on its way; the fix done at once, the way still shut, the
  fall back waited a second with the fight broken off, failed, and the bot died at 38 s).
  Side by side with 694c7d4c (Doom II 01-06, 10, 13, 15, 19; E3M1-9, E1M8, E2M8; salts 443,
  71, 7; 63 runs a build): 44 against 44, then 44 against 45, the rest noise checked run
  against run; MAP15 finished in each (240 s, 230 s - never before), E3M9 1 and 2 of 3 (0
  of 3 before); no-monster set 29 of 29 on both, no time lost. Left: MAP05 salt 71 dies at
  143 s to an imp marked "cannot come at the player" while it claws from 41 off (as on
  E3M6).
- **Rockets and cells kept, in a fight that needs them** (the user, E3M9: teleported among
  three cacodemons, 40 cells ready in the plasma rifle, the bot brought up the shotgun - the
  cells kept for the barons, 720 of damage against their 4000 of health). Done: the reserve
  is waived while the player is beset by monsters between the tiers (cacodemons, revenants,
  hell knights, pain elementals, arachnotrons) - awake in sight within 512, not fighting
  another, costing 30 or more in all (two cacodemons) - and 2 s after; against the weak ones
  among them too (kept from those, the plasma rifle and the shotgun swapped every 2 s
  between the cacodemons and the shotgun guys). Logged: "rockets and cells for this fight -
  30 health's worth of monsters between the tiers on the player". First built for any hard
  fight too: on MAP10 the Cyberdemon about made every fight a hard one, and the BFG came up
  for a zombieman 672 off and an imp 624 off; the Cyberdemon won all three runs, against one
  of three before.
- **Imps in a pit, holds in a crossfire** (the user, E3M6 "the bot just stayed still and
  tried to shoot too many enemies"; Doom II MAP05 salt 71). Two deaths, one cause each:
  - MAP05 at 143 s: imps in a pit (sector 128, floor 96) below the bridge the bot jumps from
    (sector 126, floor 184). Judged by the straight line they cannot come at the player (a
    step of 88), so each got two shots on the way and was left alone 10 s; but vanilla's
    blows reach any height, and at the edge they clawed the bot from 41 units, where the
    autoaim cannot find them. Stepping away (BLOW_SAFE) and back to the jump, again and
    again, 87 health to 0. E3M6 salt 7 died the same way at 232 s, an imp below the
    platform at (-498,-915) clawing from 52.
    Done (`k_combat.c`), two ways:
    - `WayClear`: stopped on the straight line by a step, a ledge or bars - no wall, no shut
      sector - so near the player that its blows reach it from there (BLOW_RANGE 60, centre
      to centre: `P_CheckMeleeRange`, no height), a monster that has blows can come at it.
      Every imp in the pit, as the bot stands at its edge, not just the one that clawed.
    - `Strike`: a monster whose blow hurts the player (no projectile, no bullet, from within
      BLOW_REACH) can come at it for 30 s, whatever the straight line says. Logged when it
      had been judged one that cannot: "the imp's blow reached the player from 43 units off
      - it can come at the player after all, for 30 s". Alone it was not enough: on MAP05
      the struck imp was fought, the three beside it still left alone after two shots each,
      and the bot died the same way at the same tic.
    - Stepped away from before it claws (`BlowFrom`): out of a fight, an awake monster in
      sight within 96 whose blows would reach the player (`WayClear`) and the shots cannot
      find is stepped away from to 160, as one that has clawed. With the two above only, the
      imps were fought from further off as the shots found them, each fight over in a
      second as they went under the edge, and the route took the bot back to the edge to be
      clawed (dead 7 s later than before, four more kills). Once begun, the step away keeps
      to that monster while it is within 160 and the shots cannot find it (MAP06: a spectre
      in and out of sight below a ledge began and ended it ten times in 0.7 s). Logged:
      "stepping away from the imp at (32,296), 90 units off - its blows would reach the
      player where the shots cannot find it; the route waits". MAP05 salt 71 then finished
      (221 s; 3 of 3 against 2 of 3), as did MAP03 in all three.
  - E3M6 salt 7: held 16.5 s short of area 39 (three monsters asleep inside), the bot stood
    sidestepping fireballs from imps on the floor below and a cacodemon's from beyond -
    waiting brings only those inside that can come. Done (HOLD_FIRE): three hits or
    sidesteps while holding from monsters that cannot come at the player, or in another area
    than the one held and the player's own (not in a door or lift: those coming out are),
    end the hold, the area not held off from again for 20 s. Those that cannot come count
    wherever they are: in a later run of the same salt the imps in the pit below were inside
    area 39, and the bot held 16.1 s again.
  Side by side with 7ba26699 (Doom II 01-06, 10, 13, 15, 19; E3M1-9, E1M8, E2M8; salts 443,
  71, 7), two rounds: 44 against 45, then 43 against 47 (87 of 126 against 92). The new
  rules decided MAP19 salt 443 (finished, 331 s, never before), E3M6 salt 71 (stepped back
  from a spectre at a door that bit head for 40) and MAP05 (3 of 3 in the targeted runs);
  MAP06 salt 443 died (stepped back from a spectre below the ledge it landed on, then a
  close fight with it and lost souls); the other differences parted before any new rule,
  a unit or two of drift. No-monster set 29 of 29 on both, within 4 s. The sidestep's monster comes from `k_threathit_t.by` (a projectile's shooter), each
    projectile counted once (`k_threathit_t.mo`: one fireball started up to four sidesteps
    within a tic or two). Logged: "on into area 116 after holding 6.6 s - under fire from
    monsters waiting does not bring (outside it, or that cannot come)".
- **Lines crossed in a fight** (the user, 2026-11-16, E2M1 in demo mode: teleported to the
  plasma rifle, the bot stood on the small landing pad while dodging cacodemon balls, and took
  two it had seen coming). The pad (sector 4, 64 by 64) has walls on two sides and teleport
  lines (97, tag 10) facing out on the other two; every step off it crossed one, and no fight
  step crosses a walk-over line that does something (`Trips`) - though a teleporter works only
  from its front (`EV_Teleport`), and off the pad was its back. Done (`k_combat.c`,
  `K_Specials_CrossHarmless`): a step may cross a walk-over line that changes nothing for good -
  a teleporter from behind; one for monsters only (125, 126); the lighting lines (12, 13, 17,
  35, 104, 79, 80, 81); and (the user: lowering a lift that comes back is fine to survive) the
  WR lifts and doors that go back by themselves, the line left to work again (88, 120; 90,
  105). Not their W1 kin (10, 121, 4, 108): the line used up, the way could stay shut. And the
  sidesteps out of projectiles' way and the steps away from blows, out of a fight too, now
  cross no trip either (before, only fight steps were held: a sidestep over a teleport line's
  front would have sent the player away) - but a step away from a barrel about to go off.
  **Back again, 2026-11-24** (my overlay replay of E2M1 the user watched, salt 3094939109: three
  cacodemon balls seen coming and taken on the same pad, 54 health, "foreseen, every way cost
  more"; then dropped the plasma rifle for health and never went back). Not the trips: the
  E4M3 fix of 2026-11-22 (`TeleportsAt`, k_graph.c) keeps a live teleport line off like a wall
  for a point in front of it, in `K_Graph_Clearance` too - and that is the fight's `Steppable`
  (sidesteps, steps away from blows, `MovePath` for fight moves). The pad's lines face out, so
  every point just off it read 6 to 10 units from a wall (needs 17): the bot could shuffle 16
  units on the pad and no more. Done: `K_Graph_StepClearance(at, reach, from)` - a teleport line
  the player stands just behind (within `TELEPORT_BEHIND`, 64: anywhere on a 64-wide pad) is no
  wall to its steps; crossing back from the front stays `Trips`'. Routes keep the band
  (`K_Graph_Clearance`, nav's `AvoidWalls` unchanged). E2M1 explorer, 3 salts against HEAD:
  projectile damage 40, 48, 69 against 4, 0, 49, no hit left on a pad, the plasma rifle taken in
  3 runs against 2, finished 168, 158, 168 s against 187, 213, 172 (one run left a secret,
  judged not worth it in the sweep, its run parted at the first pad fight). E4M3 (whose fix
  this was) the same to the tic on both, 3 salts.
- **Goals going round in a loop** (Doom II MAP15 salt 7, 2026-11-16: the log filled with
  4842 pairs of lines in 13 minutes). Fallen back through a teleporter at 10 health, the bot
  had USE TRIGGER for sector 85 (switch 594) under GET MEDIKIT. Planned, the switch's route was
  blocked by a step and a red door further on: GET RED KEY pushed. Then `DropNeedless` found
  an open way to the switch and dropped the key; planned, the key again. The two saw different
  routes: `BlockCost` charges a crossing as fixable only while its fix may go on the stack
  (`Allowed`), and with GET RED KEY on it the red door cost as one nothing fixes (1e8); at 10
  health an open way over floors that hurt (1e5 a point) came cheaper than that, though not
  than the door as a fix (1e6). Done (`k_brain.c`): `DropNeedless` looks at each goal with the
  stack as it would be once those above it are gone, as it is planned then. And (the user:
  whatever the cause, break a loop) `BreakLoop`: a goal planned 20 times within 5 s
  (`LOOP_PLANS`, `LOOP_TICS`; a wait for moving sectors plans once a second) fails, not pushed
  again for 30 s, then longer, so the goal below looks for another way. GO TO EXIT never fails:
  WANDER TO a spot 256 to 1024 off by an open route through no floor that hurts, picked at
  random (salt), and plan again from there; with none, wait 5 s.
- **Lifts and doors that go back, passed before they do** (the user, 2026-11-16, E3M9 salt 71:
  "no way to exit, gap narrower" for two minutes; the same on MAP06 with a door after a
  medikit detour). Lift 147 (sector 27) was lowered three times in 9 s: a cacodemon fought,
  then held short of, then a box of rockets gone for, each while it went back up. The third
  use used the switch up (`MAX_TRIGGERS`, for 30 s), the other switch (146) was on the far
  side, and every goal behind it failed, backing off 30, 60, 120, 240 s. Done (`k_brain.c`,
  `PASS_TICS`): once the line of a lift or a door that closes again (`FixPasses`) is worked
  and its crossing opens, until it goes back, 10 s at most (riding the mover, the whole 10 s;
  ended early only when the route no longer goes through the crossing), no item is gone for
  but health at CRITICAL; and a window a fight or a hold took counts neither as a use of the
  line nor, within 10 s, as the way shut on the goal going through (`MAX_SHUT`): the player had
  no fair try, and works the line again. Logged: "passing the lift (sector 27) before it goes
  back", and "missed the lift ... - it went back" when the player is not past it (off the
  mover, in a route cell after the crossing). Lift 27 is a strip 8 deep: past it, the bot
  fought the cacodemon and retreated from it back over the lift still down. Tried and dropped:
  combat run as for an item the while (`K_Combat_Escape`: no fight begun but with blows near,
  shooting on the way, no hold) - it also broke off keeping off the Cyberdemon, and E3M9 died
  3 runs of 3 by lift 27, under its rockets (head finished 2).
- **The invulnerability sphere against a boss** (the user, 2026-11-16, Doom II MAP10: why is the
  sphere not picked up for the Cyberdemon? It teleports between two rooms after the player, the
  sphere in one of them; and what of one sphere and two bosses?). The sphere at (-1152,-1696)
  was worth something only in a hard fight, and then in a fight only a dash, 400 out of the way
  at most; out of a fight a detour, charged for the monsters in the areas on its way - the
  Cyberdemon among them. Taken in 1 run of 6 (182 and 328 out of the way, out of a fight); in
  the others the bot met the Cyberdemon by the windows some 700 from it, kept off and hid from
  it, and died (salt 443: 130 off it at the door at line 715, dead 5 s later). Done (the user:
  run for it more eagerly when the boss is on the player, then chase the boss while it lasts):
  - A boss on the player (`K_Combat_Boss`): a Cyberdemon, spider mastermind or arch-vile awake
    in sight within 1024, not fighting another, or one that hurt the player, within 15 s (at
    5 s a run of 2110 was given up half way, the Cyberdemon teleported out of sight).
  - Then the sphere is a run out of the fight (`k_items.c`: escape), its way there (not the
    detour) within 4096 whatever is on it (`SPHERE_RUN`: by the windows where the bot meets the
    Cyberdemon, the nearer sphere is 3412 off by route; its 30 s begin when it is picked up),
    before any other item (`SphereRun`): one gone for is dropped for it, none gone for over it,
    and it is weighed before even those that go first. Combat runs, shooting on the way. A
    sphere with no open way there that short is not looked at for 30 s (first try: the sphere was
    not among the few items weighed - two nearer boxes of shells were - yet the item gone for was
    dropped for it every second, MAP11's shells for 15 s, MAP10's health at 14).
  - Invulnerable for 8 s more at least (`CHASE_LEFT`): a boss is the target before any other,
    never kept off, each fight step scoring as it goes toward it while further than 128 - no
    leash, no rocket room, no other monster's sight counted. Out of sight, CHASE THE <kind>
    (`ConsiderChase`): a KILL EVERY <kind> on top, to where each one is; no item nor fall back
    meanwhile; only while one is within 1536 by route (`CHASE_REACH`; MAP10 salt 7: the
    Cyberdemon teleported to the other room, 3062 off, and the bot spent 16 s of the 22 running
    after it). With less left the chase is over, and a hopeless monster is hopeless again
    (`Hopeless`, before at 2 s left): kept off and hidden from in time (E3M9 before: closing in
    all the while, the bot stood 190 from the Cyberdemon as it wore off, and died).
  - Two bosses and one sphere: whichever is on the player brings the run; the chase goes after
    the nearer of that kind, and combat after any boss in sight.
- **A gap only a boss's death opens** (E4M6, 2026-11-17, both builds, every run that got
  there: GO TO EXIT idled for minutes, "a gap narrower than the player at (1620,-456)"). The
  bars before the exit (sectors 37, 38, 39, 41, tag 666) open as the last Cyberdemon dies, or by
  switch 1331 - in a closet (sector 25) whose door (26) opens from inside only (line 1337; the
  face toward the room, line 1336, has no special). Each bar's USE TRIGGER was tried and failed
  ("only 0 units of headroom at line 1336"), and then nothing: for a gap too narrow, the bosses
  were looked for only among the sectors either side of it, never those narrowing it. Done:
  with no line to work for any of them, the boss whose death opens one (`BossOpens`) - at a
  crossing and within a cell. E4M6, nine salts: three reached the bars, each pushed KILL EVERY
  CYBERDEMON once the four triggers failed, stocked up (medikits, rockets, bullets: "can be
  fought now - 2324 of its 4000 in hand") and went for it - and died in 1 to 15 s, met 200 off
  through the door with the chaingun up, a rocket for 95 to 100. The other six died before. Never
  finished, and the Cyberdemon never killed, in 19 logs so far: the fight is next. Its sphere
  (thing 78, in the pit at (1328,-464), floor -200, left through a tunnel 64 high) was never
  gone for; the one in the Cyberdemon's room is for skills 1 and 2 only. E1M8, E4M8, MAP07 as
  before.
  - The pit sphere is out of reach: five pillars 16 square, 48 above the pit floor, fence its
    corner off with gaps of 16 to 24 (the route to it: "a gap narrower than the player at
    (1216,-536)"). Tried and dropped: the boss on the KILL goal making the sphere worth a run
    before the meeting - no vanilla map has such a boss and a sphere to reach (E1M8, E2M8,
    E3M8, E4M8, MAP07 have none).
- **The Cyberdemon fought from cover** (the user, 2026-11-17, E4M6: died fighting it with the
  shotgun or chaingun, its rockets landing in the face while dodging on the stairs; asked: peek
  from cover). The fight there: held at the door of its room, "letting them come", on three
  steps of 16 with a strip 48 deep and a drop into lava (special 5) behind; it came to 190 to
  280 off, inside where rockets are held back, so the chaingun; backing off, kept 512 off, went
  nowhere; the rockets that killed were seen 0.2 s before. Done: its next rocket is a blow to
  duck from (`DuckThreat`, as the arch-vile's flame): the first 6 tics after its volley begins,
  the next two 24 apart, landing a flight later at 20 a tic; out of its sight before it lands,
  and the fight brings the player back into sight to fire. Only for one that is fought: not
  one left alone as hopeless (hidden from instead: E2M8 with the pistol, six ducks in 6 s cut
  the hide short and the bot died at 20 s), not in a retreat, not while invulnerable till it
  lands.
- **Run past a boss** (the user, E2M8: with the pistol only, the bot would not leave the room
  for the rocket launcher with the Cyberdemon roaming outside, then crept straight into it and
  took a rocket in the face). The rocket launcher's way went through the Cyberdemon's area:
  held short of it ("letting them come"), the run "fought for, not run for" (k_brain.c:
  `UpdateEscape`), and with nothing worth fighting, crept in at 3 a tic. Done: monsters left
  alone as hopeless are no risk for holding (`AreaRisk`): no hold, no creep, and a run for an
  item through their area is a run past them (an escape: shooting on the way, nothing kept
  off). E2M8, four salts: the rocket launcher in all at 17 to 24 s (head: three, at 27 to 35);
  with the duck, of 15 runs head finished 5, new 6 (E2M8 3 and 3, MAP10 1 and 2, E3M9 1 and
  1, E4M6 none).
  Left: a boss that is fought is still held for - E2M8 salt 13 and E4M6 met it 133 to 184 off
  at the hold, no cover in time, dead. Tried and dropped: no hold for the Cyberdemon and the
  spider mastermind, fought or not (three samples, E2M8, E3M8, E3M9, E4M6, E4M8, MAP10, nine
  salts in all): the Cyberdemon maps 8 finished against 4 with the run past it too, 4 against 5
  with the hold alone; E4M6 none either way - the door is the only sight into the
  Cyberdemon's room, held for or walked up to, met 130 to 250 off; E3M8 died sooner in 4 salts
  of 6 (31 to 51 s against 68 to 93): the hold had kept the bot out of the spider
  mastermind's open arena, and runs for single rockets in its sight, with no duck on a run,
  killed it. E4M6 wants a fight from where rockets reach it, not a hold rule.
- **A boss fought from a firing spot** (the user, 2026-11-17: clear episode 4; E4M6 - the KILL
  goal's route led up to the Cyberdemon, met at its door 130 to 250 off). Done: a Cyberdemon
  or a spider mastermind the level needs dead, none of them hopeless, is gone for at a spot 512,
  576 or 640 from it (`FireSpots`), in 24 directions, on floor the player stands on that does
  not hurt, a radiation suit or not (the user: the first try, out to 768 and the suit on, picked
  a spot down in E4M6's nukage pit, far off for the rockets; a dry ledge over it was better),
  the boss in sight from the gun; the 16 nearest the player planned to, the nearest by route
  gone to. There the player stays while combat fights it ("fighting it from the spot"); a new
  spot once it has moved 256, or after 3 s out of a fight. With no open way to any spot, or none
  that sees it, the boss itself, until it moves. Combat fights that boss as far as it targets
  (1024; `FoughtFar`): no fight left for nearer than 512, none left alone across a large room,
  fought as any though it may not come at the player (E4M6: "left alone for 10 s - it cannot
  come at the player"). Hopeless, it is gone for itself as before - kept off, passed, what
  beats it fetched (first try: from spot after spot in its sight, no fight there, the spider
  mastermind shot the bot dead in E4M8's four salts, head finishing all four).
  E4M6 salt 13: finished for the first time - the Cyberdemon fought from spots 500 to 1000
  off with rockets (4000 down to 3185), then out of ammo and gone for itself while the
  BFG was fetched; at 190 to 210 off, ducking its volleys between BFG shots, dead at 7:47.5.
  Two samples of four salts, E2M8, E3M8, E4M6, E4M8: head finished 7 of 32, new 8 (E2M8 5
  and 6, E3M8 1 and 0, E4M6 0 and 1, E4M8 1 and 1) - within the noise (E4M8's head finished
  four of four in one batch, none in the next); a new spot for want of a fight 0 or 1 times a
  run, no churn.
- **E2M9 and the arsenal carried on** (the user, 2026-11-17: an Episode 2 run from E2M1, four
  deaths on E2M9; "as a human I would do things pretty much 100% differently on this map" -
  loot without waking the barons, run for the cacodemons' room and its ammo, set them on each
  other; but the bot "is still not very greedy" with ammo). Found:
  - E2M9 is begun with what E2M1 to E2M5 left: the user's run brought 0 bullets, 42 shells, 0
    cells and 2 rockets (no launcher) to four barons (4000 health) and ten cacodemons (4000) -
    E2M2 to E2M5 have a rocket launcher, about 36 rockets and 440 cells lying at skill 3.
  - Looting first cannot be done there: the barons face the start and wake on load. Running for
    the other room and infighting need the whole map: left out.
  - From the E2M9 save, 13 salts: the bot opened door 86 at 26 to 33 s with barons alive in 5,
    for the switch or an item beyond it, and died in 4 of them; after the barons, low on ammo,
    the cacodemons came through the narrow way to the hub, and the run for the shells behind
    them stalled - kept off as hopeless at 90 units, broken off for the run, kept off again for
    30 to 40 s, the route growing from 681 to 1371 (salt 13). Left: no door into a monster room
    while monsters awake behind are on the player.
  - The chainsaw against cacodemons and pain elementals the guns fall short of: done (commit
    "The chainsaw against cacodemons...").
- **A sweep before the exit** (the user: not the detours changed, but a guess just before
  leaving whether too much was left lying - then even the longest detours, for cells and
  rockets, armour - or "nah, we probably have enough for the next level"; limits generous, 5
  minutes and about 16000). Done (`k_brain.c`: `UpdateSweep`; `k_items.c`: `Swept`):
  once a level, GO TO EXIT the only goal and the way left to the exit 1024 or less, while the
  arsenal goes on (not an episode's last level, not -nomonsters), if anything lying about is
  worth it, the level is swept: health, armour better than worn, ammo of a type below half the
  most the player may carry (rockets without the launcher too), a weapon not held or one whose
  ammo is short, a backpack - 1000 units of detour a point of worth with those beside it, up to
  16000, less the more it is guarded, none from 20 health at risk; ammo and weapons are worth
  something then with every monster dead too. Over once nothing is left worth it, or after 5
  minutes; the route to the exit goes on meanwhile. Logged: "about to leave - 15 items lying
  about worth taking on to the next level, swept for", the arsenal at each level's start and
  before and after a sweep.
  Episode 2 from E2M1, salts 443, 71, 7 and 13, 25 minutes, head (the arsenal logged) against
  new: E2M9 begun with 206 to 315 bullets, 34 to 68 shells, 0 to 20 cells, 1 to 5 rockets
  (head 0 to 292, 21 to 49, 0 to 2, 1 to 2); E2M7 with 97, 99 and 100 shells and 20 to 36
  rockets (head 16 to 63 and 8 to 10). E2M9 cleared in all 8, deaths 3 and 3. Slower: E2M2 by
  about 50 s, E2M6 by 100 to 200 s (a sweep of 3.5 minutes); E2M4 faster (more ammo). Deaths
  elsewhere: new once on E2M2 (a floor that hurts) and on E2M7 (an imp).
- **Items touched from the floors around** (the user, E2M2: the blue armour at (112,368), in a
  recess 32 high, ignored in every sweep with the bot right by it, at 70 armour): its only
  spot was where it lies, which the route cannot reach; the engine picks it up from the floor
  beside it. Done, as for keys on a ledge: an item's spots on the floors around that touch it
  (`K_Graph_PickupSpotsOff`, up to 4) count too - its detour from the best of them
  (`ItemSpotDetour`), and the goal goes for any (the route picks). E2M2 from a pistol start,
  salts 443 and 13: picked up at 59.5 and 94.0 s ("1 of 2 reachable").
- **Items near crowded out by the ammo running out** (the user, E2M2: a green armour on the
  floor, the bot running close by it at 0 armour, never gone for). The two items looked at by
  route each second are the best by reach over distance; with firepower LOW the shells pay any
  detour (reach 1e6), so shells 2000 off scored 480 and the armour 240 off, unguarded, reach
  1024, scored 3 - the looks all went to shells that then had no way there. Done: ranked as if
  none paid more than 3000 (`RANK_REACH`); which of those that fit is gone for is unchanged.
  Salts 443 and 13: the green armour gone for at 4.9 and 5.3 s, 544 out of the way.
- **Paused, Karp's picture of the level stood still too** (the user, 2026-11-17: paused to write
  a note, the cell pack on E2M2 "picked up" 3600 units off): K_Ticker ran every tic while
  leveltime did not, and the item list took every item for a new one each tic. Done (commit
  "Karp doesn't update internal state when game is paused"): the updates run only as leveltime
  moves. A 10 s pause: 44 items listed against 14004 before; a run with no pause the same line
  for line.
- **Episode 2, a second run** (the user, 2026-11-17: E2 cleared, "a very good player driving the
  Doomguy"; the TODO from it, the user's order: "a reserve of the strong ammo even if no boss
  on the map, the shotgun and the chaingun for easier enemies unless under pressure", then
  the Cyberdemon, and on the way the chainsaw and the plasma rifle). Done (2026-11-18):
  - Rockets and cells kept for the levels ahead (`k_combat.c`: `CARRY_DAMAGE`, `KeptFrom`,
    `UnderPressure`; `K_Condition_ArsenalGoesOn`, moved from `k_brain.c`): up to 2000 of their
    damage while the arsenal goes on, kept from all but the tough while the shotgun or the
    chaingun has twice its low mark, unless beset, crowded (40 of cost on the player) or health
    CRITICAL. E2M2 on from a pistol start, salts 11 and 22: cells at E2M3's end 111 and 94
    (head 8 and 0). From the weak ones (spawn health 150 or less) all of them are kept, however
    many (2026-11-20, the user's E3M3: 120 cells, the plasma rifle brought up for a demon and
    kept on for the imps, spent down to the 2000). Since 2026-11-27 12 rockets and 120 cells,
    each on its own (`CARRY_ROCKETS`, `CARRY_CELLS`; 7.8, "Rockets and cells, for later").
  - The Cyberdemon: no hold short of an area with a boss inside, nor creeping toward it
    (`BossInside`, in `UnsafeAhead`) - so no "fought for, not run for" there either, the run
    for health goes on; the miss counter allows for shots still in the air (`InFlight`: plasma
    at 450 off gave up after the fifth ball, before the first landed); no rocket pressed while
    ducking, with a duck due within its 8-tic lead, retreating, dodging or running for an
    item, none on the way or near when one blast could kill, and no fight broken off for a run
    while the player's rocket flies (`RocketFlying`). From the user's E2M8 save, 12 salts:
    finished 8 and 8 (head and new), holds 7 and 0, creeps 4 and 0, own blasts 5 and 2, "the
    cyberdemon seems out of reach" 25 and 1.
    Tried and left out: cover from its rockets with the whole player hidden and the wall a
    rocket would meet 192 off (deep spots meant long runs in the open, hit for 93 and 101;
    hits while ducking were 3 in 142 ducks anyway, the damage taken in close fights); and an
    item dropped when its way went into a boss's area (the bot went back for the boss at low
    health).
  - Melee reach to the monster's middle (the engine meets a thing at its corner-to-corner line,
    through the middle): the chainsaw swung only within 64 of it, the player pushed in until
    then (a cacodemon was sawn at from 95, hit only within about 64; the push stopped at 79).
  - The plasma rifle held mid-burst (`PLASMA_HOLD`): let go as a shot ends, it waits 20 tics.
    E2M9 from a pistol start, 7 runs: bursts broken with a target only 1 to 4 times a run,
    mostly at a change of target; the hold changed one ball.
  Episode 2 from E2M1, salts 443, 71, 7 and 13, 25 minutes, head against new: deaths 4 and 1
  (head: E2M9 three times, E2M7 once by its own rocket; new: E2M9 once); E2M9 begun with 0, 0,
  0 and 20 cells and 1 to 8 rockets (new 55 to 98 cells, 4 to 8 rockets); head reached E2M7 in
  all four, new E2M7 once, E2M8 twice, and finished the episode once (E2M8 in 61.7 s).
  Left: E2M8's start - the Cyberdemon met in the corridor out of the start room, the way to a
  spot 512 from it going past it (3 of 12 runs dead there by 18 s, head 1).
- **Which exit, and an explorer** (the user, 2026-11-18: "a flag to indicate which exit the bot
  should take ... if one exit is not reachable for a long time, bot should fall back to
  different one"; "an attitude ... explorer - bot tries to visit as many places as possible,
  getting all secret areas, grab all powerups and weapons (even if not strictly needed) ... not
  strict, because sometimes there are decoy powerups or secret sectors which are not reachable";
  "natural exploration while the bot runs through the level ... before exit we already have a
  sweep"). Done (`k_brain.c`, `k_items.c`, `k_path.c`, `karp.c`):
  - `-karpexit default|random|secret|normal`: GO TO EXIT goes for exits of the kind wanted only
    (an exit floor is a normal one), drawn for each level for random; a map without one is left
    by any. No route crosses a walk-over exit of the other kind (`K_Path_SetKeepOff`: a line is
    crossed only by a route whose goal lies within 48 of it). Any exit, for the rest of the
    level, after 30 s in all with no way to the one wanted and nothing to fix, or 3 minutes with
    no progress (no fix on the way done, the way left never 64 shorter than its best), counted
    out of fights, detours and the sweep. E1M3 and E2M5, secret: the secret exit (E1M3 in 107 s,
    not 157); normal and default: the normal one. E4M2 dies in the nukage pit at 10 s either way
    (navigation, left for later), so the fallback was not seen in a run.
  - `-karpattitude explorer`: places off the way gone to as items are - an area not visited yet
    (no door or lift, 4096 of floor, not mostly one that hurts) within 2048 of detour, a secret
    not found yet (special 9) within 4096; out of fights, health OK, ammo not LOW, no boss on the
    player, never into a live Cyberdemon's or spider mastermind's area; on top of an item gone
    for (not one that goes first) at half that (E1M2: items one after another, places looked at
    8 times in 90 s). One with no way there is set aside a minute, given up after three. Every
    power-up and weapon the player would pick up is worth 10 and a 1536 detour (the
    invulnerability sphere only in the sweep). No walk-over exit crossed but the one gone for.
    The sweep is on every level, begun once GO TO EXIT is all that is left with a way, for the
    places not seen too, any way off, the nearest first (on top of an item gone for still at
    half the reach: 2026-11-21, the Episode 1 run), 30 s of doors and lifts allowed; looked
    for every tic within 256 of the exit; over when nothing is left, after 15 minutes, or with
    nothing new reached for 2 minutes. E1M2 from a pistol start: 254 s (default 74), kills 40 of
    41 (20), items 29 of 42 (2), secrets 5 of 6 (1), 42 of 71 areas; the 30 given up lie behind
    doors a switch opens elsewhere, or a key.
  - Logged for every run: a secret found ("2 of 6"), and at the level's end kills, items and
    secrets as the intermission counts them.
  - On the way: falling back never to an area whose floor hurts, nor over one (E1M3, explorer:
    fallen back into a nukage pit, a step of 120 out, the bot burned).
  - And teleported where the route did not lead a second time on the way to one goal, nav fails
    (`k_nav.c`: `STRAY_TELEPORTS`), and the goal gives way (the user, the E1 regression: "the
    bots on E1M5 run in circles"). For a health bonus at (-896,1504) by the star-shaped pad of
    lines 787 to 796 (WR teleports, front sector 55), the route ran past the star's tip at
    (-848,1464), where it meets the room's edge, the player crossed a line of it and landed near
    the start; planned again from there, up lift 48 and past the tip again - 42 teleports in 9
    minutes with salt 71, 16 in 5 with 443 (head the same). Left: the route along a teleport
    line's front at a hair's breadth (the MAP06 to-and-fro may be the same).
  - And an item or key got to in the air (the user, E3 demo, explorer: "the bot got stuck at
    E3M3, mid level, no visible reason - the bot stands still"): dropping 48 into the alcove of
    the cell pack at (-592,304), nav reached its spot falling, stopped dead there and was done;
    the brain waited for the pick-up on landing, but the engine touches things only as the
    player moves across (P_TryMove) - landed on it straight down, the bot stood on the cell pack
    for good, nothing logged. Now, landed with it still there, a step aside (`StepOff`, 32 units,
    a spot the player fits at with a way back): the first step touches it (the user's seed,
    180696880: picked up 0.3 s after landing).
  - And a jump across a door's slot (the user, E3 demo, explorer: "stuck on E3M5 ... constantly
    re-aligning itself on a switch and then slides on the wall"): the secret door at line 1329
    (special 31) is a slot 8 wide and 48 deep between two floors at 0, stepped across once it
    is open; the jump search, which counts manual doors open on the run-up, found the step and
    took it as working with the door shut, and nav works no door on a jump - 26 run-ups into
    it, one item of the pile behind it after another. Now (`k_jump.c`: `shut_door`) a door shut
    now that a run's centre goes over makes the jump not work until it is open, and the jump
    keeps it, so the brain opens it first (the fix for a jump found with a door open). From
    the user's save: 43 run-ups before, none after; the door opened at 5:13.
  - And the explorer's sweep (the user, E3M4: "not that much of exploration happened"): it went
    for the place least out of the way to the exit - the area by the exit, through door 1041,
    which opens one way only, at 2:03 - and left 26 places behind it out of reach. Now the
    nearest by the way there, the danger counted; one with no way back to where the player is
    only once no other is left; and no place within 128 of a walk-over exit line (E3M5: an area
    44 off the exit line, the level ended the tic after it was reached). E3M5 from the user's
    save: kills 59 of 63 (13 before), items 32 of 35 (2), secrets 8 of 10 (3), 460 s (151);
    E3M4 from a pistol start: 63 of 76 areas, kills 82 of 90, items 31 of 48, secrets 3 of 4.
  Episode 1 from E1M1, default, head against new, salts 443, 71, 7 and 13, 25 minutes: the same
  but for drift in a close fight (443: E1M5 parted at a spectre's step, then a death on E1M6,
  finished on the retry); 71 stuck on E1M5 in both (above).
- **Ammo kept for the boss** (the user, 2026-11-19, E3M8: "if a given level is to be finished by
  killing a boss, we should not waste ammo on other monsters if the ammo is scarce ... picking up
  plasma and rockets, but then it spends it on cacos and barons, leaving not enough firepower for
  the spider. Cacos and Barons are easy to avoid"). Done (`k_combat.c`: `BOSS_MARGIN`):
  - While monsters of the kind the level needs dead live (KILL EVERY <kind>), what the guns held
    could do to them is theirs up to 1.5 times their health; only the share beyond counts against
    the others (the map's other bosses aside: MAP07's arachnotrons). One not weak with too little
    to spare is hopeless: not fought, and passed from the first - kept off only within 96, in
    reach of its blows (kept off as any, the cacodemons and the baron were hidden from round
    corners up to 800 off, the spider shooting the bot all the way). Rockets and cells kept for
    the tough monsters are kept from a baron too while the boss lives (the shotgun and the
    chaingun for it). A rocket counts 90, not 120, against a Cyberdemon or a spider mastermind:
    the blast never hurts them.
  - E3M8 from a pistol start (UV: the spider, a baron, two cacodemons; the rocket launcher, the
    plasma rifle, 20 rockets, 60 cells): head fought the three with rockets and cells (salt 443
    killed all three, then went for the spider at 24 health); new spent nothing on them, and
    twice they ended up fighting the spider. Finished 1 of 4 (head) and 1 of 6 (new): every
    death is the spider's bullets in the open ("no cover from the spider mastermind in reach"),
    the cover work left for later (C4). From E3M7 in demo mode the bot came with the BFG and 130
    to 280 cells - more than the share kept, the rule idle - and killed the spider in 22 to 26 s.
  - And projectiles fired only with their way clear by their box (`BallClear`, the BFG's check,
    now for rockets and the plasma rifle too, and mid-burst; a square box is up to 1.41 times its
    radius across a diagonal) - the user: "most shots hit the wall, since bot tried to hit the
    spider through a narrow door opening at an angle (hitscan would land, but projectile not)".
    E3M8, 6 salts: plasma balls bursting on a wall within 200 of the player 23 before, 7 after;
    on any wall 89 of 468, 56 of 447 (the rest mostly misses past the spider, 400 off).
  Head against new, pistol starts: E2M8, 9 salts, finished 7 and 5 (salt 11 the other way);
  E4M8 1 and 2 of 3; Doom II MAP10 2 and 2 of 3, MAP15 1 and 1 of 3.
- **Cover, the follow-up to C4** (the user, 2026-11-19: "cover from the spider"; E3M8 from a
  pistol start, every death the spider's bullets in the open). Of what the spider took in 12
  runs, about 875 of 1250 went on runs for single rockets across its arena, 100 on the fight
  itself. Done:
  - Item runs count a Cyberdemon's or a spider mastermind's fire in full (`k_items.c`; the
    danger where the player stands takes off only the other monsters': no fight with one is
    soon over) - but for what beats a monster the player is outgunned by (the boss met as
    hopeless) and health at CRITICAL. The damage went from the runs (489 to 137 in 6 runs) to
    the fight (54 to 338).
  - Fighting from beside cover (`k_combat.c`: `COVER_REACH`): against an arch-vile, an
    arachnotron, the spider mastermind or a Cyberdemon fought, the nearest spot within 320
    that the gun sees it from, cover out of its sight at most 32 on; the fight leashed to it
    (32), monsters pressing only within 192 but a Cyberdemon (a baron passed for the boss's
    sake pushed the bot off its way to cover from 382). Logged: "fighting the ... from beside
    cover", "no cover from the ... within 320". Cover 480 off was run for across the open, hit
    9 times on the way: 512 was too far. Any target too while outmatched (2026-11-23, 7.8: "E4,
    the user's explorer run", D).
  - Firing spots with cover beside them first (`k_brain.c`: `FIRE_COVER`): out of the boss's
    sight within 96, 8 ways every 32, a floor within a step, nothing in the way at the waist;
    the others dropped while any has cover.
  - The boss the level needs dead is never left alone as infighting (the user: "the bot just
    stayed exposed in a line of sight of the spider, aiming at the baron occasionally, but
    doing nothing"): the spider fought the baron, no target, the KILL goal stood at its spot
    waiting for a fight, its spray hitting the bot nine times in 3 s. Busy, it keeps its target
    100 tics after each hit it takes.
  - Once it could be fought, the boss the level needs dead is hopeless again only below
    `HOPELESS_KEEP` (it flipped at half its health in hand every few seconds, the KILL goal
    walking up to it each time).
  E3M8 from a pistol start, 12 salts, head against new: finished 4 and 3; the spider's damage
  1.3 and 0.9 a second; ducks 39 and 74; idle at the spot 9 and 3. Doom II MAP11, 13 and 14, 2
  salts each: finished 1 and 2 (MAP14: new finished, head dead; MAP13 alive 263 s, head 74).
  Left: the ammo runs out from shots at 900 and more, then single rockets 1500 off are run for
  across the open; a hopeless boss still has the KILL goal walking toward it; head's wins came
  from firing on without a break, a cacodemon fighting the spider too.
- **Episode 3, explorer, the user's run** (2026-11-19, `-karpexit secret -karpattitude explorer`):
  "E3M1 - before bot opened the first door with a switch it was moving erratically for a couple
  of seconds"; E3M2, a cacodemon fought with the pistol, "a couple of times it moved back and
  switched to rocket launcher, but then immediately he moved towards the caco and switched back
  to pistol"; "running back and forth" by the shotgun guys' ledges, "like it wanted to lower the
  ledges by stepping on a tiny line"; "oftentimes the bot just shakes left and right close to
  the wall or even in open space". Done:
  - E3M1: the yard by the start is several areas, each one a place; the explorer went a step
    into one (been there: stood in it), turned back to the switch, and a second later went into
    the next, another way each time. Now an area counts as visited once its spot is in sight
    within 1024 (`PLACE_SEEN_REACH`), as a room looked into; a secret still only by going in.
    E3M1, 4 salts: detours to areas 3 to 10, now 1 to 4; areas seen 18 to 25 of 31, now 30;
    time on places 42 to 68 s, now 17 to 47; finished in 91 to 97 s, now 79 to 91.
  - The sweep before the exit looks for places and items as it begins, not at the next second's
    look: the way out reached a lift first and no detour is added at one (E3M2: "14 places not
    seen yet, swept for", the lift to the exit called 0.4 s later, ridden, the exit crossed; the
    user's E3M1 the same).
  - E3M2's ledges: lines 336 to 338 (W1, lower the alcoves) are the sides of a triangle shut as
    a pillar, opened by the gun switches (46) at the back of the alcoves, 32 up. The spot past
    line 337 lay outside the pillar again and the bot pushed at it for minutes; the gun
    switches' spots lay in the alcoves, no way there. Now the spot past a walk-over line is in
    its far sector, the shut side is the far one, and a gun switch is shot from further off too
    (3.4: line goals, gun switches). Forced from the level's start without monsters: line 337
    blocked by the pillar, gun switch 303 shot from (944,1876), the pillar open, line 337
    crossed, the alcove down - 2 salts, 7.5 s.
  - The dash for the box of rockets behind the cacodemon (k_brain.c: `DASH_FREE`): held for it,
    the fight began, then the dash went on whenever no monster was in sight within 384 - the
    fight backs off to about 380 to fire rockets, and the cacodemon went out of sight round
    corners - and ran back at it: broken off and begun again 7 times in 17 s, the rocket
    launcher put away for the pistol each time. Now, once a fight began, the dash waits for it
    to end.
  - The shaking: a temporary log of every fight move that turned round from the tic before,
    with each way's score in parts. Two causes: the target taking turns (a shotgun guy winding
    up behind the player and a lost soul ahead, every 3 tics: the score for the turn to make
    was by the facing, still on the old target after a switch, which outweighed `TARGET_STICK`),
    and by corners the way ahead losing the target from sight, the step back regaining it.
    Now the turn is counted from the target's way, a new target to strafe round keeps the
    strafe going the way it went, and the way taken the tic before scores up to `MOVE_KEEP`
    (0.4) more. E3M2, 6 salts: turns round not by the strafe's timer 0.60 a second of fighting,
    now 0.29; from target swaps 43, now 6; three within 16 tics 39, now 21.
  Head against new, pistol starts, salts 443, 71 and 7: E1M1 to E1M6 and E1M8 finished 20 and
  21 of 21; Doom II MAP01 to 06, 10 and 15 finished 15 and 14 of 24 (MAP04 with 6 salts more: 7
  and 6 of 9, the deaths both builds' spectre by the barrel at the door of line 32; MAP10's 3
  and 2 unfinished alive in the sweep at the 420 s limit). Without monsters, Doom II's 29 maps
  all finished, the times as before.
  Left: Doom II MAP16's gun switch 200 "does nothing" from either spot (before too).
- **Episode 3, explorer, the user's second run** (2026-11-20): "E3M2 when bot was visiting
  alcoves with shotgunners (to pick up their shotguns) it was shaking a lot, trying to leave the
  alcove"; "E3M3 bot started with plasma and kept using it on imps - shouldn't it keep the
  reserve"; "E3M3 bot was shaking like crazy while navigating the space near the blood pool with
  BFG. running back and forth, kind of glitching". From the save the run made at E3M3's start,
  the stucks (3.4) were at three spots side by side at the foot of the secret room 110: a stair
  down from it (sectors 112, 111, 138, steps of 24) and the room's two ways in, 16 apart. Done:
  - Legs along an edge sampled every 4 units, not at their quarters (3.3: the stub between the
    room's two ways in, the pillars between E3M2's alcoves).
  - A waypoint counts as reached within 24 only if the way straight on to the next one is clear
    (3.4), the commands built ahead too: 16 short of the portal off a step the target moved
    round the corner of the wall beside it. Not at a jump's touchdown: found by the regression,
    E1M3's step across a gap at the ring of sector 47 ran on off its far edge.
  - A step through a doorway, out of it straight, where the leg on turns hard round the wall
    beside it (3.3), not onto a lift (found on Doom II MAP14 without monsters); off the route in
    a neighbouring cell, a replan when the way straight to the target is walled off (3.4).
  - Rockets and cells kept from the weak monsters however many there are while the arsenal goes
    on (the Episode 2 entry: the reserve was spent on anything above the 2000 kept).
  - Found on the way, from a hold short of area 14: on the ledge of sector 114, 64 wide, an imp
    64 below that the shots could not find clawed the bot to death, stepping away from it and
    the route taking turns every few tics. With no way to step, blows are left to the route for
    2 s (7.3: blows that cannot be answered).
  E3M3 from the user's save, 8 salts, head against new: stucks 9 to 20 a run, now 0 to 6, all but
  two of them at the jump to (923,898), whose run-up a demon or an imp stands in (head the
  same); finished 8 and 7 in 360 s, the one left alive with 39 kills of 44; fights 73 s a run,
  now 90 (the shotgun and the chaingun for the imps); the plasma rifle brought up for a weak
  one 1 to 3 times a run, now once in the 8 runs. Head against new, pistol starts, salts 443, 71
  and 7: E1M1 to E1M6 and E1M8 finished 21 and 20 of 21 (E1M5 with 3 salts more: 5 and 5 of 6,
  the deaths a crowded fight on the nukage at low health); Doom II MAP01 to 06, 10 and 15
  finished 15 and 21 of 24 (MAP04 3 of 3, head 1; MAP10 2 of 3, head none, the rest alive at
  the 420 s limit; MAP15's deaths a lost soul and a baron). Without monsters, Doom II's 29 maps
  all finished, in 1971 s against 1939 (MAP06's 7 s more a soulsphere gone for, the times
  else within 1 to 6 s).
  Left: the jump to (923,898) with monsters in its run-up.
- **Episode 1, explorer, the user's run** (2026-11-21, `-karpexit secret -karpattitude
  explorer`, "pretty healthy"): E1M5, the bot came up to the exit, turned back for the sweep,
  opened the triple secret door to the soulsphere, "but then ignored the soulsphere and kept
  exploring", and came back for it from the exit. The door was opened for it: the sweep sent
  the bot to area 3 behind door 423, the soulsphere was gone for from there (396 off), doors 613
  and 575 opened on the way. 278 off it, the sweep put an area by the exit on top of it, 3272
  off ("16989 units out of the way"): in the sweep a place went on top of an item gone for any
  way off, the nearest by the way there, the item underneath not counted. The same 12 times in
  the run (E1M1, E1M3 to E1M5; places 3000 to 17000 out of the way on a blue armour, health
  bonuses, a clip). Now on top of an item it is half the reach in the sweep too (2048 of
  detour for an area, 4096 for a secret, halved); further places wait for the item, and are
  chosen from where it lay. E1M5 from the user's save, 6 salts, head against new: places on
  top of an item more than 1024 out of the way 21, now 2 (secrets, 1508 and 1864); the
  soulsphere picked up 3 to 15 s after it was gone for in both (head once never); areas seen
  42 of 46 in all; finished all 12, in 323 s on average, now 311.
- **Episode 1, explorer, the user's second run** (2026-11-21, "mostly OK, no major issues", ammo
  and health kept up all through):
  - "In E1M9 during the final sweep there were stalls of the engine - it looked like a brain had
    to think for too long". E1M9 from a pistol start with the same switches, 2 salts, every Karp
    tic timed: the look at items each second (`ConsiderItems`) took up to 187 route searches
    in one tic, 165 ms, every second for 10 s at a time; the sweep's look at places up to 95. An
    item behind barrels was costed through all 48 spots round them, two searches each (86 to
    93 a look); a box behind lift 124's walk-over line, 18. Two thirds of a search went on
    judging crossings (`K_Graph_CanCross`: the door, lift and crusher thinkers, the portal's
    clearance), the same ones over and over within the tic. Now each portal side is judged once
    a tic (3.2.1: `JudgeOnce`; checked against fresh verdicts all through E1M9, E1M3 and E2M2,
    none differed). A fix's spots are looked at by the least way through them, the 8 best at
    most (FIX_SPOTS; going for the fix, all of them), and none that could not beat the best way
    found; in the sweep, no place whose way could not be shorter than the nearest found
    (`K_Path_LeastWay`, the search's own heuristic). E1M9 again: the worst tic 170 ms, now 37;
    tics over 30 ms 25 to 32 a run, now 0 or 1. A Karp tic over 50 ms is logged ("slow tic"),
    which found the cap needed: MAP25 without monsters, a megasphere behind a chain of barrels
    costed through all 64 spots, 128 searches, 80 ms every second for 5 s; none now.
  - "In E1M8, before exiting, the bot went for a long stroll on the open area - I guess this was
    the explorer attitude kicking in": it was the sweep before the exit. At 1:19.7, at the exit,
    28 places were not seen yet; 20 areas were gone to one after another, nearest first, for
    57 s, one of them (area 26) 7397 out of the way and 11 s. An area counts as seen from
    within PLACE_SEEN_REACH (1024) only, so the open area's parts were walked to one by one. Left
    as it is (the user: long sweeps are OK); a longer seen reach under the sky would shorten it.
  - The intermission and the secret message: 3.11 (fire pressed through the intermission; "A
    secret is revealed!" is crispy's own option, off in the bot's `crispy-doom.cfg`, now on).
  Pistol starts, salts 443, 71 and 7, against the batch before: E1M1 to E1M6 and E1M8 finished
  20 of 21 in both, every run the same to the tenth of a second but E1M4's (a unit's drift in a
  fight at 20.3 s, all three finished); Doom II MAP01 to 06, 10 and 15 finished 20 of 24, before
  21 (MAP10 salt 7 at the 420 s limit on its way to the exit, MAP15 1 of 3 in both, its deaths a
  lost soul and a baron again). No slow tic in any of the 45 runs. With the cap, MAP04 (the
  shotguns behind barrels) and E1M9 ran as before it. Without monsters, Doom II's maps but
  MAP07 (it needs them) all finished, in 1932 s against 1930 (MAP13 3.5 s more, the rest within
  a second); two single slow tics, 51 and 53 ms, with seven games running at once.
- **E4M3, demo mode, the user's run** (2026-11-22, `-karpexit secret -karpattitude explorer`):
  "doing an amazing work with clearing the map, yet it got stuck in a loop in the end ... it
  clipped the teleport line and was teleported back and repeated". Every route east ran along
  the rim of the pit in the big room (sector 23, floor 112; the pit, sector 18, at -96, the
  pad of teleport lines 335 to 338 at its bottom), through the strip 8 wide between the pad and
  the rim, a floor of the rim's height for the player (3.2: too thin to stand in). At
  (2374,453) the box was over the end of pad line 338 as the centre crossed its line: the
  engine teleports then at any height, past the line's ends too. Back at (320,352), 12 s from
  there, every goal east failed after two such, and the next one went the same way: 110 kills
  of 110, and no way out. Without monsters, 3 salts of 3 looped until stopped at 7 minutes.
  The same took E1M5's explorer runs past the pentagram's points (12 stray teleports in 6
  runs). Now a teleport line is kept off from its front side like a wall (3.2.1): route
  clearance, waypoints on portals and steering, but for the teleporter the route goes by. E4M3
  without monsters: all 3 finished (129 to 211 s); E1M5 from the user's save, 6 salts: stray
  teleports 12 to 0, all finished, in 278 s on average against 311. Doom II without monsters,
  28 maps: all finished, 1935 s against 1930 (MAP21's first route 23 units longer round a
  teleporter, the run 6.6 s more). Pistol starts, salts 443, 71 and 7: E1M1 to E1M6 and E1M8
  finished 20 of 21 as before, the same to the tenth of a second but on the maps with
  teleporters (E1M5 8 to 21 s more, E1M8 1 to 11 s); Doom II MAP01 to 06, 10 and 15 finished 21
  of 24, the batch before 20 (MAP10 salt 7 in 349.5 s again; MAP05's runs parted by drift in a
  fight at 81.9 s, 336 and 383 s against 223 and 207, more kills and secrets). No slow tic, no
  stray teleport. Left: the sweep's first look at places, once a level, 57 to 93 ms on E4M3
  (16 places by route, 1.1 ms a search there).
- **E4M2, the lock** (2026-11-22; below, "Navigation, left for later"): no way to any switch, key
  or exit, from every salt - the bot idled at the start, or died wading in the nukage. The
  level begins with a running jump: up the stairs by the start onto a platform (sector 23 or
  39, floor 32), off it north 144 units over the nukage pit (sector 4, -128) onto a south arm
  of the cross (6 or 31, floor 16); every other way out of the pit goes round to the start (the
  stairs from 49 to 36, line 383). It needs about 12.4 units a tic off the edge, some 177 units
  of run-up at the margin's thrust; a run-up began no more than a step below the takeoff
  (`k_jump.c` RunUp), here the foot of the platform's 8-unit stairs, 128 back: 12.9 at full
  thrust, 11.5 at 85%. Now a long run-up climbs any number of steps, and a step climbed on the
  run-up raises the takeoff and the lowest floor passed over with it (Run, as a step down
  lowered them already) - else the stairs' top counted as landed on. Over the 68 maps of both
  games: 25 jumps more (E4M2's three; E3M7, E4M3, E4M8, MAP09, MAP16, MAP19, MAP20, MAP27),
  about 200 fewer - each of those whose cell no other jump lands in checked, a walk up or down
  stairs (MAP24: off a platform 48 down into a pit, on across it and up two steps of 24, landed
  "too high to climb to"). E4M2 without monsters: normal exit 6 of 6 (70 to 76 s) - the jump
  onto the cross, door 9, switches 166 and 649, the yellow key, the cross's NE arm, a jump into
  the east cave, the blue key, the stairs, line 613, the exit; secret exit, explorer, 6 of 6
  (88 to 108 s), 3 secrets of 3. E3M7 and E4M3 without monsters as before, to the tenth of a
  second.
  With monsters, from a pistol start, still none of 6 finished, but on 49 to 180 s against 17
  to 59 (34 on average). From those runs:
  - An island (`k_combat.c` OnIsland, no fight begun or kept on one) is ringed by drops as by
    floors that hurt: no fight steps down one (Steppable). The sill of door 9, 64 wide between
    the nukage and a pit 136 down, the corridor behind it over the west room: 3 runs of 6 died
    there, every way to step aside from the cacodemons' balls dearer than the hit; there was
    always open floor below, down a drop.
  - A monster in a jump's way (`K_Jump_InTheWay`: its box within reach of the run's, at a
    height the player passes - any height since, below - 32 further when awake) is waited for
    at the run-up's start
    (`k_nav.c` UpdateJumpHold, JUMP_HOLD_MOST): a cacodemon over the inner pit stopped the bot
    in the air, down into the nukage at 6 health. Hurt while waiting, or after 10 s, the jump
    is run all the same (the user: "looking at a baron and shaking like crazy, waiting to be
    shot" - one beyond the landing, 64 then, left alone as it could not come at the player;
    its balls took the bot from 71 to 7 in 7 s, each sidestep pulled back to the start).
  - A jump's run-up start the route turns into is stopped at (JUMP_START_SPEED; not on a
    floor that sinks, MAP08): jumps are found from a standing start. The hop off the cross
    onto the sill, 8 of run-up, come to from the north at 8 units a tic, left the edge at 4.6,
    10 off the line, and fell short into the nukage (2 of 6 runs); none missed since, in 24
    runs.
  - A fight with a gun that fires balls keeps where the balls get through (ShotsFind, as the
    trigger judges them: BallClear; the user: "holding a plasma against a baron, but not
    shooting constantly, just barely scratching the trigger" - from the sill's end, the balls
    grazed the corner of the corridor's opening, 48 wide, the trigger let go for each, 20 tics
    lost every time; 40 units along the sill they got through).
  Left: the pistol start's barons - the bot back on the sill at 22 to 35 health, a baron in the
  corridor behind it 70 to 120 off.
  Regression: Doom II without monsters, 28 maps, all finished, 1928.5 s against 1934.9 (MAP06
  5.5 s less, MAP29 2.1 more); MAP08's sinking pillars as before; no jump missed. Pistol starts,
  salts 443, 71 and 7: E1M1 to E1M6 and E1M8 20 of 21 as before; Doom II MAP01 to 06, 10 and 15
  16 of 24 against 21 - MAP06 two dead at 42 s (a hell knight beside the teleporter's landing at
  (32,992)), MAP03 one at 13.5 s (imps clawing up from the pit beside the landing of the jump to
  (2314,3540)), MAP05 and MAP10 one each. The builds part early by drift: MAP06 at 14.9 s, the
  bot some 20 units back on its way to the lift jump's start (the stop before it), MAP03 0.2 to
  0.8 s later off its jump (the stop; a wait for an imp). Six salts more, the jump fix alone
  against all of it: MAP06 2 of 6 against 4 (of 9: 4 against 5), MAP03 5 of 6 each (of 9: 8
  against 7); the jump fix alone died by MAP06's hell knight at 41 s too.
- **E4, the user's explorer run** (2026-11-22, secret exits, explorer, demo mode; E4M1 finished,
  E4M2 dead at 174 s): three things seen, all generic.
  - A. The jump off the start's platform onto the cross: missed twice. Once an imp's fireball,
    fired while the bot waited, met it on the run-up - 12 health, the knockback against the run,
    off the edge at 13.0 against 15.8, down a unit short (the user: natural, left as it is). Once
    a cacodemon over the pit, 88 units ahead half way up the run-up: off the edge at 16.5, into
    it 33 units out, and down. The wait for a monster in the way (`K_Jump_InTheWay`) counted
    only one at a height the player passes - but in vanilla things block each other at any
    height (`PIT_CheckThing`: only missiles go over or under; crispy's over/under is off), so a
    cacodemon floating low in the pit, or a monster on its floor under the flight, stops the
    player as well - and it was judged only until the run-up began. Now at any height, and on
    through the run-up from where the player is (`k_nav.c` UpdateJumpHold): one come into the
    way more than JUMP_BRAKE_ROOM (96) short of the edge - room to stop at full speed, about 50
    units and a tic or two - breaks the run off, the target back to the start, stopped at as a
    turned-into one, waited at; up to JUMP_BRAKES_MOST (3) times on a route, and never once the
    jump is run all the same.
    From the user's E4M2 save, salts 443, 71, 7, 11, 23 and 99, against the build before: 6
    run-ups broken off, every one stopped short of the edge, none down in the pit after; jumps
    missed 1 against 2 (the one left a cacodemon's ball on the run-up, in both builds). Doom II
    MAP02, 03 and 06 with monsters, salts 443, 71, 7, 240 s: 7 of 9 finished against 6 - MAP03
    salt 443 broke off the run-up for the jump to (2314,3540) as an imp came to the landing, and
    lived, where the build before landed among three imps and died at 13.5 s. Without monsters
    nothing can change (no monster is ever in the way): not run.
  - B. A baron on a ledge (sector 1, floor 16) across a gap from the bot's, 64 wide and 144
    deep, on the way to the yellow key: it could not come at the player, so two shots and left
    alone 10 s (the rule shooting monsters behind bars or up on ledges no more - "one of the
    best rules": it saves ammo and looks natural). Within those 10 s the bot jumped the gap onto
    its ledge, was clawed for 14 and killed it point blank (the user: "barons can't jump, but
    the bot can"); 15 such "left alone" in the level. Now one that cannot come but stands in an
    area the route goes into, within ON_WAY_REACH (1024) along it, is fought as any
    (`k_combat.c` UpdateOnWay, OnWay in FoughtAsAny): areas join over floor open both ways, so
    there it can come - the player gets there by a jump, a drop, a lift it cannot use. Judged
    every tic from the route ahead, from the player's route cell. Not one in a pit or on a
    ledge the route passes by, behind bars or a window, on a pillar: other areas. Backing off
    still heeds only those that can come (Reaches): across the gap the player stands and shoots.
    The target line says so: "cannot come at the player, but stands where the way goes on".
    From the user's E4M2 save, salts 443, 71, 7, 11, 23, 99, 200 s: the imps on the cross (the
    start jump's landing) fought from the platform at once, in every salt, the east ledge's
    baron and others in the route's areas from across; 5 dead against 6 (one alive at
    200 s, 33 kills, 4 barons), kills alike - the level stays hard. The user watched it kill the
    yellow key's baron from across the gap. MAP05, MAP06, E1M5, E1M6, salts 443, 71, 7, 330 s:
    8 of 12 finished each (E1M5 2 against 1, MAP05 1 against 2 and one alive at the end, the
    runs parted by a tic's drift at 15.8 s, before the rule was first used); 2 to 5 targets on
    the way a run - imps, demons, spectres in the route's areas; MAP06's hell knights up on
    their ledge never among them (the try that fought every tough one shooting from where it
    stands died there 3 runs of 3).
  - C. The death: the closet on the cross's NE arm let out barons and lost souls; the bot
    fell back to the corridor behind door 9 at 37 health and set off again at once for the blue
    key (the fall back done on arrival, every medikit gone or blocked), back to the sill in the
    barons' sight; 10 health, fell back again, set off again, and died waiting on the sill for
    the jump. Now a fall back that gets there with health not OK, and nothing to go for first
    in reach (`k_brain.c` FirstInReach: GoesFirst - health when hurt - within its reach as the
    crow flies, not skipped nor failed lately), rests (FallenBack, UpdateRest): it stands,
    fighting what comes after it - the fight from safety the fall back was for - no longer
    falling back (fights not broken off, items looked for). Over with health OK, or something
    to go for first in reach (ConsiderItems weighs items only on a goal's route, and a rest has
    none: the first try left a soulsphere 800 off for 5 s), or once quiet for REST_QUIET (5 s:
    no fight, nothing coming at the player, no health lost over 3 s - the first try counted any
    awake monster in sight, and a cacodemon 500 off that never came held the bot 14 s), or
    after REST_MOST (30 s).
    Rare by design: in 20 runs (E4M2 from the user's save, 11 salts, 99 three times, up to
    420 s; MAP04 and MAP05, salts 443, 71, 7) 23 fall backs got there; all but 3 with health
    OK or something to go for first (a super shotgun at the pistol start, shells, medikits, a
    soulsphere, a berserk), and those 3 rested - E4M2 salt 99 at 4:26 and 4:58, 25 health
    (with the quiet as it is now: 5 s, then on; the level finished in 373 s, the build before
    398 - the first finishes with monsters in these runs, both builds). Every other run as
    before to the line, or parted later by a fight's drift.
  - D. Packs met as bosses (the user, after watching E4M2's deaths: "staying close to the
    baron on a narrow ledge is not a good choice... not to mention 2 or 3 barons. A human
    player will just run past them, leave them alone or try to kill them from a different
    spot"; "maybe even any combination of strong monsters"). Over all the logs the barons and
    the cacodemons kill most after the two bosses (121 and 111 of 1109 deaths); in the user's
    runs and the pistol sets the barons first. A first step: outmatched (`k_combat.c`
    UpdateOutmatched) - the awake monsters in sight within 1024, not fighting another, that
    can hurt the player from where they are (not one that only bites and cannot come), cost
    in all (each kind's fight cost: a baron 30, a cacodemon 15, an imp 8) more than half of
    what the player has, its health and the armour that would wear down with it (green takes
    a third of each hit, blue half); over once under 35% for 3 s. Then every fight is fought
    from beside cover (UpdatePeek), as against the four bosses - whatever the target. Logged:
    "outmatched - N monsters on the player, their fights X of health against Y of health and
    armour", "no longer outmatched".
    From the user's E4M2 save, salts 443, 71, 7, 11, 23, 99, 404, 606, 420 s: a finish each
    (salt 7 now, against 99); 251 kills against 226; hits from barons and cacodemons 38 for
    693 health against 49 for 918; 1049 s lived in all against 954. Salt 7: a baron, a
    cacodemon and imps on the bot at 100 - fought from the doorway of the secret room by door
    226, the level finished; the build before backed off from the baron in the open, a ball
    for 43, and died at 34 s. MAP05, MAP06, E1M5, E1M6, salts 443, 71, 7, 330 s: 9 finished
    against 7, 1 dead against 4 (MAP05 3 against 1, MAP06 2 against 1; E1M5's two left at the
    time limit had all 91 kills, on the way to the exit). Seen: 1 to 13 times outmatched a run
    on E4M2; no cover within 320 found 10 to 24 times a run there (ledges, sills, the bot then
    fights where it stands, as before - salt 99's death: a medikit run at LOW health past the
    baron, no cover, shot down retreating); the spot chosen for each target, so it moves as the
    target changes. Next: with no cover in reach, contact broken - out of the pack's sight.
    Step 2 (the user: "it will make the monsters spread out, making them easier to kill. This
    is also a very natural behavior of human players"): outmatched, in a fight, no cover found,
    seen by the pack for half a second - the player hides from the pack: the nearest spot out
    of the sight of every one of its 8 costliest, by the hopeless monster's hide (FindRetreat:
    open crossings, the way clear of awake monsters, spots few others see first; the search
    now stops once no further cell could score better). There, the fight's leash moves to the
    spot and the fight is held 4 s with nothing to shoot (PACK_LURK): they come round the
    corner one by one, fought from beside it as cover (the outmatched peek finds it there). Not
    again for 10 s after one ends (PACK_AGAIN), nor looked for again for 1 s when none was
    found (meanwhile to open floor if pressed hard, as before). Logged: "hiding from the pack -
    N monsters, no cover in reach - to a spot out of their sight at ...", "waiting up to 4 s
    for the pack to come round the corner".
    From the user's E4M2 save, the same 8 salts against step 1: 3 finished against 1 (salts
    443, 99, 606 against 7); 1743 s lived in all against 1049; 318 kills against 251; 31 pack
    hides, 18 waits round a corner (salt 443: twice into the corridor behind door 9, where the
    user's run died, and on). Salt 7, finished before, died at 166 s on the sill of door 9 at
    10 health: the barons on the cross cannot come round any corner, so the wait was for
    nothing; out again for the blue key, no cover from the sill (drops both sides), the next
    hide not yet due - fought in the open. MAP05, MAP06, E1M5, E1M6, salts 443, 71, 7, 360 s:
    11 of 12 finished each (MAP06 salt 7 dead at the hell knight by the teleporter, both);
    0 to 2 pack hides a run there. Left: packs that cannot come (the wait is for nothing, and
    the way on leads back into their sight); a fall back ended for an item "to go for first"
    (C: FirstInReach, as the crow flies) that ConsiderItems, weighing the way and its danger,
    then did not go for (salt 7: a soulsphere among the barons).
  - E. E4M1, the user's demo runs (2026-11-23; "having only a fist, he run to the room with the
    Baron that he left alone earlier (which was good), just to dance with the fist in the same
    room and die. Bot didn't try to fight, but also didn't try to escape"; "maybe it wanted to
    take a shortcut to the exit. I think there could be a longer, but safer way"). Try 3: the
    blue key taken at 56 health, the shells gone by 1:57, the fist only; the explorer's sweep
    before leaving went for health bonuses worth 1 by the rooms south of the west hall (55,
    56), where a baron wounded to 300 had been left; "0 of its 300 health in hand - not
    fought, kept off". The way there went through those rooms, by the 8-high steps 57 and 59
    the baron climbs: 1000 units and 600 for its area (the route's 20 a point of danger, the
    baron at its kind's 30), against some 1850 north round the central room. And the bonuses
    beside the room's step counted unguarded: the baron did not see their spot. Kept off 9 s
    in the room, no spot out of its sight found, then passed at 53 - a blow, dead. Now a
    hopeless monster left alone weighs four times its kind's cost wherever a route or an item
    is judged (`k_combat.c` HOPELESS_DANGER, K_Combat_MonsterCost: the danger of areas,
    `k_area.c`; K_Combat_Danger, for items, as a boss's share: in full, not offset by the
    danger where the player stands) - a fight with it is not what the kind costs, there is
    none - and within HOPELESS_NEAR (384) of an item, awake, it guards it whether it sees the
    spot or not: it walks there. Here: 2400 for its area, the way round 1850; the bonuses
    guarded by 120, more than the 56 health. The run cannot be played again (it parts from
    the user's at 0.2 s, as runs do from session to session).
    From the user's E4M1 save, 8 salts (two of them the user's tries' seeds), 240 s: a finish
    each; five as before to the line; salt 6, dead in the baron's rooms at 95 s before (a
    shotgun by the red key there, 68 health at risk, gone for), lived to 140 s - another
    shotgun first, the red key's room later; salt 12 another shotgun first, both finished;
    salt 10 parted at 0.2 s (drift). Doom II MAP10 and MAP15 from a pistol start (the only
    ones of the pistol sets with hopeless monsters), salts 443, 71, 7, 420 s: as before but
    MAP10 salt 7, where the invulnerability's way logs 400 at risk against 100 (the
    Cyberdemon hopeless, four times over) and is run for all the same (SphereRun), the runs
    parting after by two cell charges taken the other way round. Left: the escape - why no
    spot out of the baron's sight was found (next).
    The escape: with a line logging why (taken out again), 14 runs from the E4M1 save showed
    the hides that failed - from a hopeless monster, and from a pack - had looked no further
    than the player's own cell or the next. Their ways out were blocking lines, gaps between
    pillars, narrow openings, and the one or two open ones not clear: the way and its spots
    were held RETREAT_CLEAR off every awake monster within some 1150 - 5 to 29 of them, imps
    behind windows and on ledges that could not come among them - and each crossing judged
    at its middle, a wide opening by its middle beside the baron, its ends far from it. Now
    (FindRetreat, for the retreat to open floor too) only those that can come at the player
    count (Reaches: within reach of their blows too), and a crossing whose middle is not
    clear is taken at the clear point along it nearest its middle, of 5 kept 32 off its ends
    (CrossAt; a first try took the clear point nearest the way coming, the way hugged a pit's
    edge, and a hide from a baron went onto the nukage - 8 of 20 finished against 12). With
    hides found further off, a pack's is no further than 384 (PACK_HIDE_REACH, as cover's
    320: the way there is run in their sight - a hide 630 off from four imps, the nearest at
    50, and the bot died on the way). A hide none is found for is logged once for that
    monster: "no spot out of the ...'s sight within ...". From the E4M1 save, 20 salts, 240 s:
    13 finished against 12; from the E4M2 save, 8 salts, 420 s: 1 against 2 (salt 71: a
    pack hide 377 off as the crow flies, beyond 384 by the way, not taken; the runs parted
    there) - 14 each in all; MAP05, MAP06, E1M5, E1M6, salts 443, 71, 7, 360 s: 11 of 12
    each, 8 runs as before to the line. Hides from the hopeless baron seen to work (E4M1 salts 16 and
    22: four, 72 to 309 off, a miss between).
  - F. The corner snag (the user, watching: "the last, longest running run was stuck"). E4M1
    salt 18, in both builds alike, stood for minutes at (888,-136), 100 short of the blue key,
    pushing full forward with no momentum, nothing solid near: the strip before the corridor
    to the key's alcove is 48 wide (the raised block, sector 30, on one side, wall 315 on the
    other), and the corridor's mouth was taken from it past its corner at (904,-128) - the
    box's east face on the wall's end, its top 8 above the corridor's wall, the way to the
    mouth's middle diagonal. The engine slides a square, the steering (AvoidWalls) a disc,
    the corner 17.9 from the centre, "clear". Each "stuck" replanned the same way; none
    stepped aside: every step ChooseUnstick tried - square to the way, back, back aside - had
    a point within STAND_CLEARANCE (17) of a wall in a strip 48 wide. Now it tries half aside
    too, 45 off the way: here along the wall, south, and the box clears the corner. Tried and
    dropped: the steering's push off a wall's end from the box's face (the larger of the x
    and y offsets) - the snag went, but MAP29 without monsters stood still before a wall's
    end square to its way, the push cancelling the move outright (no slide left), and failed.
    Salt 18: stuck once at 2:05.8, "stepping aside first", the key 1.2 s later, finished in
    140.8 s. The E4M1 save, 20 salts, 240 s: 15 finished against 13 (salt 18, and salt 19
    parting at a stuck). Doom II without monsters, 29 maps: all finished, as before to the
    tenth but MAP20 (+0.1 s) and MAP28 (+0.2 s), where a stuck now steps the other way.
  - G. A monster fighting another, in the way (the user, E4M2 demo run: "bot got stuck in a
    narrow corridor with IMP blocking its way. However, this IMP was infighting with some
    distant monster, so bot never killed it and couldn't progress"). The corridor at the top
    of the stairs west of the cross, 64 wide (an imp's 20 and the player's 16 do not pass):
    "leaving the imp alone - it fights the cacodemon", then stuck at (-544,1055), stepping
    aside and back, the switch goal failed twice and every goal hanging on it; the bot stood.
    A monster fighting another is no target at any distance (a shot turns it on the player):
    989 times in the test logs within 96 of the bot, mostly demons and lost souls brawling
    beside it. A first try fought the one standing on the route at once; the user: "imagine
    a baron instead of the imp - attacking it would be deadly, it will retaliate badly ...
    try to stay away from such a monster for some time, fighting or avoiding others, and let
    it move. Only if it doesn't move enough to let us pass, take the risk and attack". Now one
    within 96 whose box the route's next 128 runs through is a blocker (`k_combat.c`
    UpdateBlocker): kept off as a hopeless one is (Avoided: a standoff, the route waiting,
    others fought meanwhile), up to BLOCK_WAIT (6 s) while it stays on the route within 512 -
    once off it, the way goes on, its fight undisturbed; still there after, it is fought, its
    fight broken off - but a hopeless one is kept off still. Logged: "the imp, 78 units off,
    fights the cacodemon in the way - kept off up to 6 s, to let it move", "... still in the
    way after 6 s - fought, its fight broken off" (or "beyond what the player holds, kept off
    still"); the target line "..., fighting another, but in the way".
    From the user's first E4M2 save, salts 443, 71, 7, 11, 23, 99, 404, 606, 300 s: 7 as
    before to the line; salt 443 met two (an imp fighting a cacodemon 78 off, which turned on
    the bot 1.6 s later and was shot; an imp fighting a baron at the top of those stairs, the
    bot dead 1.6 s later in that fight, as before). E3M2, E3M6, E1M8 from a pistol start
    (where most of the 989 were), salts 443, 71, 7, 330 s: all 18 as before to the tenth;
    three blockers met (a lost soul on E3M2, a demon and an imp on E3M6), each off the way
    within the wait. The user's run itself cannot be played again; its save starts E4M2 at
    18 health and dies in 2 s.
  - H. Waiting on a floor that hurts (the user, E4M2: "the bot pressed the button to raise
    the ledge ... but then it STAYED on the damaging floor, doing 'something'"). Switch 166 is
    pressed from sector 7, dry, 8 above the nukage ring round it (sector 0, special 5); the
    goal is done once sector 3, the octagon it raises, stops - 8.3 s - and meanwhile the
    brain stands still (UpdateTrigger: K_Nav_Clear, no route). A step out of an imp's
    fireball at 16.2 s took the bot into the ring, and it stood there to 23.0 s, from 111
    health and armour to 48, no monster's hit among it. Now, waiting for a moved sector to
    stop, standing on a floor that hurts (its middle over it, at its floor: as the engine
    hurts), no suit on, the player goes to the nearest dry spot (`k_brain.c` StayDry,
    DrySpot: out to 256 in rings 32 apart, 16 ways round, the shortest way there), nav
    driving there, and waits there; looked for again a second after none is found. Logged:
    "...: waiting for sector N to stop, on a floor that hurts - to dry floor at ...". From
    the user's two E4M2 saves, 6 salts each, 120 s: it went to dry floor in 4 runs, each
    the tic the bot's middle came down on the nukage (before, its box still stood on sector
    7's floor, 8 higher, and the engine hurts no one above a floor); deaths 6 each. Doom II
    without monsters: never used; as before (MAP12 seemed to part by 6 s in the parallel
    set, by a tenth at 15 s, before any switch; side by side, the same to the tenth).
    And the user's E4M1 question, the alcoves outside the start room never gone for: I.
  - I. A lift beside a narrow way (the user, E4M1: "there is a teleport in the secret area
    (accessed through the nukage tunnel) that leads to these alcoves. Is this route not found
    by the pathfinder, or is it just a brain decision?"). The medikit and 4 shells in each
    corner outside the start room lie in alcoves (sectors 14, 79) 48 above the floor before
    them; the monster closets behind them (35, 80) hold player teleport destinations (tags 10,
    11), whose pads (lines 377 and 385, 378 and 386, special 97) are in the secret room 69,
    reached by a tunnel off the nukage pit (sector 16: line 111, then the secret door 73,
    special 117). From the secret room both closets were routed to, about 100 units each. The
    tunnel's mouth was not: it opens onto a strip of the pit 8 wide between the wall and lift
    75 (special 123, SR blazing, tag 1; its own sides 105 to 107 are its switch lines, pressed
    from the pit), whose top, at floor 0, is flush with room 13; only with the lift down, for
    3 s, is there room to walk in. Every route there was blocked at line 105, and FixFor took
    the shut secret door 73 further in for its fix - itself behind that strip. The sectors
    narrowing a crossing (`k_graph.c` NarrowingSectors) were those of every obstacle line in
    the grid's cells round it, 128 square, not only those near enough to narrow it. Now only
    lines within CLEARANCE of the crossing count; nothing narrowing line 105 can be opened,
    so FixFor goes on to the floor the player stands on, lowered (as for Doom II MAP05's
    lift): the lift, pressed from the pit, the way taken while it is down. The pathfinder,
    then: the brain never weighed what it had no way to.
    - Doom II MAP23 then stopped at its barrels: the barrel at (1184,-320) narrows both ways
      to the spots beyond it, and the only other spots, west of door 31 (special 34, the
      yellow key), see the chain through that door - got to only because door 31, 110 units
      off, was among the sectors taken to narrow a gap by the barrel. Now BarrelSpots also
      takes a spot that sees the barrel only through a shut door, as once it is open
      (`k_sight.c` K_Sight_ShutDoor, K_Sight_AssumeOpen: the door at its top), and PlanGoal
      opens that door first, a fix on the way (HasOpenWay: such a spot is no open way, or the
      fix is dropped at once). MAP23 as before, 91 s; Doom II without monsters 29 of 29.
    - E4M1 with monsters, 3 salts against HEAD: the rocket launcher in the tunnel gone for at
      1.0 s in each (7166 units out of the way, worth 41), so the runs part there; salt 71
      went for both alcove medikits through the secret room and its teleporters, the secret
      found, and finished; 2 deaths of 3 against 1, all in the fights round the blue key's
      room. Without monsters the explorer still leaves the secret: 6000 to 6500 units out of
      the way with 15 to 17 health of nukage, over PLACE_SECRET_REACH, and in the sweep it is
      looked at only on top of items, where no fix counts, and set aside for PLACE_SKIP -
      open (J).
  - J. An explorer's secrets far off (the user: "E4M1 is a very compact map, one of the
    smallest in vanilla, so the bot should be willing to go anywhere"; "limited, but 8x").
    PLACE_SECRET_REACH 4096 to 32768. And a place looked at on top of an item, where no fix
    counts, is no longer set aside for PLACE_SKIP and a try when it has no way there, but
    looked past for ITEM_SKIP_TICS (`k_brain.c` ConsiderPlaces). The detour still prices
    the nukage on the way at 15 to 17 health, of which the runs took about none - left.
    E4M1 without monsters, 3 salts: the secret
    room gone to at 8 s in each (6506 units out of the way, through lift 75), left by its
    teleporter; secrets 1 of 2 against 0, 16 of 18 areas against 15, finished in 53.1 to
    53.6 s against 49.3.
  - K. Rockets nearer (the user: "if a bot is relatively healthy, like 80%+ and has 50%+
    armor, it can accept some slight damage from own rocket when hitting a hard enemy",
    then "50%+ health and 30%+ armor"). Two parts, in `k_combat.c`:
    - The flight a rocket needs before it bursts ROCKET_SAFE off the player, as the blast
      measures it (the larger of the x and y distances), was taken on the diagonal whatever
      the way - 271 for the 192 on an axis - wherever the launcher was rated, brought up, or
      the player backed off for it (ShotDamage, RocketRoom, ChooseMove, the BlastCouldKill
      margin; the trigger's RocketClear always judged the way fired). Now along the way to
      the monster (RocketMin, RocketMinTo).
    - Sturdy - health STURDY_HEALTH 50 and armour STURDY_ARMOUR 30 at least - against a
      monster that is not weak, a burst STURDY_SAFE (120) off is enough: up to SELF_BLAST 24
      of the blast where it bursts (16 health and 8 armour under green), more only as the
      player moves toward it (SafeBurst). With so little health that one blast could kill,
      the ROCKET_ROOM margin beyond it stays (E2M8).
    E4M1 with monsters, 6 salts against HEAD: the launcher brought up 16 times against 7, for
    barons at 224 to 354 against 374 to 418, and never hurt by its own blast against one hit
    for 42; finished 2 against 1, the deaths as before in the fights round the blue key's
    room (imps, spectres). Where rockets were fired (6 salts, a log at the press): at barons
    348 to 523 off - the fight keeps a baron 384 off where the room allows - and three at a
    bunched imp about 400 off; none in the band the sturdy rule opens (bursts 120 to 192
    off): nearer, at health about 60 under blue armour, a blast could kill, and the
    ROCKET_ROOM margin held them. Grates: a mid-texture or a blocking line stops neither
    the rocket nor the sight check that judges its path; bars built of sectors stop both
    (RocketClear near the player, BallClear the whole way, each along both of the
    rocket's edges).
  - L. Rockets and the BFG at groups of weak monsters (the user, E4M1: imps and shotgun
    guys behind a grate shot one by one from afar - "as a human player I would definitely
    use my rockets, one rocket can clear a couple of enemies"; then "any group of weak
    monsters - zombieman, shotgun guy, chaingunner, imp and SS, or a combination - of 3+
    deserves a rocket attempt", and 5+ for the BFG). The rockets and cells kept for the
    tough monsters and for the levels ahead had been kept from every weak monster, and a
    weapon was rated by its shot on the target alone. Now (`k_combat.c` GroupOf,
    GroupShot, GroupRating, Kept): a rocket, 10 or more held, at one of a pack of 3 or
    more of those kinds, each within BUNCHED 96 of another (BLAST 128 with the launcher
    up); a BFG ball, 200 cells or more, at one of 5 or more in sight in the cone of its
    tracers. Such a shot is rated for all of them (the blast less the distance from the
    target, or two tracers' worth on each), is not kept from them, and is brought up even
    while the next shot of the gun in hand would kill the target. Only within GROUP_REACH
    640, with no monster of another kind awake within GROUP_CLEAR 384, and never with
    the ammo short for the level's boss. Logged as "bringing up the rocket launcher for
    the imp, 432 units off - a group shot, 3 of them".
    - The first version counted those within 96 of the target alone, at any distance:
      E4M1, the launcher brought up 11 times in 3 runs and fired twice - groups up to 957
      off on the way, gone from sight during the switch; one held 526 off while a spectre
      closed from 266 to 76; and the imps behind the grate, the target another every few
      tics, up for one and away for the next. Hence the pack, the reach and the clear.
    - E4M1, 6 salts: finished 4 against HEAD's 3, the launcher up for groups 11 times, few
      fired - its groups behind the grate and among the pillars are in sight for a second
      at a time. Doom II MAP10 and MAP15 from a pistol start, 3 salts: as HEAD to the tic
      (never 10 rockets nor 200 cells held). The user's E1M5 save (32 rockets), 3 salts:
      all finished in both builds (182 to 250 s against 182 to 218, the difference in the
      sweep for items); 6 group rockets fired, each killing 2 to 4 imps at once. E3M3 save
      (10 rockets): one fired, 3 imps killed. The BFG part is not run yet: no save holds
      it with 200 cells.
  - M. Stuck for good (the user, E1M1 demo run, explorer, secret exit: "the bot got stuck
    ... there were quite some of these already, so I think we need a better solution than
    a targeted fix ... move randomly to a random nearby but safe spot"). At 1:36 the bot
    stood at (281,-3147), on the edge of the 64 square box (sector 36, floor 40) the tall
    techno column stands on by the stairs, its middle over the floor below (-8); every
    route from there pushed the same way, and the step aside (ChooseUnstick) judged every
    way unsafe on the map - another floor, an edge, the column - so none was taken. Three
    stucks, the goal failed, the next goal from the same spot the same, four goals, then
    "GO TO EXIT: no way for now" for good. The map's view and the engine's part there (the
    player hanging over an edge, a box's corner on a wall's end), so a remedy judged on the
    map fails where it is needed. Now (`k_nav.c` StuckLevel, StartWiggle, UpdateWiggle,
    StartEscape, EscapeSpot; `k_path.c` K_Path_Avoid), stuck at the same spot again
    (within 64, within 60 s, whatever the goal), each time a step further:
    - a step aside judged clear on the map, as before; with none judged clear, at once:
    - a wiggle: each of 8 ways, in an order a hash picks, run at full speed for 6 tics and
      judged by how far the engine took the player; the first that takes it 16 off is kept
      on 6 tics more, and the route planned again from there. Ways onto a floor that hurts
      last (the user: "if nukage is the only way out ... accept some floor damage if we
      have no other choice"), at health CRITICAL only once stuck there 3 s. None moving it:
    - a spot 128 to 384 off gone to first, the cheapest by its way, the health its floors
      take and the monsters about it (100 units of way a point), a hash's few units more
      for each so another is picked each time; the crossing the route was making costs
      2048 more for 30 s (avoided if there is another way, crossed all the same if not).
      There, or after 4 s and the way's running time, the route to the goal again.
    Then a wiggle again, and so on; the goal still fails after three stucks, so the brain
    can go for another. The stuck line now tells a floor stood on that is not the one under
    the player's middle ("standing at 40 over the floor at -8").
    - Each step checked with stucks faked every 3 s from 40 to 60 s (E1M1, no monsters,
      explorer, 3 salts): wiggles moved the player 25 to 55 units, the spots were got to,
      all three finished (92 to 98 s). In two of them the real trap came up at 1:00 - the
      north box at (287,-3148), as in the user's run, and the south one at (281,-3315) -
      "standing at 40 over the floor at -8"; the wiggle had the player off within 1.4 and
      1.6 s. The user's salt itself did not repeat it (the run parted at 58 s).
    - Doom II without monsters: 29 of 29, the times as before but MAP23 (the one stuck,
      at 29.8 s, wiggled off rather than planned again: 91.9 s against 91.3).
    - E1M1 to E1M3 with monsters, explorer, secret exit, 3 salts against HEAD: two of the
      three E1M1 runs on HEAD fell into the same trap - the south box from 1:02 to 5:21
      (72 stucks, 18 goals failed, the level ended at 366.8 s) and the north one from 1:42
      to 3:20 (36 stucks, 9 goals failed, 245.4 s); with the ladder, one stuck each, the
      wiggle had the player off at once, finished in 93.8 and 118.5 s. E1M2 and E1M3 as
      HEAD to the tic, but one E1M2 run with a wiggle (255.2 s against 250.4).
- **Runs are not exactly repeatable** (found 2026-11-10): the same source and configs gave
  different outcomes in different sessions (E3M9 salt 71: finished, then dead at 204.9 s;
  MAP05 salt 71 finished in 255 s, then 216 s), though one exe run twice in a row repeats
  itself. Nothing in Karp decides by the clock; a likely cause is the engine building
  commands ahead in real time (several at once under load), Karp predicting from the state
  at each. Builds are compared side by side in one session (ab.ps1), over several salts.
  Even so, one exe run twice at once can part in a close fight (MAP06 salt 7: at 5.2 s, one
  run dead at 20.1 s, the other on): a map where the builds differ is run twice on each, and
  the logs compared at the first line they part - a new decision there is the code, a few
  units' drift in a fight is not.
- **Navigation, left for later** (the user: no navigation or geometry changes while fights are
  the focus):
  - E4M2 (both builds, every salt): the normal exit (line 593) has no route at all; the
    secret exit's and the cage lift's (618) are blocked by steps of 144 to 160 out of the
    nukage pit (sector 4, floor -128) and a jump at (-16,823) that does not work; the bot
    walks about and dies in the pit at 10 s, or idles. The telefrag of its Cyberdemon (the
    WR teleporter at (160,992), its booth opened by walk-over line 613) waits on this. Done
    (2026-11-22, above: "E4M2, the lock" - run-ups up stairs).
  - Steps across a strip narrower than the player (the user, E2M7: a box of shells on a crate
    in the north-east room, up small crates 16 apart, never gone for). The first small crate
    (floor 16) and the big one (32) are 8 apart, the room's floor (0) between them in a cell
    256 long that runs on into the room, so the thin-cell rule (`K_Map_CellFloor`) leaves it at
    0: a drop, then a step of 32. The engine stands the player on the highest floor under its
    box, so it steps 16 straight across. Done (2026-11-17, `k_jump.c`: `StripBeyond`): the
    jump search, whose runs already step as the engine does (the highest floor under the box),
    also tries edges the floor drops 24 or less across where, within the player's width beyond,
    a floor rises too high to climb from the lower one but within a step of the takeoff; the
    run decides as for any jump. E2M7: 14 jumps more (24 to 38), 5 edges more tried, 1 ms -
    the room floor and the first crate onto the second (32), it and its step onto the top
    (64); from a pistol start, salts 443 and 13, the box gone for by the run up the crates and
    picked up at 1:05.9 and 0:57.6 (head: no way there).
  - E1M7's gap and E2M8's start: done, above.
  - MAP05 riding a lift up and dropping off it, over and over; MAP06 teleporting to and fro
    between two pads.
  - E1M8 stuck by the shotgun at (-160,864) (at (144,885), twice), fists against demons.
  - MAP14: every goal failed at once from beside a shotgun picked up at (322,-30) - the walk-over
    line 1236 not among those tried for tag 19, a moving floor (sector 123) in the way for that
    moment (the idle retries now cut the wait to 5 s).
  - Coasting when a goal ends (the user, MAP20: stuck in a tight corridor, no way out): the
    walk-over line 671 crossed at speed, the brain only waiting for the lift it lowers, nav
    stopped steering and the bot coasted on 64 units off the ledge into the channel below
    (sector 2, 96 down, a floor that hurts 20, no way out) and burned. Wanted: brake to a stop
    when the route ends or is cleared, not coast.
  - MAP06 near the end (the user: sliding slowly along the walls): from (2144,-352), after a
    teleport, about 680 units to the next teleporter took 9 s, nothing logged (no hold, duck,
    dodge or fight); the same stretch had "stuck at (2002,-287)" earlier. Not seen again in a
    run that took another way; to look into with a trace. Seen again (2026-11-04, the user;
    the build before the creep change): 4:06.5 to 4:15.3, a demon targeted at 503 units,
    nothing else logged. The same run held the full 20 s creeping into area 12 at (1728,1696)
    (3:04-3:24), probably the corner cut fixed since.
- **Rockets and cells, for later** (the user, 2026-11-26, after an Episode 2 explorer run; to be
  designed together with more rocket use, nothing done; log copy scratchpad `user-e2c`):
  - **Cells spent on lone cacodemons.** The plasma rifle went at single cacodemons and a few
    imps down to 20-30 cells, and E2M9's barons were met short of cells. The rules at play:
    rockets and cells are one pool of damage (a cell 18, a rocket 96, a rocket only once the
    launcher is held); the carry for the levels ahead (`CARRY_DAMAGE` 2000) is only 111 cells or
    21 rockets, and above it a monster between the tiers gets them freely. E2M4: no launcher
    yet, 334 cells at the start, everything above 111 spent on 7 single cacodemons and a baron.
    E2M9: 98 cells kept for the 4 barons as meant, until the launcher came with about 25
    rockets (720 of damage to 3120: "for anything again") and the last 40 cells went into
    cacodemons. E2M6-E2M7: 20-55 cells, but 31-57 rockets kept the pool at 3300-6200, so the
    plasma went at cacodemons 11 times, while the rockets, held back by the room they need
    (`RocketRoom`), went from 31 to 57 almost unused. The user: 100 cells and 30 rockets are
    better than the other way round. The weak-monster rule held (imps and zombiemen got the
    chaingun; demons the plasma only in a pack of 8 - pressure). Directions: cells judged on
    their own; a higher cell carry; a lone monster between the tiers fought like the weak ones
    unless pressed; rockets before cells at cacodemons when there is room.
    Done (2026-11-27, the user's design: "plasma and rockets, while both powerful, serve a
    different purpose"; `k_combat.c`: `CARRY_ROCKETS`, `CARRY_CELLS`, `CarryOf`,
    `UpdateReserve`, `KeptFrom`): rockets and cells are kept each on its own - for the levels
    ahead 12 rockets and 120 cells (about one baron's health and two), and for the tough
    monsters left each while its own damage is no more than their health. The carry counts
    what the next shot would leave, so the BFG (40 cells a ball) is kept below 160 (E3M3: balls
    at lone cacodemons took 134 to 94, 140 to 100). Logged by ammo: "cells kept for the levels
    ahead - 98 in hand, up to 120", "rockets kept for the tough monsters left - 7 in hand,
    ...". The user kept the rest as is: above 120 cells the plasma rifle goes at a lone
    cacodemon freely ("if we have plenty of cells, let the bot use them"), and the group rocket
    shot still needs 10 held, below the 12 kept. Demo mode, explorer, salts 443, 71 and 7:
    E2M1 on, 15 min, all to E2M4 - below 120 cells the plasma rifle came up only crowded or
    with the shotgun short of shells, above it at cacodemons and demons, 216-298 cells at
    E2M4's start; E3M1 on, 15 min - "rockets kept, 7 in hand" beside "cells for all but the
    weak monsters again, 139 in hand", the launcher and the rifle at barons from the reserve,
    one death on E3M4 (a crusher or a floor that hurts); E3M3 from a pistol start, 7 min,
    after the BFG fix - no ball at a monster that is not tough below 160 cells but beset (one
    at an imp when the shells and bullets ran out: the game's own switch, nothing else to
    fire).
  - **Rockets at distant packs.** The user saw good chances to fire rockets into packs of
    monsters far off, the chaingun chosen instead. The idea: with rockets to spare and a pack far
    away, weak or tough, a few rockets sent their way. (Today's group shot, `GroupShot`, is for
    3+ weak shooters within 96 of each other, `GROUP_REACH` 640 at most, nothing of another kind
    awake within 384, 10 or more rockets held.)
    Why the launcher was so rarely up (a temporary tally, 2026-11-27, demo explorer, salts 443,
    71, 7, 15 min each; the first rule that kept it down, of the tics with a target and rockets
    held): E2M6-E2M7 - in use 8%, no rockets at weak monsters while the arsenal goes on 46%,
    the 12 carried 16%, too near 14%, no room 6%; E3M1-E3M4 - in use 3%, the tough monsters'
    reserve 45%, the carry 22%, too near 10%. Counting every rule that held, too near 55-57%
    and no room 69-71%: most fights are close. The 34 switches to the launcher and back in E2
    came from a cacodemon or a demon at 300-400 closing inside the safe distance during the
    0.9 s switch (`ROCKET_ROOM` 64 is gone in 0.4-0.7 s) - not fixed here.
    Done (2026-11-27, the user's design; `k_combat.c`: `VOLLEY_PACK`, `UpdateVolley`,
    `BeginVolley`, `VolleyDamage`): a volley of rockets at a pack far off. The near group shot
    stays as it is, "for a good show with gibbing"; "the distant group is to save ammo and damage
    tough monsters (or gib weak) before they become a threat".
    - **The pack:** any mix of monsters, lost souls too ("distant lost souls are not a threat. We
      can lose a rocket at most, but not health"), awake, not fighting another, each within 192
      of another (chained, as the blast measures it: far packs spread), 3 or more; the rockets go
      only at those that are a threat - that can come at the player, shoot bullets, stand where
      the route goes on, or are the boss fought from afar - not merely because the player is
      comfy (MAP13 with `-karpidfa`: 16 of 28 volleys went at packs behind Downtown's windows and
      up on its ledges, unable to come, and they were gone from sight before the launcher was
      up). Within 1024
      (vanilla's rocket autoaim; the user would go further - "pumping rockets into distant
      monsters even behind the reach of autoaim" - but beyond 1024 rockets fly level, take 1.5 s
      and more to arrive, and targets are only picked within 1024 today; the user: start with
      what is simpler, adjust after real fights). Nothing awake within 512 of the player to
      begin, the pack itself too, and within 384 to go on: the launcher takes 0.9 s to come up,
      and in the first E2M6 runs 5 of 6 volleys, begun at packs whose nearest was 394-428 off,
      were broken off by one of them within 384 before their first rocket - the gun brought back.
    - **The rockets:** only those to spare - beyond the 12 kept for the levels ahead and, at a
      pack with no tough monster in it, beyond the tough monsters' reserve; whatever else is kept
      from the monsters in it (the weak-monster rule). Never with the ammo short for the level's
      boss, unless it is in the pack. The Cyberdemon and the spider mastermind take no blast.
    - **How many:** planned once, as it begins, never recalculated ("the pack might spread"): the
      pack's health over what one rocket at the best member would do - the hit as often as it
      lands (1/(1 + distance/512)) and the blast on the others that would see the burst - no
      more than there are to spare. "If I see 5 distant imps, maybe 2-3 rockets. If 30 barons,
      shoot all 20 rockets." Each rocket goes at the member it would do the most at, picked anew
      as the one before leaves; the best must catch 2 of the pack, or none is begun.
    - **A fight:** the route waits while it fires (on the way, with 128 health or less and no
      armour, no rocket is fired at all - `BlastCouldKill`).
    - **One of the pack coming** within 384 gets the rockets first, then the rest of the pack
      again (the user: "if there is a demon from the pack running towards the bot, we can clear it
      with a rocket (maybe absorbing some damage) and keep pushing rockets into the rest of the
      pack"): while a volley is on, its pack gets the sturdy burst distance (`SafeBurst`: 120
      instead of 192, at 50 health and 30 armour or more) as the tough monsters do; the one aimed
      at keeps the aim while it comes.
    - **Over** once all are fired; broken off when the pack spreads out (the best rocket would
      catch 1, or do less than half of what each was planned to - judged as each rocket leaves or
      the one aimed at dies; one gone from sight only hands the aim on), none of it to fire at for
      1 s (the launcher alone takes 0.9 s to come up),
      no rocket fired for 3 s, something awake not of the pack within 384 ("any new threat in the
      close proximity interrupts the distant attack"), one of the pack too near for any rocket
      (then fought as any), health CRITICAL, a run for an item, a retreat, or the rockets down to
      those kept. Out of the way of a projectile it only holds fire. No volley at any of that
      pack again for 5 s - the last 64 such monsters remembered, not the last pack only (two packs
      took turns, three volleys in 4.5 s and no rocket).
    - **Logs:** "rocket volley at a pack of 5 (imp and cacodemon), 610-790 units off, 420 health -
      3 rockets of 18 to spare, 140 each, 3 caught", "rocket volley over after 4.1 s - 3 of 3
      fired, 2 killed; all fired", and at the level's end or death "rocket volleys this level: 2,
      5 rockets fired, 3 killed meanwhile". The status line: "rocket volley at a pack of 5, 1 of 3
      fired - the imp, 702 units".
    - **Tests** (2026-11-27/28, demo explorer, salts 443, 71, 7, 15 min): E2M6 on, the first
      build - 6 volleys, none fired (5 broken off by the pack's own members within 384, hence the
      512 start). Doom II MAP13 on with `-karpidfa` - 26 and 28 volleys, 8 and 11 rockets fired,
      2 volleys all fired (one rocket, 3 killed); 14 and 16 lost from sight (packs that could not
      come, hence the threat rule). With the threat rule: MAP13 1 volley in 7-8 min a run (6 games
      at once, half speed), E2M6-E2M7 none; no deaths, the levels as before. The user: fine as it
      is - "we don't need to force shooting at packs", it fires when it can. Salt 7 died twice
      on MAP13's yellow-key ledge (1478,-2846) in the runs before, standing 11 and 46 s after the
      key with imps shooting from where they could not come - not the volleys; open.
  - **Daring with rockets** (the user, 2026-11-28, from playing: "I'm tempted to use rockets due
    to their damage as long as I have reserve ... I have health OR I know there is a health to
    collect on the map ... I'm happily shooting rockets around, even if I get hurt"; for the bot
    "more bold but try to stay safe ... to just see more rockets used in the run, not the runs
    being dominated by rockets"). Done (`k_combat.c`: `DARING_HEALTH`, `UpdateDaring`,
    `SWITCH_RAISE`, `ChaseSpeed`):
    - **When:** more rockets held than are kept (the 12 for the levels ahead, the tough
      monsters' reserve: the user's "plenty means above reserve"), and health OK - or LOW with
      the health lying in reach (each health item the bot may go out of its way for, what it
      would give less what its guards would cost) bringing it to 85, the OK mark; never
      CRITICAL. Logged as it begins and ends: "daring with rockets - 31 in hand, 12 kept; health
      OK (100), 0 more lying in reach".
    - **What changes:** the weak monsters get rockets too (the weak-monster rule of the carry is
      lifted for rockets); but one alone - the whole weak tier now, demons and spectres too, not
      only those with 100 health or less - never has the launcher brought up for it, only
      finished with it in hand at a quarter of its rating ("if I have rocket launcher selected
      ... and there is just a single zombieman left, we can finish it with rocket no problem. but
      do not select rocket launcher explicitly for a single zombieman/imp"); and every rocket may
      burst at the sturdy distance, 120 instead of 192 - up to 24 of its own blast ("just 24. 48
      is probably too much for a bot") - at 50 health, the armour not needed. Never a blast that
      could kill, never with a lost soul near.
    - **The switch-and-back, for all:** the room to bring the launcher up now counts the target's
      run at the player over the switch while it closes in - 40 tics (16 down, 16 up, 8 before
      the rocket leaves) at its kind's chase speed: about 107 units for an imp, a cacodemon or a
      baron, 200 for a demon.
    - Not done, to try on its own: leading projectiles by their flight time (rockets are aimed
      where the target is as fire is pressed; at 700-1000 units a walking imp moves 100-140 in
      the flight).
  - **The BFG's spray, stayed for** (the user, 2026-11-28, watching MAP13 with `-karpidfa`: a
    ball at a pack of revenants, then the bot hid behind a wall and the tracers were wasted;
    "they shoot BFG and try to keep the eye-contact with monsters until the ball explodes and
    rays do the damage. So instead of hiding humans usually try to dance and avoid the
    bullets"). The 40 tracers leave from where the player stands 16 tics after the burst,
    within 45 degrees of the way the ball flew, whatever the facing; press to spray is about
    1.8 s (30 tics' wind-up, the flight, 16). What overrode the old hold (the burst kept in
    sight, fight steps losing it scored less): ducks set the move themselves (0:51.9, a duck from
    a revenant missile, the spray at 875 found nothing), and the BFG was pressed with a duck due
    (1:22.8: the ball left 30 tics later into the wall ducked behind, burst 28 off). Done
    (`k_combat.c`: `BFG_SUFFER`, `DuckDespiteBfg`, `BfgCone`, `BfgKept`):
    - **Committed from the press to the spray:** no duck is begun - the fight steps out of the
      way instead ("we need to run from the homing rockets") - but from an arch-vile's flame
      (no step escapes it), from the spider mastermind's bullets beyond 512 (the user: "from a
      distance, we'll be getting serious damage for a couple of seconds. But if the shot is from
      a moderately close distance it's better to suck the damage and let the traces hit"), and
      from a blow whose worst hit, the armour's share taken, could kill (a revenant missile's
      80, an arachnotron ball's 40, a Cyberdemon rocket's 160 and its burst, the spider's 45).
      Logged: "the BFG's spray to come - not ducking from the revenant missile (hit in 29 tics),
      dodging instead".
    - **Not pressed where it cannot be stayed for:** ducking, one of those ducks due within the
      wind-up, retreating, running for an item.
    - **What is kept in sight:** a fight step scores the hold less by the share of what the
      spray would find it loses - the burst, and each monster in the tracers' cone in sight now.
      And the spot fought from beside cover is not moved meanwhile (a new one 224 off was run to,
      the burst lost from sight).
    - **Test** (MAP13 on with `-karpidfa`, salts 443, 71, 7, 15 min, before the cover-spot
      freeze): 23 ducks skipped for a ball; sprays that found something 28 of 58, 51 monsters in
      all (the build before: 25 of 52, 34; the one before that 37 of 79, 74) - about half find
      nothing in every build, many of them balls that killed their only target. Deaths 2, neither
      the commitment's: an arch-vile's flame with no cover in reach (MAP14), the yellow-key ledge
      (MAP13, as before).
    - Idea for later (the user): the ball fired into a wall close by, the player stepping out of
      cover for the spray only.
  - **Stalls in the MAP13-MAP15 test runs** (2026-11-28; the user: "if we have a known stall, we
    need to fix it" - only the known ones, no regression run to look for more):
    - **MAP13, the yellow key's ledge** (1478,-2846; 6 deaths in 15 runs of salts 7 and 71): the
      ledge is jumped to from the top of lift 20; on landing an imp below, 50-70 off, could claw
      up where the shots could not find it, and the bot stepped away from its blows - the route
      waiting - but a step away goes on until the monster is 160 off (`BLOW_SAFE`), which the
      ledge does not allow. It never ended: the bot stood 11 to 46 s, its fellows' fireballs
      undodged (the step away keeps the missile dodge out), until killed. Now a step away goes
      on only while some way gets 8 further from it (`BLOW_GAIN`), for 3 s at the most
      (`BLOW_MOST`); else the route goes on for 2 s, as with no way at all (`BLOW_NOWHERE`):
      "no way further from the imp, 58 units off - on along the route for 2 s".
    - **MAP14, The Inmost Dens (the user saw it)**: doors 329 and 123 open from walk-over
      lines and shut again; with fights on the way the bot missed them again and again, and at
      1:11 every goal through them failed at once - the lines worked 3 times lately
      (`MAX_TRIGGERS`) were no fix any more - and the idle retry, doubling up to 8 times 5 s,
      waited 40 s ("it looked like it didn't know what to do, stayed still, then fought a monster
      after it approached, then stayed still again"); at 1:51 the same lines opened the way at
      once. Now while idling the lines are worked however many times they were (`LineWorks`),
      and the idle retry doubles once at most (`IDLE_DOUBLINGS`): 5 s, then 10.
    - **Tests** (`-karpidfa`, 15 min): MAP13 salts 7 and 71 - salt 7 met the very spot ("no way
      further from the imp, 50 units off - on along the route for 2 s", the key picked up 0.2 s
      later), both finished MAP13 and MAP14, no deaths; MAP14 salt 443 - the doors missed in
      fights as before, every goal failed at once at 0:24.1, planned again at 0:29.1; the level
      finished in 236 s (the run that stood 40 s: 308 s). No stretch without a brain or nav line
      outside fights longer than 20 s in either.
- Left out for now: sound (what a shot wakes, for sneaking past), provoking infighting, BFG
  tricks, predicting where monsters walk beyond a few tics.

### 7.9 Done so far

- **The condition** (7.1) is worked out every tic and shown on a line of its own under the status
  line, every need side by side, ammo as b(ullets), s(hells), r(ockets), c(ells) (the user: the
  long form did not fit); changes are logged. Marks: health LOW below 75 until above 85 (the user:
  at 50 the bot looked anything but comfy, and below 75 none of a medikit's 25 is wasted),
  CRITICAL below 25 until above 35; armour LOW below 25 until above 40; ammo LOW when no ammo the
  player has a weapon for is at its low mark (bullets 20, shells 5, rockets 3, cells 40), OK again
  above 30, 8, 5, 60; firepower LOW when no strong weapon held (the shotguns, the chaingun, the
  rocket launcher, the plasma rifle, the BFG) has its ammo at the low mark - the pistol is the
  best the player has, however many bullets - OK again at the OK mark (7.8, C1).
- **Items** (7.5, `k_items.c`): every item lying in the level, told by its sprite as
  `P_TouchSpecialThing` tells it, found by place and sprite each tic, and worth what picking it
  up would give now: health below the most it may reach, armour better than what is worn (a
  third of the damage taken off for green, a half for blue), ammo below the most carried (a
  round of bullets 0.15, shells 0.8, cells 0.2, rockets 2, about the ratio of their damage; a
  quarter for ammo no weapon held fires; half when dropped), a weapon not held (40 to 80, twice
  that while nothing better than the pistol is held: pistol starts), a backpack, power-ups. Ammo
  below a comfortable level (80 bullets, 25 shells, 100 cells, 10 rockets) is worth more a round
  the less there is, up to 10 times at none (the user, MAP03: with six shells - not LOW - the bot
  left the shotguns the shotgun guys dropped, and met the imps with the pistol). With no monster
  left, weapons, ammo and the fighting power-ups are worth nothing. Items within 64 of one
  another count together (MAP02: three stimpacks side by side were left at 25 health as worth
  10 each). On the console's map (Items overlay): bright when worth a detour, red-edged when
  guarded.
- **Pickups on the way and detours** (`k_brain.c`, GET <item>): the worth, weighted by need,
  is how far out of its way the player may go: 8 units a point, and 8 more for each 25 the item
  is worth (the user, MAP03: blue armour at 0% was passed by 1424 units off, any detour then
  capped at 400; a clip gets a step aside, a medikit at 80 health 290, green armour at 0% 620,
  blue armour, a soulsphere or a first chaingun the most, 3000 units, about five seconds' run).
  Health weighs 3 at 75 health, rising to 6 at 25, and 12 at CRITICAL, any length then (the
  user: a minute or two back to the start beats dying); ammo weighs 3 when LOW; armour twice
  when health is not OK. Once a second, while the player follows a route (not working a door,
  lift or switch, not jumping), the 2 most promising (4 when CRITICAL) are routed, there and on
  to where the route goes; the one with most to spare goes on top of the chain, and when picked
  up the goal below is planned again. One with no way there or none on is skipped for 10 s. A
  switch's use is not counted twice for a detour taken before it. One detour at a time; and an
  item is no fix for the goals below it, so their having a way drops neither it nor the fixes
  pushed for it.
- **Items behind a fix** (the user, MAP04: the shotguns dropped behind bars, a box of shells and
  a super shotgun behind doors switches open, were all skipped as "no way there", over and over,
  and the bot met the imps with no shells): out of a fight, an item behind one fix the brain
  knows - barrels in the way, a door or bars a switch or walk-over line opens; never a key, nor a
  fix that needs another - is gone for through it. The detour counts the way to the fix's
  nearest spot, on to the item (blocked only where that fix opens it: the bars of one sector are
  a crossing each, twelve there) and on, and 300 for the work. The item goal then plans as a key
  does: blocked, it pushes the fix first. MAP04 then finished with every monster killed (116.6
  s, 100 health): the bars' switch and the shotgun behind them, the box of shells, the super
  shotgun.
- **Dashes** (the user, MAP03: the chaingun a chaingunner dropped lay near, and the bot fought on
  with the pistol): in a fight, items worth breaking it off for are looked for too, within 400
  units of detour - a weapon not held, and the ammo running out (the best weapon held below its
  LOW mark with nothing as good left to fire, or any while ammo is LOW), from ammo, a weapon or a
  backpack; health only when CRITICAL, at any length. Going for one, the fight is broken off once
  it is within 400 (as fleeing, 7.4), the player shooting on the way - but only while no monster
  it can see is within 128: through monsters close by, the fight comes first (the user, MAP02:
  dashing for the super shotgun, the bot walked into a room of zombiemen and shotgun guys 40 to
  90 off, fighting none of them, and died). MAP03: the start shotgun 10 units off, a dropped
  shotgun 182 off with shells running out, a dropped chaingun 386 off.
- **Monsters as ammo** (the user, MAP03: a shotgun guy is four shells for one): the target's
  score counts what it drops, by what that would be worth now: a whole time more for each 25,
  up to twice (MAP04: at three times, a shotgun guy 445 off was shot at, missing, while a
  zombieman stood in the way and held the bot 1.1 s). A monster within 96 - in reach of its
  blows, or in the way - scores four times more and goes first (7.3 point 4).
- **Blows that cannot be answered** (the user, MAP03: an imp at the top clawed the bot riding the
  lift up for 25; vanilla's blows reach any height): out of a fight, hurt in the last second by a
  monster within 96 that the shots cannot find, the player holds the route, even waiting at a
  door or lift (the action begun again after), and steps the walkable way furthest from it until
  it is 160 off, where the autoaim may find it. With no walkable way (a lift going down, the
  floor around too high) it rides on, and blows are left to the route for 2 s
  (E3M3: on a ledge 64 wide over an imp, stepping away and the route took turns every few tics,
  the route back to the edge each time, until the imp clawed the bot from 155 to death; the
  route's way down meets it level, where the shots find it). Very high lifts stay a risk.
  Stepping away, from blows or a blast, a spot need be no further from an edge than the player
  already is (MAP03: on the very edge of a pit, a demon below - blocking the drop, things block
  at any height - bit the bot to death; every spot was within 24 of the edge, so none would do).
- **Danger around items**: what the monsters guarding an item would cost in health is taken off,
  weighed as health (the user, MAP02: four stimpacks guarded drew a fight a lonely medikit would
  not have). The guards are the live monsters within 1024 that could see the player at the item
  (in full within 512, less beyond; asleep and facing away, half), each by a rough cost per kind
  (zombieman 5, imp and demon 8, shotgun guy 10, cacodemon 15, chaingunner 20, revenant 25,
  baron 30, arch-vile 50, Cyberdemon and Spider Mastermind 100). Nothing is worth more health
  than is left. Looked at about once a second; an item guarded more than it is worth while the
  player goes for it is dropped, and skipped for 10 s. Only the danger going there adds counts:
  the monsters that can see the player where it stands are fought anyway (the user, MAP04: the
  shotgun lying in the opening fight was given up as guarded by the shotgun guys being fought,
  and the bot fought on with the pistol); and while nothing better than the pistol is held, a
  weapon's guards count a quarter (the user: with the pistol alone, run for it).
- **Pickup spots**: an item is picked up when the player's box overlaps its square, within 36 on
  each axis; where the player cannot stand at it, the nearest spot within 34 (steps of 2) clear of
  walls and solid things. An item no spot touches (under a tree) is out of reach; under a barrel,
  until the barrel goes. Reached while still falling onto it, it is picked up on landing, not
  failed in the air (MAP03: a box of shells at the foot of a 64-unit drop).
- **Fleeing** (7.4): at CRITICAL, going for health breaks fights off. MAP02: hit down to 24 in a
  fight while on the way to a medikit, the bot broke off, ran 209 units for it shooting on the
  way, and was at 49 0.7 s later.
- **A switch whose mover is busy** (a door closing by itself) is waited at and pressed once the
  sector stops: `EV_DoDoor` and the others skip a sector that has a mover, so a press then does
  nothing (MAP02: switch 102, pressed while door 30 closed, counted as having moved it, three
  times, and was used up). The brain likewise waits for such a sector before it counts what the
  line did.
- **Never stuck for good** (follow-up 11, done by time) and **stepping aside when stuck** (3.4).
- **CRITICAL, at once**: health turning CRITICAL looks for health that tic, not within the second
  (MAP02: a demon bit the bot 0.9 s after, before the next look); and a guarded item is not
  ruled out for costing more health than is left, since staying in the fight costs as much
  (MAP02: at 9 health every medikit near was guarded by a shotgun guy, and the bot stayed).
- **Barrels** (7.3 point 9): hazard, weapon, trap and in the way, with a yellow ring on the
  console for the one shot at. MAP02 with monsters: four barrels set off for their blasts, trap
  barrels popped ahead, one blast stepped away from, no barrel damage; MAP23 without monsters
  finishes (68.7 s, 103 health), the exit barrel set off through a barrel of its chain.
- **Clearance inside a solid thing** (`K_Graph_Clearance`): a point inside a thing's square
  counted as clear (MAP23's burning barrel before door 5); now 0. Door and lift press spots
  slide clear of solid things (3.4).
- **What the bot sees** (7.2): every monster and projectile each tic, which monsters the player
  can see and which its shots would find; on the console's map (Monsters overlay) and in a Combat
  section of the Bot tab. Hits taken, monsters dying and the player's death are logged (`COMBAT`).
- **Shooting on the way** (7.3, `k_combat.c`): the target scores by the kind's threat
  (hitscanners first), awake, attacking, near, little turning to it, a little for being the
  target already and for being wounded (the user: a zombieman came up a corridor unshot while
  the bot kept to a wounded monster further off). None further than 1024, asleep ones only within
  512. Aimed at where it will be when the command runs; fired once the facing after the
  command's turn is on it, and the shot along that facing would not meet a wall (it can graze a
  corner the centre is clear of, the user). The weapon is the one doing most damage a tic,
  counting no more than kills the target; the shotgun's rating falls off beyond 400, the super
  shotgun's beyond 300; another weapon is brought up only at twice the rating and 3 s after the
  last switch, unless the one in hand cannot hurt the target (with a gain of 1.3, 24 switches in
  a minute on MAP02), or rates three times as much: then 1 s (MAP02: the pistol, up for a
  shotgun guy 630 off, stayed 2 s more against zombiemen and shotgun guys 40 to 90 off). Five
  shots without a hit and the target is left alone for 2 s (the user). A target lost and found
  again within 2 s is no new one: the time unhurt and the misses count on (MAP03: a spectre in a
  pit, a sliver of it over the rim as it moved, was lost and found 42 times in 30 s, each time
  anew, never left alone, and the fight never ended).
  No weapon is brought up while the next shot of the one in hand should kill the target (MAP02:
  rated no more than kills it, the super shotgun looked slower than the pistol against a wounded
  shotgun guy 158 off, and was put away for it): in Doom a switch takes time, and mid-fight it is
  for when it really pays (the user; in Quake switches are instant).
  The pistol is the last resort (the user, MAP03: it was brought up for imps, and a chaingunner
  was closed in on with it): it rates a quarter, and is put away after 1 s, unless the target is
  640 or more off (512 with the pistol in hand already, or it flips at the edge) with no more
  than 100 health left (sniped at: a
  zombieman, shotgun guy, chaingunner, imp, SS or lost soul, or anything worn down that far;
  never a Spider Mastermind or a mancubus, which would take too long; never one closing in -
  32 units nearer in the last second, of itself - which is soon a fight (at first: never one
  hunting the player, but every awake monster does, so sniping never happened) - MAP04: the
  pistol came up for an imp 646 off as
  the imps closed in, the shotgun again 1.4 s later, and the bot died 2 s after; MAP02: shotgun
  guys sniped at 650 to 730 off walked into a fight within a second or two), or nothing but the
  bare fist can hurt it; barrels out of a fight are popped with it still. Zombiemen and shotgun
  guys get no more than that (MAP02: with the pistol theirs at any distance, it stayed up 40 s,
  the super shotgun rating no better against them). Sniping only with the area clear for 3 s:
  no fight on, no awake monster in sight within 512; mid-fight the player shoots with what it has
  in hand (the user, MAP02: snipes right after a fight ended, the pistol up and away again within
  a second or two). The bare fist (no berserk) comes after it, at a quarter
  (MAP04: the shotgun ran dry with an imp 53 off, and the fist, tied with the pistol and first in
  the list, came up).
- **Facing** (7.4): nav takes combat's aim wherever it does not need the facing: not running a
  jump (and coming up to one, it faces the jump: on MAP02 a run-up begun facing a shotgun guy
  left the edge at 13.2 units a tic and fell short), not pressing at a switch, door or lift; on
  a lift ride it aims, unless the ride ends in a jump.
- **Battle mode** (7.4): a target in sight for 8 tics in a row, awake within 512 (or asleep and
  near), stops the route (`K_Nav_Pause`); the player strafes side to side within 128 of where the
  fight began, keeping the target where its shots find it and open floor before a passage (the
  user saw it peek in and out of a corridor), backing away from awake monsters within 192, never
  over a drop or onto a floor that hurts. A second with nothing worth shooting and nav plans its
  route again from where the player is. With a reach of 768 and no steady-sight rule, monsters
  420 units off showing through a window for a tic or two stopped the bot 58 times on MAP02.
  A target not hurt for 5 s in a fight is left alone for 10 s.
- **On death** the run stops with `-quitonexit` (the user); the regression script's `-Monsters`
  plays at `-skill 3` and reports kills and deaths.
- **Results**, `-skill 3`: MAP01 in 31.7 s, 95 health, 11 of 19 killed (shooting on the way
  alone: 9.2 s, 77 health, 3 killed, stuck once on a zombieman in the way). MAP02 in 97.3 s, 16
  health, 60 of 70 killed, CRITICAL for its last minute (without battle mode it died at 15 s,
  walking into a group of shotgun guys). MAP03-MAP05 died within 13 s with shooting on the way
  alone, not tried since. With pickups, danger and fleeing: MAP02 in 110.7 s, 60 health, 60 of 70
  killed, health detours at 57 and 24 health. With barrels: 108.7 s, 29 health, 58 of 70 killed,
  through the trap after the red key (rooms of monsters open on a narrow space) on three
  CRITICAL escapes. The `-nomonsters` regression finishes all 28 maps;
  pickups change some routes on purpose (soulspheres on MAP05, MAP08, MAP11, MAP27, MAP29; armour
  on MAP09, MAP11, MAP17, MAP20, MAP28; medikits on MAP24 and MAP25).
- Seen, not fixed: a run-up was still slow once while aiming (13.0 units a tic at the edge on
  MAP02, though it landed).
