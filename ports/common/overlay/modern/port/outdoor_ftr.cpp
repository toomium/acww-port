// "Furniture outdoors" (include/port_options.h), after AC:WW+'s (github.com/migueliranzo/acww-plus, MIT; its
// src/outdoor_furniture.c and src/heap/ftr_load.c, the texture halving taken over): furniture dropped in town
// (items 0x3000-0x4ba3: model << 2 | facing) is drawn as its 3D model, turned the way the player faced, solid, a piece
// of 2 or 2x2 squares on all of them (its other squares hold 0xf031, the rooms' "covered by furniture" item).
// Furniture shaken out of a tree stays a leaf until picked up (in this scene).
// - The models: a cache of SLOTS, loaded one a frame, least recently drawn ones given up for a new one. Their textures
//   go to the port's own texture memory (gpu3d_tex_uploads.h: image slot 3, 128 KB, which the town leaves without a
//   VRAM bank; the game's allocator has about 46 KB free there and stops the game when it runs out), their palettes
//   to one block cut from the game's palette VRAM once the town has loaded (PLTT_RESERVE left to it). A model that
//   doesn't fit is a leaf (the game's icon) meanwhile. Textures in full; one that finds no room while every model is
//   in view is halved (AC:WW+'s tex_halve: a quarter of the memory), giving up farther models.
// - Not ported: AC:WW+'s lamps (on / off with A) and sitting, experimental there.
// Game code (the game's flags; modern/port/ is built for the console ports only).
#ifdef ENHANCED_PORT
#include "types.h"
#include "port_options.h"
#include "gfx/Mtx43.h"
#include "gfx/CachedModel.h"
#include "gfx/ModelAnim.h"
#include "gfx/NNSG3dResAnmCommon.h"
#include "sys/Heap.h"
#include "proto/main/unk_02063f3c.h"
#include "nitro/fs.h"
#include "sys/NNSFndArchive.h"
#include "actor/Actor.h"
#include "town/BlockMap.h"
#include "proto/autoload_2/unk_020e8558.h"

class FieldObjectManager;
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
void NNS_G3dTexSetTexKey(void *tex, u32 texKey, u32 tex4x4Key);
BOOL Gfx3d_LoadPlttWithKey(void *tex, u32 plttKey);
s32 Str_SPrintf(char *buf, const char *fmt, ...);
void Mtx43_RotateY(Mtx43 *m, s32 angle);
s16 SceneLights_GetRoomColor(void);
void NNS_G3dMdlSetMdlEmiAll(NNSG3dResMdl *mdl, u16 emi);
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
extern u32 sPlttVramUsed, sPlttVramSize;  // (src/main/unk_020b7f7c.cpp)
int gpu3d_port_slot_free(void);  // (gpu3d_tex_uploads.h)
s32 FtrInfo_GetDmaUnk02(s32 n);  // (the furniture's behaviour kind: 1 animates on its own, FtrBasic)
u8 *func_021065dc(u8 *p);  // (an animation file's set, then its animation i: bca, bma, bva, bta, btp; FtrModelRes)
u8 *func_021065f8(u8 *p, u32 i);
u8 *func_02106618(u8 *p);
u8 *func_02106634(u8 *p, u32 i);
u8 *func_02106788(u8 *p);
u8 *func_021067a4(u8 *p, u32 i);
u8 *func_02106654(u8 *p);
u8 *func_02106670(u8 *p, u32 i);
u8 *func_02106690(u8 *p);
u8 *func_021066ac(u8 *p, u32 i);

void gpu3d_port_slot_write(u32 off, const void *src, u32 len);
}

enum {
    FTR_LO = 0x3000, FTR_END = 0x4ba4, COVERED = 0xf031, EMPTY = 0xfff1,
    SLOTS = 32, ALIGN = 0x40, PLTT_SLOT = 0x80,  // (every furniture palette is 0x80 bytes or less)
    PORT_SLOT = 0x60000, PORT_SIZE = 0x20000, PLTT_RESERVE = 0x400,
    HEAP_MIN = 0xc000,  // the root heap's largest free block kept after a load
    SETTLE = 30, RETRY = 20,  // frames drawn before the palettes are cut / before a refused model is tried again
    LEAVES = 8,
};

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
// a piece other than the one at (ax, az) covering square (x, z) (footprints reach one square: 2x1, 2x2)
static BOOL covered_by_other(s32 x, s32 z, s32 ax, s32 az) {
    for (s32 dz = -1; dz <= 1; dz++)
        for (s32 dx = -1; dx <= 1; dx++) {
            s32 px = x + dx, pz = z + dz;
            if ((px == ax && pz == az) || !solid_ftr(px, pz)) continue;
            FtrFp fp;
            u32 n = footprint(&fp, tile(px, pz));
            for (u32 i = 1; i < n; i++) {
                FtrTile *t = FtrFootprint_GetTileOffset(&fp, i);
                if (px + t->x == x && pz + t->z == z) return TRUE;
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

// --- the model cache
struct Slot {
    u16 model;  // 0xffff: free
    u8 dist;
    u32 off, size;  // in the port's texture memory
    u32 used, frame;  // the access tick, the frame last drawn
    void *arc;  // the model's file (root heap): the model is bound inside it
    void *tex;  // its texture file, kept for a texture pattern animation (else freed once bound)
};
static Slot sSlot[SLOTS];
static CachedModel sMdl[SLOTS];
// A furniture that animates on its own indoors (behaviour kind 1, FtrBasic: an aquarium, a fan; and the switchable ones of
// kind 0x19 but their bma, below) loops its animations
// outdoors too, as FtrActor::initAnims sets them up: joints (bca), materials (bma), visibility (bva), texture SRT (bta),
// texture patterns (btp); their objects in the root heap
enum { ANIMS = 5, LAMP_KIND = 0x19, LAMPS = 16 };
static ModelAnim sAnim[SLOTS][ANIMS];
static u16 sLampFrames[SLOTS];  // (a lamp model's bma frames)
// A switchable piece (behaviour kind 0x19, FtrKind19 indoors: lamps, sprinklers, fountains) is switched with A, as
// indoors: its other animations loop, its material animation (bma) runs forward to switch it on (off: frame 0, on: the
// last), back to switch it off. Each lamp's state by its square, in RAM (kept
// across scenes until the square holds no lamp); the model is shared, so its frame is set before each lamp is drawn.
static struct { u16 key; u8 on; s32 frame; } sLamp[LAMPS];  // (key: unit key + 1, 0 free; frame fx32)
static struct {
    FieldObjectManager *owner;
    u32 frame, tick, retry, negUntil, plttBase;
    u16 negModel;
    int claimed, ready, px, pz;
} C;
static int sScanned = -1;  // (the option's state the town map was put right for, -1: not yet in this town)

static void slot_free(Slot *s) {
    for (int k = 0; k < ANIMS; k++) {
        ModelAnim *a = &sAnim[s - sSlot][k];
        if (a->anmObj) Heap_Free(gRootHeap, a->anmObj);
        a->anmObj = 0, a->resMdl = 0;
    }
    if (s->arc) Heap_Free(gRootHeap, s->arc);
    if (s->tex) Heap_Free(gRootHeap, s->tex);
    s->arc = s->tex = 0;
    s->model = 0xffff;
}
// the animations of slot s's model (its archive mounted): set up looping from frame 0, as FtrBasic's (kind 1)
static void anims_init(int s, void *tex) {
    static const char *const kNames[ANIMS] = {"FTR:a/bca/bca0", "FTR:a/bma/bma0", "FTR:a/bva/bva0", "FTR:a/bta/bta0",
                                              "FTR:a/btp/btp0"};
    NNSG3dResMdl *mdl = sMdl[s].resMdl;
    for (int k = 0; k < ANIMS; k++) {
        u8 *h = (u8 *)NNS_FndGetArchiveFileByName(kNames[k]);
        if (!h || gRootHeap->getMaxFreeBlockSize() < HEAP_MIN) continue;
        u8 *r = k == 0 ? func_021065f8(func_021065dc(h), 0) : k == 1 ? func_02106634(func_02106618(h), 0) :
                k == 2 ? func_021067a4(func_02106788(h), 0) : k == 3 ? func_02106670(func_02106654(h), 0) :
                         func_021066ac(func_02106690(h), 0);
        ModelAnim *a = &sAnim[s][k];
        if (!r || !(k == 0 || k == 2 ? a->allocJointAnm(mdl, gRootHeap) : a->allocMatAnm(mdl, gRootHeap))) continue;
        if (k == 1) sLampFrames[s] = ((NNSG3dResAnmCommon *)r)->numFrame;
        if (k == 4) a->initWithTex(r, tex, 0, 0x1000, 0);
        else a->init(r, 0, 0x1000, 0);
        a->addToRenderObj(sMdl[s].getRenderObj());
    }
}
static void cache_reset(FieldObjectManager *owner) {
    for (int i = 0; i < SLOTS; i++) slot_free(&sSlot[i]);
    __builtin_memset(&C, 0, sizeof C);
    C.owner = owner;
    C.retry = SETTLE;
    C.negModel = 0xffff;
}

// The palette block from the game's allocator (its end moved, as PlttVram_AllocRaw does), once the town has loaded;
// the textures' memory is free (no bank in slot 3)
static void claim_vram(void) {
    C.claimed = 1;
    u32 need = SLOTS * PLTT_SLOT;
    if (!gpu3d_port_slot_free() || sPlttVramSize - sPlttVramUsed < need + PLTT_RESERVE) return;
    C.plttBase = sPlttVramUsed;
    sPlttVramUsed += need;
    C.ready = 1;
}

static int gap(u32 size) {  // first fit: the offset, -1 if none
    u32 pos = 0;
    for (int moved = 1; moved;) {
        if (pos + size > PORT_SIZE) return -1;
        moved = 0;
        for (int i = 0; i < SLOTS; i++) {
            Slot *s = &sSlot[i];
            if (s->model != 0xffff && s->off < pos + size && pos < s->off + s->size)
                pos = s->off + s->size, moved = 1;
        }
    }
    return (int)pos;
}
// a slot to give up for a model at distance dist: not drawn this frame nor the last (the least recently used), else
// (far) one clearly farther away; -1 if none
static int victim(u32 dist, int far_) {
    int v = -1;
    u32 best = 0xffffffff, far = dist + 2;
    for (int i = 0; i < SLOTS; i++)
        if (sSlot[i].model != 0xffff && sSlot[i].frame + 1 < C.frame && sSlot[i].used < best) best = sSlot[i].used, v = i;
    if (v >= 0 || !far_) return v;
    for (int i = 0; i < SLOTS; i++)
        if (sSlot[i].model != 0xffff && sSlot[i].dist > far) far = sSlot[i].dist, v = i;
    return v;
}
static int pick_slot(u32 texSize, u32 dist, int far_) {  // a free slot with room (off / size set), or -1
    u32 size = (texSize + ALIGN - 1) & ~(u32)(ALIGN - 1);
    for (;;) {
        int f = -1;
        for (int i = 0; i < SLOTS && f < 0; i++)
            if (sSlot[i].model == 0xffff) f = i;
        int off = f >= 0 ? gap(size) : -1;
        if (off >= 0) {
            sSlot[f].off = (u32)off, sSlot[f].size = size;
            return f;
        }
        int v = victim(dist, far_);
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
        // (full size while there is room or a model out of view to give up; else halved, giving up farther ones)
        s = pick_slot(NNS_G3dTexGetRequiredSize(tex), dist, 0);
        if (s < 0) {
            tex_halve((u8 *)tex);
            s = pick_slot(NNS_G3dTexGetRequiredSize(tex), dist, 1);
        }
    }
    void *arc = s >= 0 ? File_LoadAlloc(ap, gRootHeap, 4, 0) : 0;
    u8 *set = 0;
    NNSFndArchive blk;
    if (arc && NNS_FndMountArchive(&blk, "FTR", arc)) {
        set = (u8 *)NNS_G3dGetMdlSet(NNS_FndGetArchiveFileByName("FTR:a/bmd/bmd0"));
        if (!set) NNS_FndUnmountArchive(&blk);
    }
    if (!set) {
        if (arc) Heap_Free(gRootHeap, arc);
        Heap_Free(gRootHeap, texFile);
        return -1;
    }
    Slot *sl = &sSlot[s];
    // the texels into the port's memory as NNS_G3dTexLoad would into VRAM (the key, the data, the "loaded" flag)
    u32 texSize = NNS_G3dTexGetRequiredSize(tex), plttSize = NNS_G3dPlttGetRequiredSize(tex);
    u32 texAddr = PORT_SLOT + sl->off, plttAddr = C.plttBase + (u32)s * PLTT_SLOT;
    NNS_G3dTexSetTexKey(tex, (texSize >> 4) << 16 | (texAddr >> 3 & 0xffff), 0);
    gpu3d_port_slot_write(sl->off, (u8 *)tex + *(u32 *)((u8 *)tex + 0x14), texSize);
    *(u16 *)((u8 *)tex + 0x10) |= 1;
    Gfx3d_LoadPlttWithKey(tex, (plttSize >> 3) << 16 | (plttAddr >> 3 & 0xffff));
    void *mdl = set + *(u32 *)(set + *(u16 *)(set + 0xe) + 0xc);  // (the set's first model)
    NNS_G3dBindMdlTex(mdl, tex);
    NNS_G3dBindMdlPltt(mdl, tex);
    mdl_tex_mag((u8 *)mdl);  // (a halved texture's coordinates scaled)
    sMdl[s].resMdl = (NNSG3dResMdl *)mdl;
    sMdl[s].initRenderObj();
    BOOL pattern = NNS_FndGetArchiveFileByName("FTR:a/btp/btp0") != 0;
    if (FtrInfo_GetDmaUnk02(model) == 1 || FtrInfo_GetDmaUnk02(model) == LAMP_KIND) anims_init(s, tex);
    NNS_FndUnmountArchive(&blk);
    sl->model = model;
    sl->arc = arc;
    if (sAnim[s][4].anmObj && pattern) sl->tex = texFile;  // (a texture pattern switches between its textures)
    else Heap_Free(gRootHeap, texFile);  // (the binding copied what the materials need)
    return s;
}

// --- the game's calls (include/port_options.h)

// FieldObj_DrawUnits starts: a new frame (the first in a town, or the option changed: the town map put right)
extern "C" void Port_FtrBeginDraw(void *fo) {
    FieldObjectManager *o = (FieldObjectManager *)fo;
    int on = port_outdoor_ftr() && Scene_InTown();
    if (o != C.owner) cache_reset(o), sScanned = -1;
    if (on != sScanned) rescan(on), sScanned = on;
    if (!on) return;
    C.frame++;
    leaf_purge();
    for (int i = 0; i < LAMPS; i++)  // (a lamp switched: its frame a step on toward lit or out)
        if (sLamp[i].key) {
            u16 k = (u16)(sLamp[i].key - 1);
            u16 *t = tile(k & 0xff, k >> 8);
            if (!t || !is_ftr(*t) || FtrInfo_GetDmaUnk02((*t - FTR_LO) >> 2) != LAMP_KIND) sLamp[i].key = 0;
            else sLamp[i].frame += sLamp[i].on ? 0x1000 : -0x1000;  // (clamped to the animation where drawn)
        }
    for (int i = 0; i < SLOTS; i++)  // (the animations a frame on, as FtrActor's)
        for (int k = 0; sSlot[i].model != 0xffff && k < ANIMS; k++)
            if (sAnim[i][k].anmObj && (k != 1 || FtrInfo_GetDmaUnk02(sSlot[i].model) != LAMP_KIND)) {
                sAnim[i][k].step();
                *(s32 *)sAnim[i][k].anmObj = sAnim[i][k].curFrame;  // (NNSG3dAnmObj::frame)
            }
    Actor *p = (Actor *)PlayerActor_GetActor(4);
    C.px = C.pz = -1000;
    if (p) FieldPos_ToUnit(&C.px, &C.pz, &p->position);
}

// FieldObjectManager::onDelete: the scene ends
extern "C" void Port_FtrRelease(void) {
    cache_reset(0);
    sScanned = -1;
    __builtin_memset(sLeaf, 0, sizeof sLeaf);
}

// FieldObj_DrawUnits, an item of category 1 / 3 / 4 on unit (x, z): TRUE when drawn as furniture
extern "C" int Port_FtrDraw(void *fo, unsigned short *cell, int x, int z, void *mtx) {
    FieldObjectManager *o = (FieldObjectManager *)fo;
    Mtx43 *m = (Mtx43 *)mtx;
    if (!port_outdoor_ftr() || !is_ftr(*cell) || o != C.owner || leaf_find(key_of(x, z)) >= 0) return FALSE;
    FtrFp fp;
    footprint(&fp, cell);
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
        if (!C.ready || (s = load_model(model, dist)) < 0) {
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
    // (as FieldObj_DrawModel, but through the render object: its joints and animations, which drawShapesDirect, the
    // town's way for its one-joint icons, leaves out)
    *(Mtx43 *)sMdl[s].unk_64 = t;
    if (sAnim[s][1].anmObj && FtrInfo_GetDmaUnk02(model) == LAMP_KIND) {  // (this lamp's frame: out unless switched)
        s32 last = ((s32)sLampFrames[s] - 1) << 12, f = 0;
        for (int i = 0; i < LAMPS; i++)
            if (sLamp[i].key == key_of(x, z) + 1) {
                if (sLamp[i].frame < 0) sLamp[i].frame = 0;
                if (sLamp[i].frame > last) sLamp[i].frame = last;
                f = sLamp[i].frame;
            }
        *(s32 *)sAnim[s][1].anmObj = f;  // (NNSG3dAnmObj::frame)
    }
    sMdl[s].drawScaled(NULL);
    NNS_G3dMdlSetMdlEmiAll(sMdl[s].resMdl, SceneLights_GetRoomColor());
    return TRUE;
}

// FieldObjectShapeQuery::getUnitShape, the item at unit (x, z): furniture and the squares it covers are solid. The
// shape record ({radius, height, kind} as FieldObj_GetShapeRecord gives it), or 0 for the game's.
extern "C" const unsigned char *Port_FtrShape(unsigned short *p, int x, int z) {
    static const u8 kSolid[4] = {0x0c, 0x10, 0x06, 0};
    if (!port_outdoor_ftr() || !p || !Scene_InTown()) return 0;
    return *p == COVERED || (is_ftr(*p) && solid_ftr(x, z)) ? kSolid : 0;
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

// PlayerActor_FieldUseTool, A with empty hands: a switchable piece on the square ahead switched (TRUE: A used)
extern "C" int Port_FtrUse(void *player) {
    Actor *p = (Actor *)player;
    if (!port_outdoor_ftr() || !Scene_InTown() || !p) return 0;
    static const s8 kAhead[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};  // (facing down, right, up, left)
    u32 d = (u32)(u16)(p->rotY + 0x2000) >> 14 & 3;
    s32 x, z;
    FieldPos_ToUnit(&x, &z, &p->position);
    x += kAhead[d][0], z += kAhead[d][1];
    if (!solid_ftr(x, z) || FtrInfo_GetDmaUnk02((*tile(x, z) - FTR_LO) >> 2) != LAMP_KIND) return 0;
    int i, free_ = -1;
    for (i = 0; i < LAMPS && sLamp[i].key != key_of(x, z) + 1; i++)
        if (!sLamp[i].key && free_ < 0) free_ = i;
    if (i == LAMPS) {
        if (free_ < 0) return 0;
        i = free_, sLamp[i].key = (u16)(key_of(x, z) + 1), sLamp[i].on = 0, sLamp[i].frame = 0;
    }
    sLamp[i].on ^= 1;
    return 1;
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
