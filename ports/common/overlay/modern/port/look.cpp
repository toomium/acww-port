// "Change my look" (include/port_options.h), after AC:WW+'s (github.com/migueliranzo/acww-plus, MIT): the upstairs
// phone's Service Center gets "Change my look." for the skin tone, the shoes' and the socks' colours. AC:WW+'s
// texts, colours and the body palette's entries are kept; the rest is written for the decompilation's code. Game code
// (the game's flags, modern/port/ is built for the console ports only).
//   0x43 "What would you like to change?"  Skin tone. -> 0x44, Shoes. -> 0x47, Socks. -> 0x48, That's all. -> 0x1f
//   0x44 "What kind of skin tone ...?"      Lighter. -> 0x45, Darker. -> 0x46, This is fine. -> 0x43
//   0x45 / 0x46 one tone lighter / darker, back to 0x44; 0x47 / 0x48 the next shoe / sock colour, back to 0x43
// The choices are the messages' own (their choice tags), the change is made as the reply opens (RoomTelephone::
// onMessageStart). Per player in the player's record (PlayerErrands' padding): lookColors (AC:WW+'s byte, so its saves
// keep their shoes and socks) and skinBase (AC:WW+ keeps the tone in the save's LetterOutbox by slot, not read here).
#ifdef ENHANCED_PORT
#include "types.h"
#include "port_options.h"
#include "gfx/G3dResAccess.h"
#include "gfx/Camera.h"
#include "player/PlayerActor.h"
#include "player/PlayerData.h"
#include "player/PlayerErrands.h"
#include "room/PhoneChoiceSet.h"
#include "talk/BmgReader.h"
#include "proto/main/unk_02094810.h"
#include "proto/main/unk_02097444.h"
#include "proto/main/unk_0205c66c.h"
#include "proto/main/unk_0205ef08.h"

extern "C" {
void MI_CpuCopy8(const void *src, void *dst, u32 n);  // SDK assembly
void MI_CpuFill8(void *dst, u8 v, u32 n);
u8 *NNS_G3dGetTex(u8 *p);
s32 PlayerActor_GetHairColor(PlayerActor *p);
BOOL PlayerActor_GetGender(PlayerActor *p);
PlayerData *PlayerActor_GetPlayerData(PlayerActor *p);
extern char sPlayerSkinPalName[];
void Camera_SetMode4(void);
s32 Camera_RestorePrevMode(void);
void Camera_SetMode20At(VecFx32 *v);
extern Camera *gCamera;
}

enum { MSG_LOOK = 0x43, MSG_SKIN = 0x44, MSG_LIGHTER = 0x45, MSG_DARKER = 0x46, MSG_SHOES = 0x47, MSG_SOCKS = 0x48,
       MSG_ANYTHING_ELSE = 0x1f, CHOICE_LOOK = 0x16 /* select2's first free entry */ };

// --- the texts: the game's encoding (ASCII, 0x0a a new line, 0x1a a tag: length, group, id (u16), its arguments)
#define PAUSE "\x1a\x07\x01\x00\x00\x05\x00"  // a short pause (group 1, id 0: 5)
struct PortMsg {
    const char *file;  // the end of the BMG's path
    u8 index, speaker, next;  // the message's attributes: its window (0x11 the phone's), the message after it (0xff none)
    u8 len;
    const char *text;
};
#define MSG(file, i, sp, next, s) {file, i, sp, next, sizeof s - 1, s}
static const PortMsg kMsgs[] = {
    MSG("/select/select2.bmg", CHOICE_LOOK, 0, 0xff, "Change my look."),
    MSG("/sequence1_.bmg", MSG_LOOK, 0x11, 0xff,
        "What would you like to\nchange?\x1a\x09\x02\x02\x00\x44\x47\x48\x1f\nSkin tone.\nShoes.\nSocks.\nThat's all."),
    MSG("/sequence1_.bmg", MSG_SKIN, 0x11, 0xff,
        "What kind of skin tone\nwould you like?\x1a\x08\x02\x01\x00\x45\x46\x43\nLighter.\nDarker.\nThis is fine."),
    MSG("/sequence1_.bmg", MSG_LIGHTER, 0x11, MSG_SKIN, "There we go!" PAUSE "\nHow does that look?"),
    MSG("/sequence1_.bmg", MSG_DARKER, 0x11, MSG_SKIN, "There we go!" PAUSE "\nHow does that look?"),
    MSG("/sequence1_.bmg", MSG_SHOES, 0x11, MSG_LOOK, "How about these shoes?"),
    MSG("/sequence1_.bmg", MSG_SOCKS, 0x11, MSG_LOOK, "How about these socks?"),
};

static BOOL ends_with(const char *s, const char *end) {
    u32 a = 0, b = 0;
    while (s[a]) a++;
    while (end[b]) b++;
    if (a < b) return FALSE;
    for (u32 i = 0; i < b; i++)
        if (s[a - b + i] != end[i]) return FALSE;
    return TRUE;
}

extern "C" int Port_BmgMessage(void *reader) {
    BmgReader *r = (BmgReader *)reader;
    if (!port_look()) return 0;
    for (const PortMsg &m : kMsgs) {
        if (m.index != r->msgIndex || !ends_with((const char *)r->filePath, m.file)) continue;
        u32 n = m.len + 1u;  // with its end
        if (n > r->getBufferSize()) n = r->getBufferSize();
        MI_CpuCopy8(m.text, r->getBuffer(), n);
        r->getBuffer()[n - 1] = 0;
        r->textOffset = 0;
        r->textSize = n;
        if (r->hasAttributes) {  // BmgInfEntryAttr: the text's offset, then 6 bytes (Bmg_GetMsgAttr)
            u8 *e = (u8 *)r->entry;
            MI_CpuFill8(e, 0, sizeof r->entry);
            e[4] = m.speaker;
            e[8] = m.next;
        }
        return 1;
    }
    return 0;
}

// --- the phone's list: the game's (RoomTelephone's sRoomTelephoneChoiceMsgs*), "Change my look." before "Downloads."
static const u8 kChoicesWaking[5] = {0x07, 0x08, CHOICE_LOOK, 0x11, 0x17};  // clock, sound, my look, downloads, nothing
static const u8 kChoices[4] = {0x08, CHOICE_LOOK, 0x11, 0x17};
static const u8 kNextWaking[5] = {0x0f, 0x1b, MSG_LOOK, 0x17, 0x20};
static const u8 kNext[4] = {0x1b, MSG_LOOK, 0x17, 0x20};
static PhoneChoiceSet sSetWaking = {kChoicesWaking, 5}, sSet = {kChoices, 4};

extern "C" void *Port_LookPhoneChoices(int waking) { return waking ? &sSetWaking : &sSet; }
extern "C" unsigned Port_LookPhoneNext(int waking, int t) {
    return t < 0 ? 0 : waking ? (t < 5 ? kNextWaking[t] : 0) : (t < 4 ? kNext[t] : 0);
}

// --- the look
enum { SHOES = 12, SOCKS = 11 };  // AC:WW+'s colours, 0 the model's own
#define RGB5(r, g, b) ((u16)(((r) >> 3) | (((g) >> 3) << 5) | (((b) >> 3) << 10)))
static const u16 kShoes[SHOES] = {0, RGB5(208, 24, 24), RGB5(40, 40, 48), RGB5(112, 64, 32), RGB5(200, 200, 200),
    RGB5(24, 152, 64), RGB5(240, 200, 32), RGB5(240, 112, 168), RGB5(128, 56, 176), RGB5(32, 40, 112),
    RGB5(240, 120, 24), RGB5(72, 80, 240)};  // red, black, brown, white, green, yellow, pink, purple, navy, orange, blue
static const u16 kSocks[SOCKS] = {0, RGB5(48, 48, 56), RGB5(144, 144, 152), RGB5(216, 40, 40), RGB5(40, 56, 136),
    RGB5(248, 144, 192), RGB5(248, 224, 64), RGB5(48, 176, 88), RGB5(128, 80, 40), RGB5(152, 88, 200),
    RGB5(120, 184, 248)};  // black, grey, red, navy, pink, yellow, green, brown, purple, sky blue

static u16 lighten(u16 c, int t) {  // c blended towards white by t / 16
    int r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
    return (u16)((r + ((31 - r) * t >> 4)) | (g + ((31 - g) * t >> 4)) << 5 | (b + ((31 - b) * t >> 4)) << 10);
}

// The body model's palette "b1_pl" (PBody/boy|grl.nsbmd, a copy per player: PlayerBodyModelPool) colours the shoes and
// the socks (AC:WW+'s map): the boy's shoes 7-11 (the colour to near white), socks 4; the girl's shoes 1 and 3 (lighter),
// socks 0 and 4 (the edge). The model's own colours are kept when it loads, for a change later.
enum { PAL_MAX = 32 };
static u16 sOwn[4][PAL_MAX];
static u8 sOwnCount[4];

static void color_body(PlayerActor *a, BOOL loaded) {
    u8 *slot = &a->bodyModelRef.slot;
    PlayerData *d = PlayerActor_GetPlayerData(a);
    if (*slot >= 4 || !d) return;
    G3dResAccess *tex = (G3dResAccess *)NNS_G3dGetTex((u8 *)PlayerBodyModelRef_GetBuffer(slot));
    s32 i = tex->findPlttIdx("b1_pl");
    if (i < 0) return;
    u16 *pal = (u16 *)tex->getPlttData(i);
    u32 n = tex->getPlttSize(i) / 2;
    if (n < 12) return;  // not the palette mapped
    if (n > PAL_MAX) n = PAL_MAX;
    if (loaded) {
        MI_CpuCopy8(pal, sOwn[*slot], n * 2);
        sOwnCount[*slot] = (u8)n;
    } else if (sOwnCount[*slot] == n) {
        MI_CpuCopy8(sOwn[*slot], pal, n * 2);
    }
    u32 v = d->getErrands()->lookColors, shoes = v & 0xf, socks = v >> 4;
    if (shoes >= SHOES) shoes = 0;
    if (socks >= SOCKS) socks = 0;
    if (PlayerActor_GetGender(a)) {
        if (shoes) pal[1] = kShoes[shoes], pal[3] = lighten(kShoes[shoes], 5);
        if (socks) pal[0] = kSocks[socks], pal[4] = lighten(kSocks[socks], 4);
    } else {
        static const u8 ramp[5] = {0, 3, 7, 10, 13};
        if (shoes)
            for (int k = 0; k < 5; k++) pal[7 + k] = lighten(kShoes[shoes], ramp[k]);
        if (socks) pal[4] = kSocks[socks];
    }
}

extern "C" void Port_LookBodyLoaded(void *actor) {
    if (port_look()) color_body((PlayerActor *)actor, TRUE);
}

extern "C" unsigned Port_LookTanFloor(void *player, unsigned tan) {
    u32 base = ((PlayerData *)player)->getErrands()->skinBase;
    return port_look() && base && tan < base - 1 ? base - 1 : tan;
}

// The player on the phone: the local one, on the wake-up screen (none local yet) the one in bed
static PlayerActor *phone_player(void) {
    PlayerActor *a = PlayerActor_Get(4);
    for (s32 i = 0; !a && i < 4; i++) a = PlayerActor_Get(i);
    return a;
}

// The camera close on the player while the look's messages are open: the clothes change's mode 4 (Unk_02007694's
// action 0x86), or, on the wake-up screen (the player in bed, no local player for mode 4 to follow), ov004's mode 20 at
// the player; "Anything else?" (0x1f) puts the phone's mode back.
static BOOL sZoomed;

static void zoom(unsigned msg) {
    BOOL want = msg >= MSG_LOOK && msg <= MSG_SOCKS;
    PlayerActor *a = phone_player();
    if (want && !sZoomed && a) {
        if (PlayerActor_Get(4)) Camera_SetMode4();
        else Camera_SetMode20At(&a->bodyPos);
        sZoomed = gCamera->mode == 4 || gCamera->mode == 0x14;
    } else if (!want && sZoomed) {
        sZoomed = FALSE;
        if (gCamera->mode == 4 || gCamera->mode == 0x14) Camera_RestorePrevMode();
    }
}

extern "C" void Port_LookPhoneMessage(unsigned msg) {
    if (!port_look()) return;
    zoom(msg);
    if (msg < MSG_LIGHTER || msg > MSG_SOCKS) return;
    PlayerActor *a = phone_player();
    PlayerData *d = a ? PlayerActor_GetPlayerData(a) : NULL;
    if (!d) return;
    PlayerErrands *e = d->getErrands();
    if (msg == MSG_LIGHTER || msg == MSG_DARKER) {
        s32 tone = (s32)d->getTan() + (msg == MSG_DARKER ? 1 : -1);
        tone = tone < 0 ? 0 : tone > 7 ? 7 : tone;
        d->setTan((u8)tone);
        e->skinBase = (u8)(tone + 1);
        // the head built again with the new skin (PlayerActor::onHatChange: its palette from calcTan), the arms and
        // legs' palette now
        a->requestHatChange(&a->pendingHat, a->pendingHairStyle, a->pendingHairColor, a->pendingHatBindFace);
        a->applySkinHairPalette(PlayerActor_GetHairColor(a), tone);
    } else {
        u32 v = e->lookColors, s = msg == MSG_SHOES ? (v & 0xf) + 1 : (v >> 4) + 1;
        if (s >= (msg == MSG_SHOES ? (u32)SHOES : (u32)SOCKS)) s = 0;
        e->lookColors = (u8)(msg == MSG_SHOES ? (v & 0xf0) | s : (v & 0x0f) | s << 4);
    }
    // the body's palettes again (the shoes, the socks, the skin) and its texture sent to VRAM again
    u8 *slot = &a->bodyModelRef.slot;
    u8 *body = NNS_G3dGetTex((u8 *)PlayerBodyModelRef_GetBuffer(slot));
    color_body(a, FALSE);
    a->bindPaletteByName(NNS_G3dGetTex(PlayerPaletteRef_GetSkin(&a->skinHairPalette.slot)), body, sPlayerSkinPalName,
                         sPlayerSkinPalName);
    PlayerBodyModelRef_CancelTexUpload(slot);
    PlayerBodyModelRef_PollTexUpload(slot);
}
#endif
