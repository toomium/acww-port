// The port's texture uploads copied piecemeal (ENHANCED_PORT): included once in gpu3d_tex.h, before
// g3_tex_setup.

int gG3TexParts = -1;
u32 gG3TexPart[G3_TEX_PARTS][2];
// The port's own texture memory: image slot 3 (0x60000-0x7ffff in the textures' addresses) where no VRAM bank is
// mapped to it - the town maps banks A-C alone (GX_GetBankForTex 7) - shown from this buffer instead of zeros. Only
// the renderer sees it: the port's code writes its textures here directly (gpu3d_port_slot_write, "Furniture
// outdoors": modern/port/outdoor_ftr.cpp), the game's own uploads go to its banks as before.
static u8 sPortSlot[IMG_SLOT];
static u32 sPortLo = ~0u, sPortHi;  // (the bytes written since the renderer took them)
static int sPortUsed;
int gpu3d_port_slot_free(void) {  // no bank in slot 3 (as the renderer last saw the banks)
    for (int b = 0; b < 4; b++)
        if ((gG3VramCnt[b] & 0x87) == 0x83 && (gG3VramCnt[b] >> 3 & 3) == 3) return 0;
    return 1;
}
void gpu3d_port_slot_write(u32 off, const void *src, u32 len) {
    if (off >= IMG_SLOT || len > IMG_SLOT - off || !len) return;
    memcpy(sPortSlot + off, src, len);
    if (off < sPortLo) sPortLo = off;
    if (off + len > sPortHi) sPortHi = off + len;
    sPortUsed = 1;
}
static int g3_port_slot_dirty(void) { return sPortLo != ~0u; }
static void g3_port_slot_fill(int s, u8 *d) {  // (a slot without a bank, taken in full)
    if (s == 3 && sPortUsed) memcpy(d, sPortSlot, IMG_SLOT);
    else memset(d, 0, IMG_SLOT);
    if (s == 3) sPortLo = ~0u, sPortHi = 0;
}
// the bytes written since: into slot 3's image while it has no bank, a part for the backends' versions; 0 when the
// parts are full (the slots then taken in full)
static int g3_port_slot_parts(int *parts) {
    if (sPortLo == ~0u) return 1;
    if (!sNImg[3]) {
        if (*parts >= G3_TEX_PARTS) return 0;
        memcpy(sImgFlat + 3 * IMG_SLOT + sPortLo, sPortSlot + sPortLo, sPortHi - sPortLo);
        gG3TexPart[*parts][0] = 3 * IMG_SLOT + sPortLo, gG3TexPart[(*parts)++][1] = sPortHi - sPortLo;
    }
    sPortLo = ~0u, sPortHi = 0;
    return 1;
}

// The port: only the uploads since the last call copied into the flat images, while no remap came between
// (the slots' banks as before) and their slot has that bank alone (none OR-ed); a texture upload changed 640 KB
// of copies and comparisons before (gpu3d_pica.c track). 0: not possible, the slots taken in full.
static int g3_tex_uploads(void) {
    unsigned up[G3_TEX_PARTS][3];
    int n = host_vram_take_uploads(up, G3_TEX_PARTS), parts = 0;
    if (n < 0 || !gG3Banks) return 0;
    for (int k = 0; k < n; k++) {
        unsigned b = up[k][0], off = up[k][1], len = up[k][2];
        u8 c = b < 7 ? gG3VramCnt[b] : 0;
        if (!(c & 0x80) || (c & 7) != 3 || !gG3Banks[b] || !len) continue;  // (not in a texture slot)
        int ofs = c >> 3 & 3;
        u32 at;  // (in the image slots, or | 1u << 31 the palette slots)
        if (b < 4) {
            if (sNImg[ofs] != 1) return 0;
            at = (u32)ofs * IMG_SLOT + off;
        } else if (b == 4) {  // (bank E: palette slots 0-3, as its offset)
            for (unsigned s = off / PAL_SLOT; s <= (off + len - 1) / PAL_SLOT; s++)
                if (sNPal[s] != 1) return 0;
            at = off | 1u << 31;
        } else {
            int s = (ofs & 1) + (ofs >> 1) * 4;
            if (sNPal[s] != 1) return 0;
            at = ((u32)s * PAL_SLOT + off) | 1u << 31;
        }
        memcpy((at >> 31 ? sPalFlat : sImgFlat) + (at & 0x7fffffff), gG3Banks[b] + off, len);
        gG3TexPart[parts][0] = at, gG3TexPart[parts++][1] = len;
    }
    if (!g3_port_slot_parts(&parts)) return 0;
    gG3TexParts = parts;
    return 1;
}
