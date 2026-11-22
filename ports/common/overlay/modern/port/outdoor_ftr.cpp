// "Furniture outdoors" (include/port_options.h), after AC:WW+'s (github.com/migueliranzo/acww-plus, MIT; its
// src/outdoor_furniture.c and src/heap/ftr_load.c, the texture halving taken over): furniture dropped in town
// (items 0x3000-0x4ba3: model << 2 | facing) is drawn as its 3D model, turned the way the player faced, solid, a piece
// of 2 or 2x2 squares on all of them (its other squares hold 0xf031, the rooms' "covered by furniture" item).
// Furniture shaken out of a tree stays a leaf until picked up (in this scene).
// - The models: a cache of SLOTS, loaded one a frame, least recently drawn ones given up for a new one. Their
//   textures halved (a quarter of the VRAM) into two texture arenas and one palette block, cut from the game's own
//   VRAM allocator once the town has loaded (src/main/unk_020b7f7c.cpp: it has no free and stops the game when it
//   runs out, so the arenas leave RESERVE to it). A model that doesn't fit is a leaf (the game's icon) meanwhile.
// - Not ported: AC:WW+'s lamps (on / off with A) and sitting, experimental there.
// Game code (the game's flags; modern/port/ is built for the console ports only).
#ifdef ENHANCED_PORT
#include "types.h"
#include "port_options.h"
#include "gfx/Mtx43.h"
#include "gfx/CachedModel.h"
#include "sys/Heap.h"
#include "proto/main/unk_02063f3c.h"
#include "nitro/fs.h"
#include "sys/NNSFndArchive.h"
#include "actor/Actor.h"
#include "proto/autoload_2/unk_020e8558.h"

class FieldObjectManager;
class BlockMap;
struct FtrFp { s32 kind, dir; };  // (FtrFootprint_*: the footprint, 0 1x1, 1 2x1, 2 2x2, and the facing)
struct FtrTile { s16 x, z; };
extern "C" {
BOOL NNS_FndMountArchive(NNSFndArchive *arc, const char *name, void *narc);
BOOL NNS_FndUnmountArchive(NNSFndArchive *arc);
void *NNS_FndGetArchiveFileByName(const char *path);
void *NNS_G3dGetMdlSet(void *p);
void *NNS_G3dGetTex(void *p);
void NNS_G3dBindMdlTex(void *a, void *b);
void NNS_G3dBindMdlPltt(void *a, void *b);
u32 NNS_G3dTexGetRequiredSize(void *p);
u32 NNS_G3dTex4x4GetRequiredSize(void *p);
u32 NNS_G3dPlttGetRequiredSize(void *p);
BOOL Gfx3d_LoadTexWithKeys(void *tex, u32 texKey, u32 tex4x4Key);
BOOL Gfx3d_LoadPlttWithKey(void *tex, u32 plttKey);
s32 Str_SPrintf(char *buf, const char *fmt, ...);
void Mtx43_RotateY(Mtx43 *m, s32 angle);
void FieldObj_DrawModel(FieldObjectManager *o, CachedModel *p, Mtx43 m);
u16 *BlockMap_GetItemPtr(BlockMap *g, s32 hx, s32 hy, s32 lx, s32 ly, u8 layer);
FtrFp *FtrFootprint_Init(FtrFp *p, u16 *item);
s32 FtrFootprint_GetTileCount(FtrFp *p);
FtrTile *FtrFootprint_GetTileOffset(FtrFp *p, u32 idx);
void *PlayerActor_GetActor(s32 id);
void FieldPos_ToUnit(s32 *ox, s32 *oz, void *pos);
BOOL Scene_InTown();
BOOL TownBlockMap_IsBuried(void *g, s32 x, s32 z);
s32 FS_ReadFile(FSFile *f, void *buf, s32 n);
BOOL FS_CloseFile(FSFile *f);
extern BlockMap *gSceneBlockMap;
extern u32 sTexVramTexelALo, sTexVramTexelAHi, sTexVramIdxALo, sTexVramIdxAHi;  // (src/main/unk_020b7f7c.cpp)
extern u32 sTexVramTexelBLo, sTexVramTexelBHi, sTexVramIdxBLo, sTexVramIdxBHi, sPlttVramUsed, sPlttVramSize;
}

enum {
    FTR_LO = 0x3000, FTR_END = 0x4ba4, COVERED = 0xf031, EMPTY = 0xfff1,
    SLOTS = 24, ARENAS = 2, ALIGN = 0x40, PLTT_SLOT = 0x80,  // (every furniture palette is 0x80 bytes or less)
    TEX_RESERVE = 0x200, PLTT_RESERVE = 0x400, MIN_ARENA = 0x1000, MAX_ARENA = 0x8000,
    HEAP_MIN = 0xc000,  // the root heap's largest free block kept after a load
    SETTLE = 30, RETRY = 20,  // frames drawn before the arenas are cut / before a refused model is tried again
    LEAVES = 8, COVER = 64,
};

static BOOL is_ftr(u16 v) { return v >= FTR_LO && v < FTR_END; }
static u16 *tile(s32 x, s32 z) {
    BlockMap *g = gSceneBlockMap;
    return g && x >= 0 && z >= 0 ? BlockMap_GetItemPtr(g, x >> 4, z >> 4, x & 15, z & 15, 0) : 0;
}
static u16 key_of(s32 x, s32 z) { return (u16)((x & 0xff) | (z & 0xff) << 8); }

// --- the squares: tree drops kept as leaves, the squares the pieces drawn cover (this frame's and the last's: a
// marker is written or cleared by what they say; each entry counts while its anchor still holds furniture)
static u16 sLeaf[LEAVES];  // unit keys + 1 (0: free)
static u8 sLeafLanded[LEAVES], sLeafNext;  // (the drop is put on the square some frames later)
static struct { u16 sq, anchor; } sCover[2][COVER];
static int sCoverN[2], sCoverCur, sCoverValid;

static BOOL anchor_live(u16 k) {
    u16 *t = tile(k & 0xff, k >> 8);
    return t && is_ftr(*t);
}
static int leaf_find(u16 k) {
    for (int i = 0; i < LEAVES; i++)
        if (sLeaf[i] == k + 1) return i;
    return -1;
}
static void leaf_purge(void) {  // (leaves picked up: once their furniture was there)
    for (int i = 0; i < LEAVES; i++)
        if (sLeaf[i]) {
            if (anchor_live((u16)(sLeaf[i] - 1))) sLeafLanded[i] = 1;
            else if (sLeafLanded[i]) sLeaf[i] = 0;
        }
}
static u16 cover_anchor(u16 k) {  // the anchor (unit key + 1) of a drawn piece covering square k, 0 if none
    for (int b = 0; b < 2; b++)
        for (int i = 0; i < sCoverN[b]; i++)
            if (sCover[b][i].sq == k && anchor_live(sCover[b][i].anchor)) return (u16)(sCover[b][i].anchor + 1);
    return 0;
}
static u32 footprint(FtrFp *fp, u16 *item) {
    FtrFootprint_Init(fp, item);
    return fp->kind >= 0 && fp->kind < 3 ? (u32)FtrFootprint_GetTileCount(fp) : 1;
}

// --- the model cache
struct Slot {
    u16 model;  // 0xffff: free
    u8 arena, dist;
    u32 off, size;  // in the arena
    u32 used, frame;  // the access tick, the frame last drawn
    void *arc;  // the model's file (root heap): the model is bound inside it
};
static Slot sSlot[SLOTS];
static CachedModel sMdl[SLOTS];
static struct {
    FieldObjectManager *owner;
    u32 frame, tick, retry, negUntil, plttBase;
    u16 negModel;
    int claimed, px, pz;
    u32 arenaBase[ARENAS], arenaSize[ARENAS];
} C;

static void slot_free(Slot *s) {
    if (s->arc) Heap_Free(gRootHeap, s->arc);
    s->arc = 0;
    s->model = 0xffff;
}
static void cache_reset(FieldObjectManager *owner) {
    for (int i = 0; i < SLOTS; i++) slot_free(&sSlot[i]);
    __builtin_memset(&C, 0, sizeof C);
    C.owner = owner;
    C.retry = SETTLE;
    C.negModel = 0xffff;
}

// Cuts the arenas and the palette block from the game's allocator (its regions' free ends, as TexVram_AllocNormal
// takes them), each region left TEX_RESERVE.
static void claim_vram(void) {
    C.claimed = 1;
    u32 need = SLOTS * PLTT_SLOT;
    if (sPlttVramSize - sPlttVramUsed < need + PLTT_RESERVE) return;
    C.plttBase = sPlttVramUsed;
    sPlttVramUsed += need;
    u32 *lo[4] = {&sTexVramTexelBLo, &sTexVramIdxBLo, &sTexVramTexelALo, &sTexVramIdxALo};
    u32 *hi[4] = {&sTexVramTexelBHi, &sTexVramIdxBHi, &sTexVramTexelAHi, &sTexVramIdxAHi};
    for (int a = 0; a < ARENAS; a++) {
        int r = 0;
        for (int k = 1; k < 4; k++)
            if (*hi[k] - *lo[k] > *hi[r] - *lo[r]) r = k;
        u32 avail = *hi[r] - *lo[r];
        if (avail < MIN_ARENA + TEX_RESERVE) break;
        u32 size = (avail - TEX_RESERVE) & ~(u32)(ALIGN - 1);
        if (size > MAX_ARENA) size = MAX_ARENA;
        *hi[r] -= size;
        C.arenaBase[a] = *hi[r];
        C.arenaSize[a] = size;
    }
}

static int arena_gap(int a, u32 size) {  // first fit: the offset, -1 if none
    u32 pos = 0;
    for (int moved = 1; moved;) {
        if (pos + size > C.arenaSize[a]) return -1;
        moved = 0;
        for (int i = 0; i < SLOTS; i++) {
            Slot *s = &sSlot[i];
            if (s->model != 0xffff && s->arena == a && s->off < pos + size && pos < s->off + s->size)
                pos = s->off + s->size, moved = 1;
        }
    }
    return (int)pos;
}
// a slot to give up for a model at distance dist: not drawn this frame nor the last (the least recently used), else
// one clearly farther away; -1 if none
static int victim(u32 dist) {
    int v = -1;
    u32 best = 0xffffffff, far = dist + 2;
    for (int i = 0; i < SLOTS; i++)
        if (sSlot[i].model != 0xffff && sSlot[i].frame + 1 < C.frame && sSlot[i].used < best) best = sSlot[i].used, v = i;
    if (v >= 0) return v;
    for (int i = 0; i < SLOTS; i++)
        if (sSlot[i].model != 0xffff && sSlot[i].dist > far) far = sSlot[i].dist, v = i;
    return v;
}
static int pick_slot(u32 texSize, u32 dist) {  // a free slot with room in an arena (arena / off / size set), or -1
    u32 size = (texSize + ALIGN - 1) & ~(u32)(ALIGN - 1);
    for (;;) {
        int f = -1;
        for (int i = 0; i < SLOTS && f < 0; i++)
            if (sSlot[i].model == 0xffff) f = i;
        for (int a = 0; f >= 0 && a < ARENAS; a++) {
            int off = C.arenaSize[a] ? arena_gap(a, size) : -1;
            if (off >= 0) {
                sSlot[f].arena = (u8)a, sSlot[f].off = (u32)off, sSlot[f].size = size;
                return f;
            }
        }
        int v = victim(dist);
        if (v < 0) return -1;
        slot_free(&sSlot[v]);
    }
}

// Halves every texture of a TEX0 resource (2x nearest-neighbour, at least 8 texels a side) and packs the texels: a
// quarter of the VRAM. The dictionary gets the halved size (TEXIMAGE param and extraParam's original size, which the
// binding compares with the material's own to scale the texture coordinates). AC:WW+'s tex_halve.
static void tex_halve(u8 *tex) {
    u8 *dict = tex + *(u16 *)(tex + 0x0e);
    u32 count = dict[1];
    u8 *info = dict + *(u16 *)(dict + 6);
    u32 esz = *(u16 *)info;
    u8 *data = tex + *(u32 *)(tex + 0x14);
    u32 wpos = 0, last = 0;
    for (u32 done = 0; done < count; done++) {
        u32 best = 0xffffffff, bi = 0;  // the next texture in data order (packed front to back: reads stay ahead)
        for (u32 i = 0; i < count; i++) {
            u32 o = (*(u32 *)(info + 4 + i * esz) & 0xffff) << 3;
            if ((done == 0 || o > last) && o < best) best = o, bi = i;
        }
        if (best == 0xffffffff) break;
        last = best;
        u32 *ent = (u32 *)(info + 4 + bi * esz);
        u32 p = ent[0], off = (p & 0xffff) << 3, ws = p >> 20 & 7, hs = p >> 23 & 7, fmt = p >> 26 & 7;
        u32 bpp = fmt == 2 ? 2 : fmt == 3 ? 4 : fmt == 1 || fmt == 4 || fmt == 6 ? 8 : 0;
        u32 w = 8u << ws, h = 8u << hs;
        if (bpp == 0 || (ws == 0 && hs == 0)) {  // kept as it is, moved down
            u32 n = fmt == 5 ? w * h >> 2 : w * h * (fmt == 7 ? 16 : 8) >> 3;
            for (u32 k = 0; k < n; k++) data[wpos + k] = data[off + k];
            ent[0] = (p & ~0xffffu) | wpos >> 3;
            wpos += n;
            continue;
        }
        u32 nw = ws ? w >> 1 : w, nh = hs ? h >> 1 : h;
        for (u32 y = 0; y < nh; y++)
            for (u32 x = 0; x < nw; x++) {
                u32 si = (hs ? y << 1 : y) * w + (ws ? x << 1 : x), di = y * nw + x, v;
                if (bpp == 8) {
                    data[wpos + di] = data[off + si];
                } else if (bpp == 4) {
                    v = data[off + (si >> 1)] >> ((si & 1) << 2) & 0xf;
                    u8 *d = &data[wpos + (di >> 1)];
                    *d = (u8)((*d & ~(0xf << ((di & 1) << 2))) | v << ((di & 1) << 2));
                } else {
                    v = data[off + (si >> 2)] >> ((si & 3) << 1) & 3;
                    u8 *d = &data[wpos + (di >> 2)];
                    *d = (u8)((*d & ~(3 << ((di & 3) << 1))) | v << ((di & 3) << 1));
                }
            }
        ent[0] = (p & ~(0xffffu | 7u << 20 | 7u << 23)) | wpos >> 3 | (ws ? ws - 1 : 0) << 20 | (hs ? hs - 1 : 0) << 23;
        ent[1] = (ent[1] & ~0x3fffffu) | nw | nh << 11;
        wpos = (wpos + (nw * nh * bpp >> 3) + 7) & ~7u;
    }
    *(u16 *)(tex + 0x0c) = (u16)(wpos >> 3);  // (sizeTex: what NNS_G3dTexGetRequiredSize reports and loads)
}
// After binding, a material whose texture is smaller than it was made for has magW / magH != 1.0, applied only through
// the texture matrix: turned on (TEXMTX_USE, texgen from the texture coordinates). AC:WW+'s mdl_enable_tex_mag.
static void mdl_tex_mag(u8 *mdl) {
    u8 *resmat = mdl + *(u32 *)(mdl + 8);
    u8 *dict = resmat + 4;
    u8 *info = dict + *(u16 *)(dict + 6);
    u32 esz = *(u16 *)info;
    for (u32 i = 0; i < dict[1]; i++) {
        u8 *md = resmat + *(u32 *)(info + 4 + i * esz);
        if (*(s32 *)(md + 0x24) != 0x1000 || *(s32 *)(md + 0x28) != 0x1000) {
            *(u16 *)(md + 0x1e) |= 1;
            *(u32 *)(md + 0x14) |= 1u << 30;
            *(u32 *)(md + 0x18) |= 3u << 30;
        }
    }
}

// A file's size once loaded (an LZ77 file's unpacked one plus its packed copy, which File_LoadAlloc reads into the
// root heap too); 0 if it isn't there.
static u32 file_need(const char *path) {
    FSFile f;
    u32 hdr[2];
    if (!File_Open(&f, path)) return 0;
    u32 size = (u32)(f.prop.file.end - f.prop.file.start), need = size;
    if (size >= 8 && FS_ReadFile(&f, hdr, 8) == 8 && (hdr[0] == 0x37375a4c || hdr[0] == 0x4c5a3737)) need += hdr[1] >> 8;
    FS_CloseFile(&f);
    return need;
}

static int load_model(u16 model, u32 dist) {
    char ap[40], tp[40];
    Str_SPrintf(ap, "/ftr/%d/%d/%04x.arc", model >> 8, (model & 0xff) >> 4, model);
    Str_SPrintf(tp, "/ftr/%d/%d/%04x.nsbtx", model >> 8, (model & 0xff) >> 4, model);
    u32 na = file_need(ap), nt = file_need(tp);
    if (!na || !nt || gRootHeap->getMaxFreeBlockSize() < na + nt + HEAP_MIN) return -1;
    void *texFile = File_LoadAlloc(tp, gRootHeap, -4, 0);
    if (!texFile) return -1;
    void *tex = NNS_G3dGetTex(texFile);
    int s = -1;
    if (tex && NNS_G3dTex4x4GetRequiredSize(tex) == 0 && NNS_G3dPlttGetRequiredSize(tex) <= PLTT_SLOT) {
        tex_halve((u8 *)tex);
        s = pick_slot(NNS_G3dTexGetRequiredSize(tex), dist);
    }
    void *arc = s >= 0 ? File_LoadAlloc(ap, gRootHeap, 4, 0) : 0;
    u8 *set = 0;
    if (arc) {
        NNSFndArchive blk;
        if (NNS_FndMountArchive(&blk, "FTR", arc)) {
            set = (u8 *)NNS_G3dGetMdlSet(NNS_FndGetArchiveFileByName("FTR:a/bmd/bmd0"));
            NNS_FndUnmountArchive(&blk);
        }
    }
    if (!set) {
        if (arc) Heap_Free(gRootHeap, arc);
        Heap_Free(gRootHeap, texFile);
        return -1;
    }
    Slot *sl = &sSlot[s];
    u32 texSize = NNS_G3dTexGetRequiredSize(tex), plttSize = NNS_G3dPlttGetRequiredSize(tex);
    u32 texAddr = C.arenaBase[sl->arena] + sl->off, plttAddr = C.plttBase + (u32)s * PLTT_SLOT;
    Gfx3d_LoadTexWithKeys(tex, (texSize >> 4) << 16 | (texAddr >> 3 & 0xffff), 0);
    Gfx3d_LoadPlttWithKey(tex, (plttSize >> 3) << 16 | (plttAddr >> 3 & 0xffff));
    void *mdl = set + *(u32 *)(set + *(u16 *)(set + 0xe) + 0xc);  // (the set's first model)
    NNS_G3dBindMdlTex(mdl, tex);
    NNS_G3dBindMdlPltt(mdl, tex);
    mdl_tex_mag((u8 *)mdl);
    Heap_Free(gRootHeap, texFile);  // (the binding copied what the materials need)
    sMdl[s].resMdl = (NNSG3dResMdl *)mdl;
    sMdl[s].initRenderObj();
    sl->model = model;
    sl->arc = arc;
    return s;
}

// --- the game's calls (include/port_options.h)

// FieldObj_DrawUnits starts: a new frame
extern "C" void Port_FtrBeginDraw(void *fo) {
    FieldObjectManager *o = (FieldObjectManager *)fo;
    if (!port_outdoor_ftr()) return;
    if (o != C.owner) cache_reset(o);
    C.frame++;
    sCoverCur ^= 1;
    sCoverN[sCoverCur] = 0;
    sCoverValid = 1;
    leaf_purge();
    Actor *p = (Actor *)PlayerActor_GetActor(4);
    C.px = C.pz = -1000;
    if (p) FieldPos_ToUnit(&C.px, &C.pz, &p->position);
}

// FieldObjectManager::onDelete: the scene ends
extern "C" void Port_FtrRelease(void) {
    cache_reset(0);
    sCoverN[0] = sCoverN[1] = 0;
    sCoverValid = 0;
    __builtin_memset(sLeaf, 0, sizeof sLeaf);
}

// FieldObj_DrawUnits, an item of category 1 / 3 / 4 on unit (x, z): TRUE when drawn as furniture
extern "C" int Port_FtrDraw(void *fo, unsigned short *cell, int x, int z, void *mtx) {
    FieldObjectManager *o = (FieldObjectManager *)fo;
    Mtx43 *m = (Mtx43 *)mtx;
    if (!port_outdoor_ftr() || !is_ftr(*cell) || o != C.owner || leaf_find(key_of(x, z)) >= 0) return FALSE;
    FtrFp fp;
    u32 n = footprint(&fp, cell);
    for (u32 i = 1; i < n && sCoverN[sCoverCur] < COVER; i++) {
        FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
        sCover[sCoverCur][sCoverN[sCoverCur]].sq = key_of(x + t->x, z + t->z);
        sCover[sCoverCur][sCoverN[sCoverCur]++].anchor = key_of(x, z);
    }
    u16 model = (u16)((*cell - FTR_LO) >> 2);
    s32 dx = x - C.px, dz = z - C.pz;
    u32 dist = (u32)(dx < 0 ? -dx : dx) > (u32)(dz < 0 ? -dz : dz) ? (u32)(dx < 0 ? -dx : dx) : (u32)(dz < 0 ? -dz : dz);
    if (dist > 255) dist = 255;
    int s = -1;
    for (int i = 0; i < SLOTS && s < 0; i++)
        if (sSlot[i].model == model) s = i;
    if (s < 0) {
        // (one load a frame, after the scene has settled; a refused model waits RETRY frames)
        if (C.frame < C.retry || (model == C.negModel && C.frame < C.negUntil)) return FALSE;
        if (!C.claimed) claim_vram();
        C.retry = C.frame + 1;
        if (!C.arenaSize[0] || (s = load_model(model, dist)) < 0) {
            C.negModel = model, C.negUntil = C.frame + RETRY;
            return FALSE;
        }
    }
    Slot *sl = &sSlot[s];
    sl->used = ++C.tick;
    if (sl->frame != C.frame || dist < sl->dist) sl->dist = (u8)dist;
    sl->frame = C.frame;
    Mtx43 t = *m;
    if (fp.kind == 2)  // (a 2x2 piece stands on the corner its squares share: half a square on in x and z)
        for (int i = 0; i < 3; i++) t.m[9 + i] += t.m[i] + t.m[6 + i];
    if (*cell & 3) Mtx43_RotateY(&t, (*cell & 3) << 14);
    FieldObj_DrawModel(o, &sMdl[s], t);
    return TRUE;
}

// FieldObjectShapeQuery::getUnitShape, the item at unit (x, z): furniture and the squares it covers are solid (a
// missing marker written, an orphaned one cleared). The shape record ({radius, height, kind} as FieldObj_GetShapeRecord
// gives it), or 0 for the game's.
extern "C" const unsigned char *Port_FtrShape(unsigned short *p, int x, int z) {
    static const u8 kSolid[4] = {0x0c, 0x10, 0x06, 0}, kNone[4] = {0, 0, 0, 0};
    if (!port_outdoor_ftr() || !p || !Scene_InTown()) return 0;
    if (is_ftr(*p)) {
        if (leaf_find(key_of(x, z)) >= 0 || TownBlockMap_IsBuried(gSceneBlockMap, x, z)) return 0;  // (a crack)
        FtrFp fp;
        u32 n = footprint(&fp, p);
        for (u32 i = 1; i < n; i++) {
            FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
            u16 *q = tile(x + t->x, z + t->z);
            if (q && *q == EMPTY) *q = COVERED;
        }
        return kSolid;
    }
    if (*p == EMPTY) {  // (a second square can be asked about before its anchor)
        if (!cover_anchor(key_of(x, z))) return 0;
        *p = COVERED;
        return kSolid;
    }
    if (*p == COVERED && sCoverValid) {
        if (cover_anchor(key_of(x, z))) return kSolid;
        *p = EMPTY;  // (its piece was picked up)
        return kNone;
    }
    return 0;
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
