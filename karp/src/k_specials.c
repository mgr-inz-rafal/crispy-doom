//
// DESCRIPTION:
//	Karp's knowledge of what lines and things do. The line specials are
//	the vanilla ones (p_switch.c P_UseSpecialLine, p_spec.c
//	P_CrossSpecialLine and P_ShootSpecialLine); keys are recognised by
//	sprite, as P_TouchSpecialThing does.
//

#include <stdlib.h>
#include <string.h>

#include "SDL.h"

#include "d_loop.h"
#include "doomdata.h"
#include "doomstat.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_state.h"

#include "k_combat.h"
#include "k_graph.h"
#include "k_icon.h"
#include "k_specials.h"

static const char *key_names[K_NUM_KEYS] = { "blue", "yellow", "red" };

// Per sector, its range in trigger_lines.
static int *trigger_first;
static int *trigger_count;
static int *trigger_lines;

// While building: which line moves which sector.
typedef struct
{
    int sector;
    int line;
} pair_t;

static pair_t *pairs;
static int num_pairs;
static int pairs_capacity;

// Per line, its range in mover_sectors: the sectors it moves (no manual
// door's: K_Specials_LineCages).
static int *mover_first;
static int *mover_count;
static int *mover_sectors;

// Cages (K_Specials_Cage): the level's sectors joined where a monster can
// get from one to the next - over a two-sided line that does not block
// monsters, between sectors open now (ceiling CAGE_OPEN or more over floor,
// and so the opening between them), or a door a monster opens by itself
// (p_switch.c lets monsters work 1 and 32 to 34, never a secret line) -
// make groups. A group of at most CAGE_SECTORS, CAGE_SPAN across at most,
// that the player is not in, is a cage: what is shut in it stays there till
// a line opens a sector shut on its edge - a monster closet (MADDOOM's
// E3M6: a baron on each of two medikits, behind sectors 56 and 57, zero
// high, which walk-over line 321, the yellow key room's threshold, lowers).
// Steps are no matter: a monster floats over them, or comes round. Worked
// out again at most once a tic, as it is asked for.
#define CAGE_OPEN (24 * FRACUNIT)
#define CAGE_SECTORS 8
#define CAGE_SPAN (768 * FRACUNIT)

static boolean *monster_door;   // per sector: a door a monster opens itself
static fixed_t (*sector_box)[4];    // per sector: its bounding box (BOXTOP...)
static int *cage_root;          // per sector: its group, union-find
static int *cage_size;          // per root: sectors in the group
static fixed_t (*cage_box)[4];  // per root: the group's bounding box
static int cage_tic = -1;       // gametic they were worked out for

static void AddPair(int sector, int line)
{
    if (num_pairs == pairs_capacity)
    {
        pairs_capacity = SDL_max(pairs_capacity * 2, 64);
        pairs = realloc(pairs, pairs_capacity * sizeof(*pairs));
    }

    pairs[num_pairs].sector = sector;
    pairs[num_pairs].line = line;
    ++num_pairs;
}

static boolean IsStairBuilder(int special)
{
    return special == 7 || special == 8 || special == 100 || special == 127;
}

// A stair builder raises its tagged sector, then the steps after it, as
// EV_BuildStairs finds them: through a two-sided line that has the step in
// front, to the sector behind with the first step's floor texture, and on
// from there. Those are not tagged, but the line moves them too. visited
// (per sector) stops a chain that comes round to itself, which the engine
// stops by the sectors it has already set moving.
static void AddStairs(int start, int line, unsigned char *visited)
{
    int texture = sectors[start].floorpic;
    int step = start;
    int i;

    memset(visited, 0, SDL_max(numsectors, 1));
    visited[start] = 1;

    for (;;)
    {
        const sector_t *sector = &sectors[step];
        int next = -1;

        for (i = 0; i < sector->linecount && next < 0; ++i)
        {
            const line_t *l = sector->lines[i];

            if ((l->flags & ML_TWOSIDED) && l->frontsector == sector
             && l->backsector->floorpic == texture)
            {
                next = (int) (l->backsector - sectors);
            }
        }

        if (next < 0 || visited[next])
        {
            return;
        }

        visited[next] = 1;
        AddPair(next, line);
        step = next;
    }
}

void K_Specials_Build(void)
{
    int count = SDL_max(numsectors, 1);
    unsigned char *visited = malloc(count);
    int *fill;
    int s, i, k;

    free(trigger_first);
    free(trigger_count);
    free(trigger_lines);
    trigger_first = calloc(count, sizeof(int));
    trigger_count = calloc(count, sizeof(int));
    num_pairs = 0;

    // Few lines are movers, so the line-by-sector loop stays small. A
    // manual door opens the sector behind it, whatever its tag.
    for (i = 0; i < numlines; ++i)
    {
        if (K_Specials_ManualDoor(lines[i].special))
        {
            if (lines[i].backsector != NULL)
            {
                AddPair((int) (lines[i].backsector - sectors), i);
            }

            continue;
        }

        if (lines[i].tag == 0
         || K_Specials_MoverTrigger(lines[i].special) == K_TRIGGER_NONE)
        {
            continue;
        }

        for (s = 0; s < numsectors; ++s)
        {
            if (sectors[s].tag == lines[i].tag)
            {
                AddPair(s, i);

                if (IsStairBuilder(lines[i].special))
                {
                    AddStairs(s, i, visited);
                }
            }
        }
    }

    // Per sector, its lines (each once: chains from two tagged sectors can
    // meet).
    trigger_lines = malloc(SDL_max(num_pairs, 1) * sizeof(int));

    for (k = 0; k < num_pairs; ++k)
    {
        ++trigger_count[pairs[k].sector];
    }

    for (s = 1; s < numsectors; ++s)
    {
        trigger_first[s] = trigger_first[s - 1] + trigger_count[s - 1];
    }

    fill = calloc(count, sizeof(int));

    for (k = 0; k < num_pairs; ++k)
    {
        int sector = pairs[k].sector;
        int *first = &trigger_lines[trigger_first[sector]];

        for (i = 0; i < fill[sector] && first[i] != pairs[k].line; ++i)
        {
        }

        if (i == fill[sector])
        {
            first[fill[sector]++] = pairs[k].line;
        }
    }

    // The duplicates left gaps at the end of each range.
    for (s = 0; s < numsectors; ++s)
    {
        trigger_count[s] = fill[s];
    }

    free(fill);
    free(visited);

    // Per line, the sectors it moves (a manual door's opens the way in
    // itself: no cage's edge).
    free(mover_first);
    free(mover_count);
    free(mover_sectors);
    mover_first = calloc(SDL_max(numlines, 1), sizeof(int));
    mover_count = calloc(SDL_max(numlines, 1), sizeof(int));
    mover_sectors = malloc(SDL_max(num_pairs, 1) * sizeof(int));

    for (k = 0; k < num_pairs; ++k)
    {
        ++mover_count[pairs[k].line];
    }

    for (i = 1; i < numlines; ++i)
    {
        mover_first[i] = mover_first[i - 1] + mover_count[i - 1];
    }

    memset(mover_count, 0, SDL_max(numlines, 1) * sizeof(int));

    for (k = 0; k < num_pairs; ++k)
    {
        if (!K_Specials_ManualDoor(lines[pairs[k].line].special))
        {
            int line = pairs[k].line;

            mover_sectors[mover_first[line] + mover_count[line]++] = pairs[k].sector;
        }
    }

    // What cages are made of.
    free(monster_door);
    free(sector_box);
    free(cage_root);
    free(cage_size);
    free(cage_box);
    monster_door = calloc(count, sizeof(*monster_door));
    sector_box = malloc(count * sizeof(*sector_box));
    cage_root = malloc(count * sizeof(int));
    cage_size = malloc(count * sizeof(int));
    cage_box = malloc(count * sizeof(*cage_box));
    cage_tic = -1;

    for (s = 0; s < numsectors; ++s)
    {
        M_ClearBox(sector_box[s]);
    }

    for (i = 0; i < numlines; ++i)
    {
        const line_t *line = &lines[i];
        const sector_t *side[2] = { line->frontsector, line->backsector };

        for (k = 0; k < 2; ++k)
        {
            if (side[k] != NULL)
            {
                s = (int) (side[k] - sectors);
                M_AddToBox(sector_box[s], line->v1->x, line->v1->y);
                M_AddToBox(sector_box[s], line->v2->x, line->v2->y);
            }
        }

        if (line->backsector != NULL && !(line->flags & ML_SECRET)
         && (line->special == 1 || line->special == 32 || line->special == 33
             || line->special == 34))
        {
            monster_door[line->backsector - sectors] = true;
        }
    }
}

static int CageRoot(int sector)
{
    while (cage_root[sector] != sector)
    {
        cage_root[sector] = cage_root[cage_root[sector]];
        sector = cage_root[sector];
    }

    return sector;
}

static boolean CageOpen(const sector_t *sector)
{
    return sector->ceilingheight - sector->floorheight >= CAGE_OPEN
        || monster_door[sector - sectors];
}

static void BuildCages(void)
{
    int i, s;

    if (cage_tic == gametic || cage_root == NULL)
    {
        return;
    }

    cage_tic = gametic;

    for (s = 0; s < numsectors; ++s)
    {
        cage_root[s] = s;
    }

    for (i = 0; i < numlines; ++i)
    {
        const line_t *line = &lines[i];
        const sector_t *front = line->frontsector, *back = line->backsector;
        int a, b;

        if (back == NULL || front == back || (line->flags & ML_BLOCKMONSTERS)
         || !CageOpen(front) || !CageOpen(back)
         || (!monster_door[front - sectors] && !monster_door[back - sectors]
             && SDL_min(front->ceilingheight, back->ceilingheight)
                - SDL_max(front->floorheight, back->floorheight) < CAGE_OPEN))
        {
            continue;
        }

        a = CageRoot((int) (front - sectors));
        b = CageRoot((int) (back - sectors));

        if (a != b)
        {
            cage_root[a] = b;
        }
    }

    for (s = 0; s < numsectors; ++s)
    {
        cage_size[s] = 0;
        M_ClearBox(cage_box[s]);
    }

    for (s = 0; s < numsectors; ++s)
    {
        int root = CageRoot(s);

        ++cage_size[root];
        M_AddToBox(cage_box[root], sector_box[s][BOXLEFT], sector_box[s][BOXBOTTOM]);
        M_AddToBox(cage_box[root], sector_box[s][BOXRIGHT], sector_box[s][BOXTOP]);
    }
}

int K_Specials_Cage(int sector)
{
    const mobj_t *player = players[consoleplayer].mo;
    int root;

    if (sector < 0 || sector >= numsectors || cage_root == NULL)
    {
        return -1;
    }

    BuildCages();
    root = CageRoot(sector);

    return cage_size[root] <= CAGE_SECTORS
        && cage_box[root][BOXRIGHT] - cage_box[root][BOXLEFT] <= CAGE_SPAN
        && cage_box[root][BOXTOP] - cage_box[root][BOXBOTTOM] <= CAGE_SPAN
        && (player == NULL || CageRoot((int) (player->subsector->sector - sectors)) != root)
           ? root : -1;
}

// Adds a cage to the list, once.
static int AddCage(int cage, int *cages, int count, int max)
{
    int i;

    for (i = 0; i < count && cages[i] != cage; ++i)
    {
    }

    if (cage < 0 || i < count || count >= max)
    {
        return count;
    }

    cages[count] = cage;
    return count + 1;
}

int K_Specials_LineCages(int line, int *cages, int max)
{
    int count = 0, k, i;

    if (line < 0 || line >= numlines || mover_first == NULL || lines[line].special == 0)
    {
        return 0;
    }

    for (k = mover_first[line]; k < mover_first[line] + mover_count[line]; ++k)
    {
        const sector_t *sector = &sectors[mover_sectors[k]];
        double floor, ceiling;

        if (CageOpen(sector)
         || !K_Specials_MoverTarget(line, mover_sectors[k], &floor, &ceiling)
         || (ceiling - floor) * FRACUNIT < CAGE_OPEN)
        {
            continue;
        }

        // Opened, it joins what lies round it: its own group, and those
        // over each of its lines a monster can cross.
        count = AddCage(K_Specials_Cage(mover_sectors[k]), cages, count, max);

        for (i = 0; i < sector->linecount; ++i)
        {
            const line_t *edge = sector->lines[i];
            const sector_t *other = edge->frontsector == sector ? edge->backsector
                                                                : edge->frontsector;

            if (other != NULL && other != sector && !(edge->flags & ML_BLOCKMONSTERS))
            {
                count = AddCage(K_Specials_Cage((int) (other - sectors)), cages, count, max);
            }
        }
    }

    return count;
}

k_trigger_t K_Specials_ExitTrigger(int special, int *secret)
{
    *secret = special == 51 || special == 124;

    switch (special)
    {
        case 11: case 51:
            return K_TRIGGER_USE;

        case 52: case 124:
            return K_TRIGGER_CROSS;

        default:
            return K_TRIGGER_NONE;
    }
}

k_trigger_t K_Specials_MoverTrigger(int special)
{
    switch (special)
    {
        // Switches (S1, SR). Doors that open (99 and 133-137 need a key):
        case 29: case 61: case 63: case 103: case 111: case 112: case 114:
        case 115: case 99: case 133: case 134: case 135: case 136: case 137:
        // floors:
        case 14: case 15: case 18: case 20: case 23: case 45: case 60:
        case 64: case 66: case 67: case 68: case 69: case 70: case 71:
        case 101: case 102: case 131: case 132: case 140:
        // lifts, stairs, donut, a crusher:
        case 21: case 62: case 122: case 123: case 7: case 127: case 9: case 49:
        // manual doors (the sector behind them):
        case 1: case 26: case 27: case 28: case 31: case 32: case 33:
        case 34: case 117: case 118:
            return K_TRIGGER_USE;

        // Walk-over lines (W1, WR). Doors that open:
        case 2: case 4: case 86: case 90: case 105: case 106: case 108:
        case 109:
        // floors:
        case 5: case 19: case 22: case 30: case 36: case 37: case 38:
        case 58: case 59: case 82: case 83: case 84: case 91: case 92:
        case 93: case 95: case 96: case 98: case 119: case 128: case 129:
        case 130:
        // lifts (perpetual ones too), stairs, a ceiling that rises:
        case 10: case 88: case 120: case 121: case 53: case 87: case 8:
        case 100: case 40:
        // crushers (a crusher stopped low is set going again, and rises to
        // its top between crushes):
        case 6: case 25: case 73: case 77: case 141:
            return K_TRIGGER_CROSS;

        // Gun switches (G1, GR: P_ShootSpecialLine): floors that rise, a
        // door that opens.
        case 24: case 46: case 47:
            return K_TRIGGER_SHOOT;

        default:
            return K_TRIGGER_NONE;
    }
}

int K_Specials_WalkOver(int special)
{
    switch (special)
    {
        // W1:
        case 2: case 3: case 4: case 5: case 6: case 8: case 10: case 12:
        case 13: case 16: case 17: case 19: case 22: case 25: case 30: case 35:
        case 36: case 37: case 38: case 39: case 40: case 44: case 52: case 53:
        case 54: case 56: case 57: case 58: case 59: case 100: case 104: case 108:
        case 109: case 110: case 119: case 121: case 124: case 125: case 130:
        case 141:
        // WR:
        case 72: case 73: case 74: case 75: case 76: case 77: case 79: case 80:
        case 81: case 82: case 83: case 84: case 86: case 87: case 88: case 89:
        case 90: case 91: case 92: case 93: case 94: case 95: case 96: case 97:
        case 98: case 105: case 106: case 107: case 120: case 126: case 128:
        case 129:
            return true;

        default:
            return false;
    }
}

int K_Specials_CrossHarmless(int special, int back)
{
    switch (special)
    {
        // The lights (W1, WR); teleporters for monsters only (W1, WR).
        case 12: case 13: case 17: case 35: case 104:
        case 79: case 80: case 81:
        case 125: case 126:
            return true;

        // Teleporters (W1, WR): from the front only (EV_Teleport).
        case 39: case 97:
            return back;

        // WR lifts down, wait, up (88, 120 blazing); WR doors open, wait,
        // shut (90, 105 blazing).
        case 88: case 120: case 90: case 105:
            return true;

        default:
            return false;
    }
}

int K_Specials_LineShuts(int line, int sector)
{
    const line_t *l = &lines[line];
    int i;

    switch (l->special)
    {
        // Doors that close (W1, WR; the 30 s ones open again after), blazing
        // ones too; ceilings that crush (lowerAndCrush); floors that crush
        // (raiseFloorCrush):
        case 3: case 16: case 75: case 76: case 107: case 110:
        case 44: case 72:
        case 56: case 94:
            break;

        default:
            return false;
    }

    if (l->tag == 0)
    {
        return false;
    }

    if (sector < 0)
    {
        return true;
    }

    if (sectors[sector].tag != l->tag)
    {
        return false;
    }

    for (i = 0; i < K_Specials_TriggerCount(sector); ++i)
    {
        int special = lines[K_Specials_TriggerLine(sector, i)].special;
        int key = K_Specials_LockKey(special);

        if (K_Specials_ManualDoor(special) && (key < 0 || K_Specials_HasKey(key)))
        {
            return false;
        }
    }

    return true;
}

int K_Specials_CrusherStart(int special, int *fast)
{
    *fast = special == 6 || special == 77;
    return special == 6 || special == 25 || special == 73 || special == 77 || special == 141;
}

int K_Specials_Crusher(int special)
{
    int fast;

    return special == 49 || K_Specials_CrusherStart(special, &fast);
}

int K_Specials_MoverMoves(int special)
{
    switch (special)
    {
        // Doors that open:
        case 2: case 4: case 29: case 46: case 61: case 63: case 86: case 90:
        case 99: case 103: case 105: case 106: case 108: case 109: case 111:
        case 112: case 114: case 115: case 133: case 134: case 135: case 136:
        case 137:
            return K_MOVE_CEILING_UP;

        // Floors that rise, stairs:
        case 5: case 7: case 8: case 14: case 15: case 18: case 20: case 22:
        case 24: case 30: case 47: case 58: case 59: case 64: case 66: case 67:
        case 68: case 69: case 91: case 92: case 93: case 95: case 96: case 100:
        case 101: case 119: case 127: case 128: case 129: case 130: case 131:
        case 132: case 140:
            return K_MOVE_FLOOR_UP;

        // Floors that go down, the hole of a donut (its ring rises), lifts:
        // a lift comes back up to where it was, no higher, so one already
        // at the bottom does nothing (Doom II MAP28: lift 82 starts level
        // with the room, and walk-over line 402 raises it first).
        case 9: case 19: case 23: case 36: case 37: case 38: case 45: case 60:
        case 70: case 71: case 82: case 83: case 84: case 98: case 102:
        case 10: case 21: case 62: case 88: case 120: case 121: case 122: case 123:
            return K_MOVE_FLOOR_DOWN;

        // Perpetual lifts, which run between the lowest and the highest
        // neighbouring floor:
        case 53: case 87:
            return K_MOVE_FLOOR_DOWN | K_MOVE_FLOOR_UP;

        // A ceiling that rises over a floor that goes down:
        case 40:
            return K_MOVE_CEILING_UP | K_MOVE_FLOOR_DOWN;

        // Crushers: one stopped low (lines 57, 74), set going again, rises
        // to its top between crushes, and is run under (E2M2: a stop line
        // crossed on the way back west left the corridor's crushers stopped
        // with a ceiling down, and the way back to the blue key shut).
        case 6: case 25: case 49: case 73: case 77: case 141:
            return K_MOVE_CEILING_UP;

        // Manual doors: only a gap they narrow asks for them, never a way
        // through them from behind.
        case 1: case 26: case 27: case 28: case 31: case 32: case 33:
        case 34: case 117: case 118:
            return K_MOVE_DOOR;

        default:
            return 0;
    }
}

int K_Specials_ManualDoor(int special)
{
    switch (special)
    {
        case 1: case 26: case 27: case 28:      // open, wait, close
        case 31: case 32: case 33: case 34:     // open and stay
        case 117: case 118:                     // blazing
            return true;

        default:
            return false;
    }
}

int K_Specials_DoorCloses(int special)
{
    switch (special)
    {
        case 1: case 26: case 27: case 28: case 117:        // manual
        case 4: case 29: case 63: case 90:                  // W1, S1, SR, WR
        case 105: case 108: case 111: case 114:             // blazing
            return true;

        default:
            return false;
    }
}

int K_Specials_LineSpecial(int line)
{
    return lines[line].special;
}

// How much higher each step of a stair builder's stairs is (EV_BuildStairs:
// build8, turbo16).
static fixed_t StairStep(int special)
{
    return (special == 100 || special == 127 ? 16 : 8) * FRACUNIT;
}

// Where a stair builder line raises a sector on its stairs: a tagged sector
// a step above its floor, each step after it a step more (EV_BuildStairs,
// along the chain AddStairs follows). False if the sector is on none.
static boolean StairHeight(int line, int target, fixed_t *height)
{
    int s, i, n;

    for (s = 0; s < numsectors; ++s)
    {
        int texture = sectors[s].floorpic;
        int step = s;

        if (sectors[s].tag != lines[line].tag)
        {
            continue;
        }

        *height = sectors[s].floorheight + StairStep(lines[line].special);

        // A chain that comes round to itself ends within numsectors steps.
        for (n = 0; n < numsectors; ++n)
        {
            const sector_t *sector = &sectors[step];
            int next = -1;

            if (step == target)
            {
                return true;
            }

            for (i = 0; i < sector->linecount && next < 0; ++i)
            {
                const line_t *l = sector->lines[i];

                if ((l->flags & ML_TWOSIDED) && l->frontsector == sector
                 && l->backsector->floorpic == texture)
                {
                    next = (int) (l->backsector - sectors);
                }
            }

            if (next < 0)
            {
                break;
            }

            step = next;
            *height += StairStep(lines[line].special);
        }
    }

    return false;
}

int K_Specials_Lift(int special)
{
    switch (special)
    {
        case 10: case 21: case 62: case 88: case 120: case 121: case 122: case 123:
        case 53: case 87:
            return true;

        default:
            return false;
    }
}

int K_Specials_MoverTarget(int line, int sector, double *floor, double *ceiling)
{
    sector_t *s = &sectors[sector];
    fixed_t f = s->floorheight, c = s->ceilingheight, highest;

    switch (lines[line].special)
    {
        // Doors that open (EV_DoDoor, EV_DoLockedDoor): to 4 under the
        // lowest neighbouring ceiling.
        case 2: case 4: case 29: case 46: case 61: case 63: case 86: case 90:
        case 99: case 103: case 105: case 106: case 108: case 109: case 111:
        case 112: case 114: case 115: case 133: case 134: case 135: case 136:
        case 137:
            c = P_FindLowestCeilingSurrounding(s) - 4 * FRACUNIT;
            break;

        // Floors up to the lowest neighbouring ceiling, no higher than
        // their own (raiseFloor):
        case 5: case 24: case 64: case 91: case 101:
            f = SDL_min(P_FindLowestCeilingSurrounding(s), c);
            break;

        // up to the next floor up (raiseFloorToNearest, raiseFloorTurbo; the
        // plats' raiseToNearestAndChange):
        case 18: case 20: case 22: case 47: case 68: case 69: case 95: case 119:
        case 128: case 129: case 130: case 131: case 132:
            f = P_FindNextHighestFloor(s, f);
            break;

        // up by 24, 32 or 512 (raiseFloor24, the plats' raiseAndChange,
        // raiseFloor512):
        case 15: case 58: case 59: case 66: case 92: case 93:
            f += 24 * FRACUNIT;
            break;

        case 14: case 67:
            f += 32 * FRACUNIT;
            break;

        case 140:
            f += 512 * FRACUNIT;
            break;

        // stairs:
        case 7: case 8: case 100: case 127:
            if (!StairHeight(line, sector, &f))
            {
                return false;
            }
            break;

        // Floors down to the highest neighbouring floor (lowerFloor), or 8
        // above it (turboLower), or to the lowest (lowerFloorToLowest,
        // lowerAndChange):
        case 19: case 45: case 83: case 102:
            f = P_FindHighestFloorSurrounding(s);
            break;

        case 36: case 70: case 71: case 98:
            highest = P_FindHighestFloorSurrounding(s);
            f = highest != f ? highest + 8 * FRACUNIT : highest;
            break;

        case 23: case 37: case 38: case 60: case 82: case 84:
            f = P_FindLowestFloorSurrounding(s);
            break;

        // Lifts come back, perpetual ones never stop; donuts, raising to a
        // texture's height and the rest are not worked out.
        default:
            return false;
    }

    *floor = f / (double) FRACUNIT;
    *ceiling = c / (double) FRACUNIT;
    return true;
}

int K_Specials_LineMoves(int line, int sector)
{
    int moves = K_Specials_MoverMoves(lines[line].special);
    int floors = moves & (K_MOVE_FLOOR_UP | K_MOVE_FLOOR_DOWN);
    double floor, ceiling, now = sectors[sector].floorheight / (double) FRACUNIT;

    // One way only: lifts and perpetual lifts are not worked out, and their
    // floors go both ways anyway.
    if (floors == 0 || floors == (K_MOVE_FLOOR_UP | K_MOVE_FLOOR_DOWN)
     || !K_Specials_MoverTarget(line, sector, &floor, &ceiling))
    {
        return moves;
    }

    if (floor < now - 0.5)
    {
        return (moves & ~K_MOVE_FLOOR_UP) | K_MOVE_FLOOR_DOWN;
    }

    if (floor > now + 0.5)
    {
        return (moves & ~K_MOVE_FLOOR_DOWN) | K_MOVE_FLOOR_UP;
    }

    return moves;
}

int K_Specials_TriggerCount(int sector)
{
    return trigger_count != NULL ? trigger_count[sector] : 0;
}

int K_Specials_TriggerLine(int sector, int index)
{
    return trigger_lines[trigger_first[sector] + index];
}

int K_Specials_LockKey(int special)
{
    switch (special)
    {
        // Manual doors, and switches that open doors elsewhere
        // (EV_DoLockedDoor).
        case 26: case 32: case 99: case 133:
            return K_KEY_BLUE;

        case 27: case 34: case 136: case 137:
            return K_KEY_YELLOW;

        case 28: case 33: case 134: case 135:
            return K_KEY_RED;

        default:
            return -1;
    }
}

const char *K_Specials_KeyName(k_key_t key)
{
    return key_names[key];
}

int K_Specials_HasKey(k_key_t key)
{
    const player_t *player = &players[consoleplayer];

    switch (key)
    {
        case K_KEY_BLUE:
            return player->cards[it_bluecard] || player->cards[it_blueskull];

        case K_KEY_YELLOW:
            return player->cards[it_yellowcard] || player->cards[it_yellowskull];

        default:
            return player->cards[it_redcard] || player->cards[it_redskull];
    }
}

int K_Specials_FindKeys(k_key_t key, k_keything_t *keys, int max)
{
    static const spritenum_t cards[K_NUM_KEYS] = { SPR_BKEY, SPR_YKEY, SPR_RKEY };
    static const spritenum_t skulls[K_NUM_KEYS] = { SPR_BSKU, SPR_YSKU, SPR_RSKU };
    const thinker_t *thinker;
    int count = 0;

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        const mobj_t *mo;

        if (thinker->function.acp1 != (actionf_p1) P_MobjThinker)
        {
            continue;
        }

        mo = (const mobj_t *) thinker;

        if (!(mo->flags & MF_SPECIAL)
         || (mo->sprite != cards[key] && mo->sprite != skulls[key]))
        {
            continue;
        }

        if (count < max)
        {
            keys[count].at.x = (double) mo->x / FRACUNIT;
            keys[count].at.y = (double) mo->y / FRACUNIT;
            keys[count].skull = mo->sprite == skulls[key];
        }

        ++count;
    }

    return count;
}

int K_Specials_ExitSector(int sector)
{
    return sectors[sector].special == 11;
}

int K_Specials_SecretSector(int sector)
{
    return sectors[sector].special == 9;
}

static int AddBoss(k_boss_t *bosses, int count, int max, int type, int tag, int moves)
{
    if (count < max)
    {
        bosses[count].type = type;
        bosses[count].tag = tag;
        bosses[count].moves = moves;
    }

    return count + 1;
}

// Whether a Commander Keen hangs in the level (Doom II MAP32).
static boolean KeensMatter(void)
{
    return K_Specials_FindMonsters(MT_KEEN, NULL, 0) > 0;
}

// A_BossDeath's victory: a floor lowered to the lowest beside it, a door
// opened fast (E4M6), a floor raised to its texture (MAP07's arachnotrons),
// or G_ExitLevel. Registered Doom's older rules (any boss on map 8) differ
// only for bosses on episodes they do not belong to.
int K_Specials_Bosses(k_boss_t *bosses, int max)
{
    int count = 0;

    if (gamemode == commercial)
    {
        // A_KeenDie, on any map: the door tagged 666 opens.
        if (KeensMatter())
        {
            count = AddBoss(bosses, count, max, MT_KEEN, 666, K_MOVE_CEILING_UP);
        }

        // A_BrainDie: the level ends.
        if (K_Icon_Pillar() >= 0)
        {
            count = AddBoss(bosses, count, max, MT_BOSSBRAIN, 0, 0);
        }

        if (P_CheckMapTag666())
        {
            count = AddBoss(bosses, count, max, MT_FATSO, 666, K_MOVE_FLOOR_DOWN);
            count = AddBoss(bosses, count, max, MT_BABY, 667, K_MOVE_FLOOR_UP);
        }
    }
    else if (gameepisode == 1 && gamemap == 8)
    {
        count = AddBoss(bosses, count, max, MT_BRUISER, 666, K_MOVE_FLOOR_DOWN);
    }
    else if (gameepisode == 2 && gamemap == 8)
    {
        count = AddBoss(bosses, count, max, MT_CYBORG, 0, 0);
    }
    else if (gameepisode == 3 && gamemap == 8)
    {
        count = AddBoss(bosses, count, max, MT_SPIDER, 0, 0);
    }
    else if (gameepisode == 4 && gamemap == 6)
    {
        count = AddBoss(bosses, count, max, MT_CYBORG, 666, K_MOVE_CEILING_UP);
    }
    else if (gameepisode == 4 && gamemap == 8)
    {
        count = AddBoss(bosses, count, max, MT_SPIDER, 666, K_MOVE_FLOOR_DOWN);
    }

    return SDL_min(count, max);
}

// How near a walk-over exit line a spot to go to may not lie: gone to, the
// player may run on over the line - its 16-unit box touching it, its middle
// crossing the line drawn on (E3M5: an area 44 off the exit line, the level
// ended the tic after it was reached; E3M2, the user's run: a clip 64 past
// the exit pad, whose four sides are exit lines - the route round the pad
// cut its corner, and the level ended on the way).
#define EXIT_CLEAR 128.0

int K_Specials_ByExitLine(double x, double y)
{
    int i, secret;

    for (i = 0; i < numlines; ++i)
    {
        const line_t *line = &lines[i];
        double x1, y1, dx, dy, length2, t;

        if (K_Specials_ExitTrigger(line->special, &secret) != K_TRIGGER_CROSS)
        {
            continue;
        }

        x1 = (double) line->v1->x / FRACUNIT;
        y1 = (double) line->v1->y / FRACUNIT;
        dx = (double) line->v2->x / FRACUNIT - x1;
        dy = (double) line->v2->y / FRACUNIT - y1;
        length2 = dx * dx + dy * dy;
        t = length2 > 0.0 ? ((x - x1) * dx + (y - y1) * dy) / length2 : 0.0;
        t = SDL_max(0.0, SDL_min(1.0, t));

        if ((x1 + dx * t - x) * (x1 + dx * t - x) + (y1 + dy * t - y) * (y1 + dy * t - y)
            < EXIT_CLEAR * EXIT_CLEAR)
        {
            return true;
        }
    }

    return false;
}

int K_Specials_UnderCrusher(double x, double y)
{
    const subsector_t *subsector = R_PointInSubsector((fixed_t) (x * FRACUNIT),
                                                      (fixed_t) (y * FRACUNIT));
    int sector = (int) (subsector->sector - sectors), i, fast;

    for (i = 0; i < K_Specials_TriggerCount(sector); ++i)
    {
        if (K_Specials_CrusherStart(lines[K_Specials_TriggerLine(sector, i)].special, &fast))
        {
            return true;
        }
    }

    return false;
}

// Shut in under a crusher (K_Specials_CrushTargets): from the map cell it
// stands in, a monster of the height, floating or not, gets to SHUT_CELLS
// at the most, none the player's (player_cell, -1 for none) - over
// crossings on no line, or a two-sided line that blocks neither it nor
// everything, with room for it between the higher floor and the lower
// ceiling, and for one that walks no step up nor down over SHUT_STEP
// (P_TryMove: monsters do not step off ledges); a door it opens itself is
// open; never over a jump, nor a teleport line (it would be sent off).
// Cells, not sectors: a sector may be in pieces apart (the user, Doom II
// MAP06: four hell knights on a platform 128 over the floor round it, under
// switch 587's crusher; MUJDOOM MAP03: a Cyberdemon in a room cut by a line
// that blocks monsters, under line 398's crusher - sector 68 on both sides
// of it, the player's on the other).
// A monster counts as one the crusher kills when it is shut in so with
// SHUT_UNDER or more of the floor it gets to under the crusher, where it
// stands now or not: it roams there, and comes at the player through it
// (MAP03: the Cyberdemon's room is the crusher's sector and as much again
// beside it, its way west toward the player through the crusher).
#define SHUT_CELLS 64
#define SHUT_STEP (24 * FRACUNIT)
#define SHUT_UNDER 0.25

static boolean ShutIn(int cell, fixed_t height, boolean floats, int player_cell, int tag)
{
    const k_map_t *map = K_Map_Get();
    const k_graph_t *graph = K_Graph_Get();
    int region[SHUT_CELLS];
    int count = 0, head = 0, i, k;
    double floor = 0.0, under = 0.0;

    if (cell < 0 || cell == player_cell || graph->generation != map->generation)
    {
        return false;
    }

    region[count++] = cell;

    while (head < count)
    {
        int at = region[head++];
        const sector_t *here = &sectors[map->subsectors[map->cells[at].subsector].sector];

        for (i = 0; i < graph->link_count[at]; ++i)
        {
            const k_link_t *link = &graph->links[graph->first_link[at] + i];
            const k_portal_t *portal = &graph->portals[link->portal];
            int next = link->neighbor;
            const sector_t *other = &sectors[map->subsectors[map->cells[next].subsector].sector];
            int o = (int) (other - sectors);

            if (portal->jump >= 0)
            {
                continue;
            }

            for (k = 0; k < count && region[k] != next; ++k)
            {
            }

            if (k < count
             || (portal->line >= 0 && (lines[portal->line].flags & (ML_BLOCKING | ML_BLOCKMONSTERS)))
             || (other != here && !monster_door[o]
                 && (SDL_min(here->ceilingheight, other->ceilingheight)
                     - SDL_max(here->floorheight, other->floorheight) < height
                     || (!floats && abs(here->floorheight - other->floorheight) > SHUT_STEP))))
            {
                continue;
            }

            if (portal->teleport_from >= 0 || next == player_cell || count == SHUT_CELLS)
            {
                return false;
            }

            region[count++] = next;
        }
    }

    for (i = 0; i < count; ++i)
    {
        const k_cell_t *c = &map->cells[region[i]];

        floor += c->area;
        under += sectors[map->subsectors[c->subsector].sector].tag == tag ? c->area : 0.0;
    }

    return floor > 0.0 && under >= SHUT_UNDER * floor;
}

// The line's crusher's tag (0 for none) and the box of its sectors with a
// region's reach (SHUT_CELLS) round them: no monster further off is looked at.
static int CrushBox(int line, fixed_t *box)
{
    int tag = line >= 0 && line < numlines ? lines[line].tag : 0;
    int s;

    if (tag == 0 || monster_door == NULL)
    {
        return 0;
    }

    M_ClearBox(box);

    for (s = 0; s < numsectors; ++s)
    {
        if (sectors[s].tag == tag)
        {
            M_AddToBox(box, sector_box[s][BOXLEFT], sector_box[s][BOXBOTTOM]);
            M_AddToBox(box, sector_box[s][BOXRIGHT], sector_box[s][BOXTOP]);
        }
    }

    box[BOXLEFT] -= CAGE_SPAN;
    box[BOXRIGHT] += CAGE_SPAN;
    box[BOXBOTTOM] -= CAGE_SPAN;
    box[BOXTOP] += CAGE_SPAN;
    return tag;
}

// Whether the monster is one the line's crusher (its tag, its box) kills.
static boolean CrushesIt(const mobj_t *mo, int tag, const fixed_t *box, int player_cell)
{
    return mo->health > 0 && ((mo->flags & MF_COUNTKILL) || mo->type == MT_SKULL)
        && mo->x >= box[BOXLEFT] && mo->x <= box[BOXRIGHT]
        && mo->y >= box[BOXBOTTOM] && mo->y <= box[BOXTOP]
        && ShutIn(K_Map_CellAt((double) mo->x / FRACUNIT, (double) mo->y / FRACUNIT),
                  mo->height, (mo->flags & MF_FLOAT) != 0, player_cell, tag);
}

int K_Specials_CrushTargets(int line, int player, double *cost, int *kind, k_vec2_t *at,
                            double *eye, int max)
{
    const mobj_t *mo = players[consoleplayer].mo;
    int player_cell = player && mo != NULL
                    ? K_Map_CellAt((double) mo->x / FRACUNIT, (double) mo->y / FRACUNIT)
                    : -1;
    const thinker_t *thinker;
    fixed_t box[4];
    double most = -1.0;
    int count = 0, tag = CrushBox(line, box);

    *cost = 0.0;
    *kind = -1;

    if (tag == 0)
    {
        return 0;
    }

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        double each;

        mo = (const mobj_t *) thinker;

        if (thinker->function.acp1 != (actionf_p1) P_MobjThinker
         || !CrushesIt(mo, tag, box, player_cell))
        {
            continue;
        }

        each = K_Combat_KindCost(mo->type);
        *cost += each;

        if (at != NULL && count < max)
        {
            at[count].x = (double) mo->x / FRACUNIT;
            at[count].y = (double) mo->y / FRACUNIT;
            eye[count] = (double) (mo->z + mo->height * 3 / 4) / FRACUNIT;
        }

        ++count;

        if (each > most)
        {
            most = each;
            *kind = mo->type;
        }
    }

    return count;
}

int K_Specials_Crushes(int line, const struct mobj_s *mo)
{
    fixed_t box[4];
    int tag = CrushBox(line, box);

    return tag != 0 && CrushesIt(mo, tag, box, -1);
}

// Dead monsters of a kind: their corpses.
static int DeadMonsters(int type)
{
    const thinker_t *thinker;
    int count = 0;

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        const mobj_t *mo = (const mobj_t *) thinker;

        if (thinker->function.acp1 == (actionf_p1) P_MobjThinker
         && mo->type == (mobjtype_t) type && mo->health <= 0)
        {
            ++count;
        }
    }

    return count;
}

// A_BossDeath's G_ExitLevel (E2M8, E3M8) once the last of the kind is dead;
// A_BrainDie's (Doom II MAP30) once the boss brain is.
int K_Specials_BossEnding(void)
{
    k_boss_t bosses[4];
    int count = K_Specials_Bosses(bosses, arrlen(bosses)), i;

    if (gamemode == commercial && gamemap == 30)
    {
        return DeadMonsters(MT_BOSSBRAIN) > 0;
    }

    for (i = 0; i < count; ++i)
    {
        if (bosses[i].tag == 0 && K_Specials_FindMonsters(bosses[i].type, NULL, 0) == 0
         && DeadMonsters(bosses[i].type) > 0)
        {
            return true;
        }
    }

    return false;
}

int K_Specials_FindMonsters(int type, k_vec2_t *at, int max)
{
    const thinker_t *thinker;
    int count = 0;

    for (thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next)
    {
        const mobj_t *mo;

        if (thinker->function.acp1 != (actionf_p1) P_MobjThinker)
        {
            continue;
        }

        mo = (const mobj_t *) thinker;

        if (mo->type != (mobjtype_t) type || mo->health <= 0)
        {
            continue;
        }

        if (at != NULL && count < max)
        {
            at[count].x = (double) mo->x / FRACUNIT;
            at[count].y = (double) mo->y / FRACUNIT;
        }

        ++count;
    }

    return count;
}
