// "Furniture outdoors" (include/port_options.h), after AC:WW+'s (github.com/migueliranzo/acww-plus, MIT): furniture
// dropped in town (items 0x3000-0x4ba3: model << 2 | facing) stands there as it does in a room, turned the way the
// player faced: the rooms' own furniture manager runs in town (ov004, FurnitureManager: made here when the town is
// drawn, deleted with the scene), its actors made for the pieces round the player (FtrMgr_UpdateTown), so they are
// drawn, animate, are sat on and switched as indoors. A piece of 2 or 2x2 squares covers its other squares with
// 0xf031, the rooms' "covered by furniture" item. Furniture shaken out of a tree stays a leaf until picked up (in
// this scene). The textures of the manager's models go to the port's own texture memory (gpu3d_tex_uploads.h: image
// slot 3, 128 KB, which the town leaves without a VRAM bank: 16 models of 0x2000 bytes, the pool's slot size).
// Game code (the game's flags; modern/port/ is built for the console ports only).
#ifdef ENHANCED_PORT
#include "types.h"
#include "port_options.h"
#include "sys/Heap.h"
#include "actor/Actor.h"
#include "town/BlockMap.h"
#include "proto/autoload_2/unk_020e8558.h"
#include "net/CommManager.h"

struct FtrFp { s32 kind, dir; };  // (FtrFootprint_*: the footprint, 0 1x1, 1 2x1, 2 2x2, and the facing)
struct FtrTile { s16 x, z; };
extern "C" {
u16 *BlockMap_GetItemPtr(BlockMap *g, s32 hx, s32 hy, s32 lx, s32 ly, u8 layer);
FtrFp *FtrFootprint_Init(FtrFp *p, u16 *item);
s32 FtrFootprint_GetTileCount(FtrFp *p);
FtrTile *FtrFootprint_GetTileOffset(FtrFp *p, u32 idx);
void *PlayerActor_GetActor(s32 id);
BOOL Scene_InTown();
BOOL TownBlockMap_IsBuried(void *g, s32 x, s32 z);
void *GameProc_CreateChild(u32 profile, void *parent, u32 param, u32 d);
extern BlockMap *gSceneBlockMap;
extern void *gActorDefaultParent;
extern void *sFurnitureManager;  // (ov004: the manager while it runs)
int gpu3d_port_slot_free(void);  // (gpu3d_tex_uploads.h)
BOOL FtrMgr_HasActorAtTown(s32 x, s32 z);
BOOL FtrActor_IsPosClearOfCharacters(void *pos, s32 a, s32 b, s32 c, s32 d);
void FieldPos_FromUnitCenter(void *v, s32 x, s32 z);
void FieldPos_ToUnit(s32 *ox, s32 *oz, VecFx32 *v);
void PlayerActor_OffsetByAngle(VecFx32 *out, void *o, const VecFx32 *in, const s16 *ang, const s32 *p);
extern void *gCommManager;
extern u32 sPlttVramUsed, sPlttVramSize;  // (src/main/unk_020b7f7c.cpp: the game's palette allocator)
}

enum {
    FTR_LO = 0x3000, FTR_END = 0x4ba4, COVERED = 0xf031, EMPTY = 0xfff1, LEAVES = 8,
    FTR_MGR = 0xc5,  // (the manager's profile, sRoomCommonProfiles)
    POOL_TEX = 0x2000, POOL_PLTT = 0x80, PLTT_SPARE = 0x400, PORT_SLOT = 0x60000, PORT_SIZE = 0x20000,
};

// --- the manager in town
s32 gFtrSpawnBlockX, gFtrSpawnBlockZ;  // (FtrActor::setupFromSpawnArg: the acre of the actor being made, 0 indoors)
static int sPoolTown;
static u32 sPoolTexNext;
// FurnitureManager::onCreate, before its pool is made (ModelSlotPool::init): in town, as many actors as the port's
// texture memory holds models, their textures there (Port_FtrPoolTexKey, from TexVramSlot::alloc), their palettes
// from the game's allocator (which stops the game when it runs out: none at all unless they fit, with room to spare)
static u32 sTownMax;
extern "C" void Port_FtrPoolBegin(int on) {
    sPoolTown = on && gpu3d_port_slot_free();
    sPoolTexNext = 0;
    if (on) sTownMax = sPoolTown && sPlttVramSize - sPlttVramUsed >= PORT_SIZE / POOL_TEX * POOL_PLTT + PLTT_SPARE
                       ? PORT_SIZE / POOL_TEX : 0;
}
extern "C" void Port_FtrPoolEnd(void) { sPoolTown = 0; }
extern "C" u32 Port_FtrTownMax(void) { return sTownMax; }
extern "C" int Port_FtrPoolTexKey(u32 size, u32 *key) {
    if (!sPoolTown || sPoolTexNext + size > PORT_SIZE) return 0;
    *key = (PORT_SLOT + sPoolTexNext) >> 3 & 0xffff;  // (a texture key's address, in 8-byte units)
    sPoolTexNext += size;
    return 1;
}

static BOOL is_ftr(u16 v) { return v >= FTR_LO && v < FTR_END; }
static u16 *tile(s32 x, s32 z) {
    BlockMap *g = gSceneBlockMap;
    return g && x >= 0 && z >= 0 ? BlockMap_GetItemPtr(g, x >> 4, z >> 4, x & 15, z & 15, 0) : 0;
}
static u16 key_of(s32 x, s32 z) { return (u16)((x & 0xff) | (z & 0xff) << 8); }

// --- the squares. A piece's other squares hold 0xf031 (the rooms' "covered by furniture"): written when the game puts
// furniture on the town map (Field_SetUnitItem: dropped, a tree's drop landing), cleared when it is taken away, the whole
// map put right when the town loads (an older save, the option changed: off, no 0xf031 is left in town, where the game
// never has one). Tree drops stay leaves (RAM only, as AC:WW+'s): noted when the tree drops them, forgotten once picked up.
static u16 sLeaf[LEAVES];  // unit keys + 1 (0: free)
static u8 sLeafLanded[LEAVES], sLeafNext;  // (the drop is put on the square some frames later)

static int leaf_find(u16 k) {
    for (int i = 0; i < LEAVES; i++)
        if (sLeaf[i] == k + 1) return i;
    return -1;
}
static void leaf_purge(void) {  // (leaves picked up: once their furniture was there)
    for (int i = 0; i < LEAVES; i++)
        if (sLeaf[i]) {
            u16 k = (u16)(sLeaf[i] - 1), *t = tile(k & 0xff, k >> 8);
            if (t && is_ftr(*t)) sLeafLanded[i] = 1;
            else if (sLeafLanded[i]) sLeaf[i] = 0;
        }
}
static u32 footprint(FtrFp *fp, u16 *item) {
    FtrFootprint_Init(fp, item);
    return fp->kind >= 0 && fp->kind < 3 ? (u32)FtrFootprint_GetTileCount(fp) : 1;
}
// furniture standing at (x, z) as a piece (not a tree's leaf, not buried)
static BOOL solid_ftr(s32 x, s32 z) {
    u16 *t = tile(x, z);
    return t && is_ftr(*t) && leaf_find(key_of(x, z)) < 0 && !TownBlockMap_IsBuried(gSceneBlockMap, x, z);
}
// a piece other than the one at (ax, az) covering square (x, z) (footprints reach one square: 2x1, 2x2); its square
// in (*ox, *oz) when asked
static BOOL covered_by_other(s32 x, s32 z, s32 ax, s32 az, s32 *ox = 0, s32 *oz = 0) {
    for (s32 dz = -1; dz <= 1; dz++)
        for (s32 dx = -1; dx <= 1; dx++) {
            s32 px = x + dx, pz = z + dz;
            if ((px == ax && pz == az) || !solid_ftr(px, pz)) continue;
            FtrFp fp;
            u32 n = footprint(&fp, tile(px, pz));
            for (u32 i = 1; i < n; i++) {
                FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
                if (px + t->x == x && pz + t->z == z) {
                    if (ox) *ox = px, *oz = pz;
                    return TRUE;
                }
            }
        }
    return FALSE;
}
// the other squares of the piece `item` at (x, z): marked (mark) or, unless another piece covers them, cleared
static void squares(u16 item, s32 x, s32 z, BOOL mark) {
    FtrFp fp;
    u32 n = footprint(&fp, &item);
    for (u32 i = 1; i < n; i++) {
        FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
        u16 *q = tile(x + t->x, z + t->z);
        if (!q) continue;
        if (mark && *q == EMPTY) *q = COVERED;
        else if (!mark && *q == COVERED && !covered_by_other(x + t->x, z + t->z, x, z)) *q = EMPTY;
    }
}
// the town map put right: every piece's squares marked (on), every 0xf031 that no piece covers cleared (off: all)
static void rescan(BOOL on) {
    BlockMap *g = gSceneBlockMap;
    if (!g) return;
    s32 w = g->width * 16, h = g->height * 16;
    for (s32 z = 0; z < h; z++)
        for (s32 x = 0; x < w; x++) {
            u16 *t = tile(x, z);
            if (t && *t == COVERED && (!on || !covered_by_other(x, z, -1, -1))) *t = EMPTY;
        }
    for (s32 z = 0; on && z < h; z++)
        for (s32 x = 0; x < w; x++)
            if (solid_ftr(x, z)) squares(*tile(x, z), x, z, TRUE);
}


// the piece on square (x, z): standing there, or covering it with one of its other squares (0xf031); its own square in
// (*px, *pz)
static BOOL piece_on(s32 x, s32 z, s32 *px, s32 *pz) {
    if (solid_ftr(x, z)) return *px = x, *pz = z, TRUE;
    u16 *t = tile(x, z);
    return t && *t == COVERED && covered_by_other(x, z, -1, -1, px, pz);
}

// PlayerActor_FieldInteractAt (B: picking up): the square ahead is the player's own when a piece's collider stopped
// them (the game looks 0xccd ahead, the collider keeps them about that far from the piece's square): the piece one
// step further, when one stands or reaches there. The game picks up what stands on the square it is given, so a
// piece's other square (0xf031: the second of a 2x1, three of a 2x2's) gives the piece's own square.
extern "C" void Port_FtrReachAhead(void *player, VecFx32 *v) {
    if (!port_outdoor_ftr() || !Scene_InTown()) return;
    s32 x, z, px, pz;
    FieldPos_ToUnit(&x, &z, v);
    if (solid_ftr(x, z)) return;
    if (!piece_on(x, z, &px, &pz)) {
        Actor *p = (Actor *)player;
        static const s32 kFar = 0xccd * 2;
        VecFx32 t;
        PlayerActor_OffsetByAngle(&t, p, &p->position, &p->rotY, &kFar);
        FieldPos_ToUnit(&x, &z, &t);
        if (!piece_on(x, z, &px, &pz)) return;
    }
    s32 c[3];
    FieldPos_FromUnitCenter(c, px, pz);
    v->x = c[0], v->z = c[2];
}

// FtrMgr_UpdateTown: the piece standing on unit (x, z) (not a tree's leaf, not buried), 0 if none
extern "C" u16 Port_FtrTownItem(s32 x, s32 z) {
    return port_outdoor_ftr() && solid_ftr(x, z) ? *tile(x, z) : 0;
}

// FtrMgr_UpdateTown, before it makes an actor for the piece `item` on unit (x, z): none of its squares has someone on
// it (an actor made round a character would hold it inside its collider, which the game never lets happen indoors:
// a piece is put down only where no one stands)
extern "C" BOOL Port_FtrTownClear(s32 x, s32 z, u16 item) {
    FtrFp fp;
    u32 n = footprint(&fp, &item);
    Actor *me = (Actor *)PlayerActor_GetActor(4);
    for (u32 i = 0; i < n; i++) {
        s32 tx = x, tz = z;
        if (i) {
            FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
            tx += t->x, tz += t->z;
        }
        s32 v[3];
        FieldPos_FromUnitCenter(v, tx, tz);
        // (the other players and the villagers by the game's test, half a square round the square's centre; the
        // player, whom it leaves out, by the square and the player's radius)
        if (!FtrActor_IsPosClearOfCharacters(v, 0x1000, 0x1000, 0x800, 0x800)) return FALSE;
        if (me && (u32)(me->position.x - v[0] + 0x1800) < 0x3000 && (u32)(me->position.z - v[2] + 0x1800) < 0x3000)
            return FALSE;
    }
    return TRUE;
}

// --- the game's calls (include/port_options.h)

static int sScanned = -1;  // (the option's state the town map was put right for, -1: not yet in this town)
static void *sOwner;  // (the field objects the town map was put right for)

// FieldObj_DrawUnits starts: a new frame (the first in a town, or the option changed: the town map put right); the
// furniture manager made if the town has none
extern "C" void Port_FtrBeginDraw(void *fo) {
    int on = port_outdoor_ftr() && Scene_InTown();
    if (fo != sOwner) sOwner = fo, sScanned = -1;
    if (on != sScanned) rescan(on), sScanned = on;
    if (!on) return;
    leaf_purge();
    if (!sFurnitureManager) GameProc_CreateChild(FTR_MGR, gActorDefaultParent, 0, 0);
}

// FieldObjectManager::onDelete: the scene ends
extern "C" void Port_FtrRelease(void) {
    sOwner = 0;
    sScanned = -1;
    __builtin_memset(sLeaf, 0, sizeof sLeaf);
}

// FieldObj_DrawUnits, an item of category 1 / 3 / 4 on unit (x, z): TRUE when not drawn as its icon (a piece its
// actor draws; one without an actor yet, or beyond what the manager holds, is its leaf meanwhile)
extern "C" int Port_FtrDraw(void *fo, unsigned short *cell, int x, int z, void *mtx) {
    (void)fo, (void)mtx;
    return port_outdoor_ftr() && is_ftr(*cell) && leaf_find(key_of(x, z)) < 0 && FtrMgr_HasActorAtTown(x, z);
}

// FtrMgr_IsFurnitureUsable in town: not while wireless (a seat or a bed there would be the other players' to sync)
extern "C" BOOL Port_FtrTownUsable(void) { return !((CommManager *)gCommManager)->isOnline(); }

// FieldObjectShapeQuery::getUnitShape, the item at unit (x, z): a piece and the squares it covers have no shape of
// their own, its actor's collider is the piece's (as in a room). The shape record ({radius, height, kind} as
// FieldObj_GetShapeRecord gives it, kind 0: none), or 0 for the game's.
extern "C" const unsigned char *Port_FtrShape(unsigned short *p, int x, int z) {
    static const u8 kNone[4] = {0, 0, 0, 0};
    (void)x, (void)z;
    if (!port_outdoor_ftr() || !p || !Scene_InTown()) return 0;
    return *p == COVERED || is_ftr(*p) ? kNone : 0;
}

// Field_SetUnitItem: the town's unit (x, z) held `old` and now `item` (buried or not): a piece taken away clears its
// other squares, a piece put down marks them
extern "C" void Port_FtrSetUnit(int x, int z, unsigned short old, unsigned short item) {
    if (!port_outdoor_ftr() || !Scene_InTown() || old == item) return;
    if (is_ftr(old)) squares(old, x, z, FALSE);
    if (solid_ftr(x, z)) squares(item, x, z, TRUE);
}

// FieldAction_RequestDrop: the item dropped in town (furniture: turned the way the player faces) and, while
// FieldAction_FindDropUnit looks for its square, a piece's every square must be free (Port_FtrDropFits)
static u16 sDropping;
extern "C" unsigned short Port_FtrDropItem(unsigned short item) {
    sDropping = 0;
    if (!port_outdoor_ftr() || !is_ftr(item) || !Scene_InTown()) return item;
    Actor *p = (Actor *)PlayerActor_GetActor(4);
    if (p) item = (u16)((item & ~3) | ((u32)(u16)(p->rotY + 0x2000) >> 14 & 3));
    leaf_purge();
    sDropping = item;
    return item;
}
extern "C" void Port_FtrDropDone(void) { sDropping = 0; }
extern "C" int Port_FtrDropFits(void *checkFreeUnit, unsigned kind, void *map, int x, int z, void *from) {
    u16 *(*check)(u32, BlockMap *, s32, s32, void *) = (u16 * (*)(u32, BlockMap *, s32, s32, void *)) checkFreeUnit;
    BlockMap *m = (BlockMap *)map;
    if (!sDropping) return TRUE;
    FtrFp fp;
    u32 n = footprint(&fp, &sDropping);
    for (u32 i = 1; i < n; i++) {
        FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
        u16 *q = check(kind, m, x + t->x, z + t->z, from);
        if (!q || *q != EMPTY) return FALSE;
    }
    return TRUE;
}

// TreeDrop_SpawnSpecial put item on unit (x, z): furniture stays a leaf there
extern "C" void Port_FtrTreeDrop(int x, int z, unsigned short item) {
    if (!port_outdoor_ftr() || !is_ftr(item) || leaf_find(key_of(x, z)) >= 0) return;
    leaf_purge();
    sLeaf[sLeafNext] = (u16)(key_of(x, z) + 1);
    sLeafLanded[sLeafNext] = 0;
    sLeafNext = (u8)((sLeafNext + 1) % LEAVES);
}
#endif
