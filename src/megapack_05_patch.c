/* Megapack 0.2.1 HellForge 0.5 Patch (alazynoob.megapack-05-patch).
 *
 * Vanilla Plus Megapack 0.2.1 (CowboyBingus, 0BSD, prebuilt DLL, no published source) finds the local Helldiver's
 * 24-byte entity record at entity owner + 0xF32F18 + 24 * index, a constant compiled into 12 instructions. HellForge 0.5
 * moves those records (modloader.log "entity table: 4096 records a world ... behind the Game block") and rewrites the
 * game's own instructions to follow (docs/modding/hooks.md "Fields a mod moved"): the offset is now 8 times the signed
 * disp32 at game.dll+0xFD9DDE (EntityDescriptor's lea at 0xFD9DD7). The pack still uses 0xF32F18, so it reads stale
 * memory ("Unsupported avatar resource", "not an avatar entity").
 *
 * This mod rewrites the imm32/disp32 of those 12 instructions in the pack's loaded image to the live offset, once, at
 * HF_EVENT_GAME_LOADED. Why a code write: the pack has no setting, export or source to fix it through, and no SDK
 * surface reaches another mod's constants; a hook would need 12 stubs where 12 four-byte writes do. The write goes
 * through HfApi.write (makes the bytes writable, restores their protection, flushes the instruction cache).
 *
 * Order: HellForge moves the records before it sends HF_EVENT_GAME_LOADED (0.5 modloader.log: "entity table" line,
 * then "event 1 -> ..."), and sends the event in mod id order, so alazynoob.* runs before cowboybingus.* (logs: "event 1
 * -> alazynoob.shipmaster-link" ... "-> cowboybingus.vanilla-plus-megapack"). HellForge installs its game-thread hook
 * after event 1, so the pack's per-frame code (where the 12 sites run) is not running yet while this writes. Only the
 * 4-byte immediate of each site is rewritten (hooks.md asks for whole instructions): safe here because each whole
 * instruction is verified first and no thread runs that code during the write.
 *
 * Every check passes before the first byte is written; any failure writes nothing and logs one line. Each machine
 * patches its own copy of the pack from its own game's instruction, so nothing is shared in co-op.
 *
 * Offsets below come from the 0.2.1 DLL (SHA-256 420D881F...92024E1B, preferred base 0x180000000, no relocations in
 * .text, so the loaded .text equals the file's byte for byte). */
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hellforge_mod.h"

/* ---- the pack ----------------------------------------------------------------------------------------------------- */
#define PACK_ID "cowboybingus.vanilla-plus-megapack"
#define PACK_DLL "vanilla_plus_megapack.dll"
#define PACK_IMAGE_SIZE 0xF4F000u            /* OptionalHeader.SizeOfImage */
#define PACK_PE_HEADER 0x78u                 /* e_lfanew */
#define PACK_STAMP 0x658BA5E4u               /* COFF TimeDateStamp (/Brepro: a hash of the build) */
#define PACK_TEXT_HEADER 0x180u              /* section 0 header */
#define PACK_TEXT_RVA 0x1000u
#define PACK_TEXT_SIZE 0xD7AB6u              /* .text VirtualSize */
#define PACK_TEXT_FNV 0xB228492669F6D76FULL  /* FNV-1a 64 of the 0.2.1 file's .text (all 0xD7AB6 bytes) */
#define VANILLA_OFFSET 0x00F32F18            /* the game's own record offset, as the pack has it */

typedef struct Site
{
    uint32_t rva;      /* the instruction's start in the pack */
    uint32_t length;   /* its length; its last 4 bytes are the imm32/disp32 */
    uint8_t bytes[8];  /* the instruction as shipped */
} Site;

#define SITE_COUNT 12u
static const Site kSites[SITE_COUNT] = {
    {0x020D7Au, 8u, {0x4D, 0x8D, 0xAC, 0xC5, 0x18, 0x2F, 0xF3, 0x00}}, /* lea r13,[r13+rax*8+0xF32F18] */
    {0x028423u, 7u, {0x48, 0x81, 0xC2, 0x18, 0x2F, 0xF3, 0x00}},       /* add rdx,0xF32F18 */
    {0x02A41Eu, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x03BC46u, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x03C376u, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x0548CFu, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x08D46Eu, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x08D763u, 7u, {0x48, 0x81, 0xC3, 0x18, 0x2F, 0xF3, 0x00}},       /* add rbx,0xF32F18 */
    {0x0AB9DDu, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x0B4F9Cu, 7u, {0x49, 0x81, 0xC7, 0x18, 0x2F, 0xF3, 0x00}},       /* add r15,0xF32F18 */
    {0x0B9D96u, 7u, {0x48, 0x81, 0xC1, 0x18, 0x2F, 0xF3, 0x00}},       /* add rcx,0xF32F18 */
    {0x0C5AEFu, 8u, {0x48, 0x8D, 0x0C, 0xCD, 0x18, 0x2F, 0xF3, 0x00}}, /* lea rcx,[rcx*8+0xF32F18] */
};

/* ---- the game's instruction that addresses the records (EntityDescriptor, game.dll 0xFD9D40) ---------------------- */
/* lea rax,[rax+rax*2]; lea rax,[rax+disp32]; lea rax,[r10+rax*8]. Same check as the reviewed source fix
 * (vpm_entity_records): the pre-hook bytes by code_matches, and the live bytes, since HellForge's rewrite lands there. */
#define RECORDS_SITE 0xFD9DD7u
#define RECORDS_LENGTH 15u
static const char kRecordsPattern[] = "48 8D 04 40 48 8D 80 ?? ?? ?? ?? 49 8D 04 C2";
static const uint8_t kRecordsBefore[7] = {0x48, 0x8D, 0x04, 0x40, 0x48, 0x8D, 0x80};
static const uint8_t kRecordsAfter[4] = {0x49, 0x8D, 0x04, 0xC2};

/* ---- state: written once by the GAME_LOADED callback, read at mission start (another thread) ---------------------- */
#define STATE_NONE 0
#define STATE_PATCHED 1
static atomic_int g_state = STATE_NONE;
static atomic_uintptr_t g_packBase;
static atomic_int g_offset;          /* the offset written into the 12 sites */
static atomic_int g_warnedReload;    /* each warning once a session */
static atomic_int g_warnedOffset;
static atomic_int g_warnedSites;
static atomic_int g_pack021;         /* set by Patch once the loaded pack is 0.2.1 (check 2); read on the game thread */

static uint8_t g_chunk[0x10000];     /* .text hashing buffer; used only by the GAME_LOADED callback, once */

/* Reads the game's records instruction live and returns 1 with its offset (8 * disp32) when the bytes are the
 * reviewed ones; 0 otherwise. *why says which part failed. */
static int ReadGameOffset(const HfApi* hf, int64_t* offset, const char** why)
{
    size_t gameSize = 0;
    uintptr_t game = hf->module_base("game.dll", &gameSize);
    if (game == 0 || gameSize < (size_t)RECORDS_SITE + RECORDS_LENGTH) { *why = "game.dll not found or too small"; return 0; }
    if (!hf->code_matches(game + RECORDS_SITE, kRecordsPattern)) { *why = "game.dll+0xFD9DD7 is not the reviewed instruction (pre-hook bytes)"; return 0; }
    uint8_t live[RECORDS_LENGTH];
    if (hf->read(game + RECORDS_SITE, live, sizeof live) != 0) { *why = "game.dll+0xFD9DD7 cannot be read"; return 0; }
    if (memcmp(live, kRecordsBefore, sizeof kRecordsBefore) != 0 || memcmp(live + 11, kRecordsAfter, sizeof kRecordsAfter) != 0)
    {
        *why = "game.dll+0xFD9DD7 is not the reviewed instruction (live bytes)";
        return 0;
    }
    int32_t displacement;
    memcpy(&displacement, live + 7, sizeof displacement);
    *offset = (int64_t)displacement * 8;
    return 1;
}

/* An offset the 12 sites can hold: their imm32/disp32 are sign-extended to 64 bits, so any nonzero, 8-aligned value
 * inside int32 range addresses the same place the game does. */
static int OffsetFits(int64_t offset)
{
    return offset != 0 && (offset & 7) == 0 && offset >= INT32_MIN && offset <= INT32_MAX;
}

/* Formats a value as [-]0x<hex> into out (24 bytes: sign, "0x", 16 digits, NUL), without relying on %ll in the log. */
static const char* Hex(char out[24], int64_t value)
{
    uint64_t magnitude = value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
    char digits[16];
    int n = 0;
    do { digits[n++] = "0123456789ABCDEF"[magnitude & 0xF]; magnitude >>= 4; } while (magnitude != 0 && n < 16);
    int k = 0;
    if (value < 0) out[k++] = '-';
    out[k++] = '0';
    out[k++] = 'x';
    while (n > 0) out[k++] = digits[--n];
    out[k] = '\0';
    return out;
}

static void LogOffset(HfMod* mod, const char* text, int64_t offset)
{
    char hex[24];
    HF_API(mod)->log(mod, "%s%s", text, Hex(hex, offset));
}

static int PackInSession(const HfApi* hf, HfMod* mod)
{
    if (hf->size < offsetof(HfApi, mods) + sizeof(void*)) return 0;
    for (uint32_t i = 0; i < 1024u; i++)
    {
        HfModInfo info;
        memset(&info, 0, sizeof info);
        info.size = (uint32_t)sizeof info;
        if (hf->mods(mod, i, &info) != 1) return 0;
        if (info.id != NULL && strcmp(info.id, PACK_ID) == 0) return info.kind == HF_MOD_CODE && info.loaded == 1;
    }
    return 0;
}

static uint32_t U32At(const uint8_t* p) { uint32_t v; memcpy(&v, p, sizeof v); return v; }

/* The loaded image is the 0.2.1 build: PE header values, then FNV-1a 64 over the whole loaded .text. */
static int IsBuild021(const HfApi* hf, uintptr_t base, const char** why)
{
    uint8_t header[0x200];
    if (hf->read(base, header, sizeof header) != 0) { *why = "its PE header cannot be read"; return 0; }
    if (header[0] != 'M' || header[1] != 'Z' || U32At(header + 0x3C) != PACK_PE_HEADER) { *why = "its PE header is not 0.2.1's"; return 0; }
    const uint8_t* pe = header + PACK_PE_HEADER;
    if (memcmp(pe, "PE\0\0", 4) != 0 || pe[4] != 0x64 || pe[5] != 0x86) { *why = "its PE header is not 0.2.1's"; return 0; }
    if (U32At(pe + 8) != PACK_STAMP) { *why = "its build stamp is not 0.2.1's"; return 0; }
    if (U32At(pe + 24 + 56) != PACK_IMAGE_SIZE) { *why = "its header image size is not 0.2.1's"; return 0; }
    const uint8_t* text = header + PACK_TEXT_HEADER;
    if (memcmp(text, ".text\0\0\0", 8) != 0 || U32At(text + 8) != PACK_TEXT_SIZE || U32At(text + 12) != PACK_TEXT_RVA)
    {
        *why = "its .text section is not 0.2.1's";
        return 0;
    }
    uint64_t hash = 0xCBF29CE484222325ULL;
    for (uint32_t done = 0; done < PACK_TEXT_SIZE;)
    {
        uint32_t n = PACK_TEXT_SIZE - done;
        if (n > (uint32_t)sizeof g_chunk) n = (uint32_t)sizeof g_chunk;
        if (hf->read(base + PACK_TEXT_RVA + done, g_chunk, n) != 0) { *why = "its code cannot be read"; return 0; }
        for (uint32_t i = 0; i < n; i++) hash = (hash ^ g_chunk[i]) * 0x100000001B3ULL;
        done += n;
    }
    if (hash != PACK_TEXT_FNV) { *why = "its code is not 0.2.1's as shipped (another build, or already changed)"; return 0; }
    return 1;
}

/* Writes value into the imm32/disp32 of every site in [0, count). Returns how many writes succeeded in a row. */
static uint32_t WriteFields(const HfApi* hf, uintptr_t base, uint32_t count, int32_t value)
{
    for (uint32_t i = 0; i < count; i++)
        if (hf->write(base + kSites[i].rva + kSites[i].length - 4u, &value, sizeof value) != 0) return i;
    return count;
}

/* How many sites in [0, SITE_COUNT) read back value. */
static uint32_t CountFields(const HfApi* hf, uintptr_t base, int32_t value)
{
    uint32_t matching = 0;
    for (uint32_t i = 0; i < SITE_COUNT; i++)
    {
        int32_t now;
        if (hf->read(base + kSites[i].rva + kSites[i].length - 4u, &now, sizeof now) == 0 && now == value) matching++;
    }
    return matching;
}

/* Puts the shipped constant back at every site; returns how many read back as shipped. */
static uint32_t Restore(const HfApi* hf, uintptr_t base)
{
    for (uint32_t i = 0; i < SITE_COUNT; i++)
    {
        int32_t vanilla = VANILLA_OFFSET;
        (void)hf->write(base + kSites[i].rva + kSites[i].length - 4u, &vanilla, sizeof vanilla);
    }
    return CountFields(hf, base, VANILLA_OFFSET);
}

static void Patch(HfMod* mod, HfEvent event, void* user)
{
    (void)event;
    (void)user;
    const HfApi* hf = HF_API(mod);
    const char* why = NULL;

    /* 1. The pack's module, at 0.2.1's image size. */
    size_t packSize = 0;
    uintptr_t base = hf->module_base(PACK_DLL, &packSize);
    if (base == 0 || !PackInSession(hf, mod))
    {
        hf->log(mod, "not patched: Vanilla Plus Megapack is not loaded in this session (check 1: module); nothing written");
        return;
    }
    if (packSize != PACK_IMAGE_SIZE)
    {
        char hex[24];
        hf->log(mod, "not patched: the Megapack's image size is %s, 0.2.1's is 0x%X (check 1: image size); nothing written",
            Hex(hex, (int64_t)packSize), PACK_IMAGE_SIZE);
        return;
    }
    /* 2. The 0.2.1 build. */
    if (!IsBuild021(hf, base, &why))
    {
        hf->log(mod, "not patched: the loaded Megapack is not 0.2.1: %s (check 2: build); nothing written", why);
        return;
    }
    atomic_store(&g_pack021, 1); /* the sticky-handle part's gate (it does not touch the pack's image) */
    /* 3. The game's records instruction. */
    int64_t offset = 0;
    if (!ReadGameOffset(hf, &offset, &why))
    {
        hf->log(mod, "not patched: %s (check 3: game instruction); nothing written", why);
        return;
    }
    /* 4. A usable offset. */
    if (!OffsetFits(offset))
    {
        LogOffset(mod, "not patched: the game's record offset is not usable (zero, unaligned or beyond 32 bits) (check 4: offset); nothing written; offset ", offset);
        return;
    }
    /* 5. Every site exactly as shipped. */
    for (uint32_t i = 0; i < SITE_COUNT; i++)
    {
        uint8_t live[8];
        if (hf->read(base + kSites[i].rva, live, kSites[i].length) != 0 || memcmp(live, kSites[i].bytes, kSites[i].length) != 0)
        {
            hf->log(mod, "not patched: the Megapack's instruction at +0x%X is not the shipped one (check 5: site %u of %u); nothing written",
                kSites[i].rva, i + 1u, SITE_COUNT);
            return;
        }
    }
    if (offset == VANILLA_OFFSET)
    {
        hf->log(mod, "not patched: the entity records are where the game keeps them (0xF32F18), so the Megapack needs no change; nothing written");
        return;
    }

    /* Write all 12; on a refused write or a wrong read-back, put every site back. */
    int32_t value = (int32_t)offset;
    uint32_t written = WriteFields(hf, base, SITE_COUNT, value);
    uint32_t confirmed = written == SITE_COUNT ? CountFields(hf, base, value) : 0u;
    if (written != SITE_COUNT || confirmed != SITE_COUNT)
    {
        uint32_t restored = Restore(hf, base);
        hf->log(mod, "WARNING: patch failed (%u of %u writes accepted, %u of %u read back); put back the shipped constant: %u of %u sites restored%s",
            written, SITE_COUNT, confirmed, SITE_COUNT, restored, SITE_COUNT,
            restored == SITE_COUNT ? "" : " -- THE MEGAPACK IS HALF-PATCHED: quit the game and do not play this session");
        return;
    }
    atomic_store(&g_packBase, base);
    atomic_store(&g_offset, value);
    atomic_store(&g_state, STATE_PATCHED);
    LogOffset(mod, "patched 12 sites (all 12 read back), offset ", offset);
}

/* At each mission start: the pack still the image we patched, the game's offset unchanged, our 12 values in place.
 * Reads only; never patches again. Each warning once a session. */
static void CheckAtMission(HfMod* mod, const HfStateEvent* event, void* user)
{
    (void)event;
    (void)user;
    if (atomic_load(&g_state) != STATE_PATCHED) return;
    const HfApi* hf = HF_API(mod);
    uintptr_t base = atomic_load(&g_packBase);
    int32_t value = atomic_load(&g_offset);

    size_t packSize = 0;
    if (hf->module_base(PACK_DLL, &packSize) != base || packSize != PACK_IMAGE_SIZE)
    {
        if (atomic_exchange(&g_warnedReload, 1) == 0)
            hf->log(mod, "WARNING: the Megapack was taken out or loaded again since the game started; it runs unpatched until you restart the game (not patched again)");
        return;
    }
    const char* why = NULL;
    int64_t offset = 0;
    if (!ReadGameOffset(hf, &offset, &why) || offset != value)
    {
        if (atomic_exchange(&g_warnedOffset, 1) == 0)
        {
            if (why != NULL) hf->log(mod, "WARNING: the game's record offset can no longer be read (%s); the Megapack's 12 sites keep the patched value, not patched again", why);
            else LogOffset(mod, "WARNING: THE GAME'S ENTITY RECORD OFFSET CHANGED since the patch; the Megapack's 12 sites are now wrong and are NOT patched again; restart the game. New offset ", offset);
        }
        return;
    }
    uint32_t matching = CountFields(hf, base, value);
    if (matching != SITE_COUNT && atomic_exchange(&g_warnedSites, 1) == 0)
        hf->log(mod, "WARNING: only %u of %u patched Megapack sites still hold the patch (something else changed them); not patched again", matching, SITE_COUNT);
}

/* ---- sticky grenade handles (0.1.0.2) --------------------------------------------------------------------------------
 * The pack's "Sticky Grenade Handles" change does not reach the G-123 Thermite or the sticky stun grenade on this game
 * version: their handle shape resolves to material 0 and bounces. Writing material index 26 (0x1A, the head's) into the
 * low byte of the handle instance's tag (+0x58) and the handle capsule's tag (+0x28) makes it stick (LIVE 2026-11-28,
 * .claude/digs/megapack-sticky-live-2026-11-28.md "Path for the mod"; guards ported from LLM scripts/stk_h2.lua).
 * Why a direct write: the bytes live in the grenade's loaded physics resource (RW data, not code); no SDK field or
 * definition reaches a physics shape's material. The resource is reloaded fresh whenever its package loads, so the write
 * is re-applied (idempotently) at mission start, local player spawn and each Thermite / stun spawn. No polling.
 * All of this runs in HF_ON_* listeners, so on the game thread only; no lock of ours is held anywhere. Per player: each
 * machine changes its own loaded copy, nothing is shared. */
#define PHYS_TYPE 0x5F7203C8F280DAB8ULL   /* resource type "physics" */
#define VT_COMPOUND 0x14B0310u            /* exe-relative vtables, build 25480438 */
#define VT_CAPSULE 0x14B26B0u
#define VT_SPHERE 0x14B28C0u
#define TAG_HANDLE 0x9A056E1Cu            /* the resource's shape record material tags */
#define TAG_HEAD 0xC4692706u
#define MATERIAL_STICKY 0x1Au
#define BLOB_MAX 0x2000u

typedef struct Grenade
{
    const char* label;
    uint64_t name;      /* physics resource name (= entity id) */
    uint32_t size;      /* resource size at data+0x10 */
    uint32_t handle;    /* instance index of the handle (0 or 1) */
    uint32_t headVt;    /* head shape vtable, exe-relative */
    float headMin, headMax, handleMin, handleMax; /* radius windows */
} Grenade;

#define GRENADE_COUNT 2u
static const Grenade kGrenades[GRENADE_COUNT] = {
    {"Thermite", 0xC5C05FCB5747C799ULL, 0x1B9Cu, 1u, VT_CAPSULE, 0.048f, 0.050f, 0.0210f, 0.0218f},
    {"sticky stun", 0x3FA94F58F596BC0BULL, 0x1BACu, 0u, VT_SPHERE, 0.0950f, 0.0970f, 0.0195f, 0.0205f},
};

/* Game thread only (every caller is an HF_ON_* listener): plain statics. */
static uint32_t g_stickyWarned[GRENADE_COUNT];  /* bit per guard: logged once a session */
static int g_stickyLogged[GRENADE_COUNT];       /* apply line logged this mission */
static uint8_t g_blob[BLOB_MAX];

static uint64_t U64At(const uint8_t* p) { uint64_t v; memcpy(&v, p, sizeof v); return v; }
static float F32At(const uint8_t* p) { float v; memcpy(&v, p, sizeof v); return v; }

/* Logs "guard" once a session for this grenade; returns 0 (nothing written). */
static int StickyRefuse(HfMod* mod, uint32_t index, uint32_t bit, const char* guard)
{
    if ((g_stickyWarned[index] & (1u << bit)) == 0)
    {
        g_stickyWarned[index] |= 1u << bit;
        HF_API(mod)->log(mod, "sticky handle: %s not changed: guard '%s' failed; nothing written (said once this session)",
            kGrenades[index].label, guard);
    }
    return 0;
}

/* An absolute pointer read from the blob, as an offset inside [0, size - span], or UINT32_MAX. */
static uint32_t InBlob(uintptr_t data, uint32_t size, uint64_t pointer, uint32_t span)
{
    if (pointer < data || span > size || pointer - data > (uint64_t)(size - span)) return UINT32_MAX;
    return (uint32_t)(pointer - data);
}

static int StickyApplyOne(HfMod* mod, uint32_t index)
{
    const HfApi* hf = HF_API(mod);
    const Grenade* g = &kGrenades[index];

    HfFn_ResourceManagerGet get = hf_fn_ResourceManagerGet(mod);
    if (get == NULL) return StickyRefuse(mod, index, 0, "ResourceManagerGet not mapped for this game build");
    size_t exeSize = 0;
    uintptr_t exe = hf->module_base("helldivers2.exe", &exeSize);
    if (exe == 0 || exeSize < (size_t)VT_SPHERE + 8u) return StickyRefuse(mod, index, 1, "helldivers2.exe base");
    HfEngineCore* ec = hf_global_EngineCore(mod);
    void* manager = NULL;
    if (ec == NULL || hf->read((uintptr_t)ec + offsetof(HfEngineCore, overrides), &manager, sizeof manager) != 0 || manager == NULL)
        return StickyRefuse(mod, index, 2, "EngineCore +0x3F8 manager");

    uint64_t type = PHYS_TYPE, name = g->name;
    uintptr_t data = (uintptr_t)get(manager, &type, &name, NULL);
    if (data == 0) return 0; /* not resident (grenade not in a loadout): normal, try at the next trigger */

    /* Header, then the whole resource (its size pinned first). */
    if (g->size > BLOB_MAX || hf->read(data, g_blob, 0x14u) != 0) return StickyRefuse(mod, index, 3, "resource header read");
    if (U64At(g_blob) != PHYS_TYPE || U64At(g_blob + 8) != g->name) return StickyRefuse(mod, index, 4, "header type/name");
    if (U32At(g_blob + 0x10) != g->size) return StickyRefuse(mod, index, 5, "resource size");
    if (hf->read(data, g_blob, g->size) != 0) return StickyRefuse(mod, index, 3, "resource header read");
    const uint32_t size = g->size;

    /* Compound, in place at data+0x2B0. */
    const uint32_t cmp = 0x2B0u;
    if (U64At(g_blob + 0x230) != (uint64_t)data + cmp) return StickyRefuse(mod, index, 6, "compound pointer");
    if (U64At(g_blob + cmp) != (uint64_t)exe + VT_COMPOUND) return StickyRefuse(mod, index, 7, "compound vtable");
    if (U32At(g_blob + cmp + 0x2C) != (uint32_t)(g->name >> 32)) return StickyRefuse(mod, index, 8, "compound id");
    uint32_t inst = InBlob(data, size, U64At(g_blob + cmp + 0x40), 0xE0u);
    if (U32At(g_blob + cmp + 0x48) != 2u || inst == UINT32_MAX) return StickyRefuse(mod, index, 9, "instances");
    const uint32_t handleInst = inst + 0x70u * g->handle;
    const uint32_t headInst = inst + 0x70u * (1u - g->handle);
    uint32_t headShape = InBlob(data, size, U64At(g_blob + headInst + 0x50), 0x30u);
    uint32_t handleShape = InBlob(data, size, U64At(g_blob + handleInst + 0x50), 0x30u);
    if (headShape == UINT32_MAX || handleShape == UINT32_MAX) return StickyRefuse(mod, index, 10, "child pointers outside the resource");

    /* Shape records' material tags, in instance order: the handle is the 0x9A056E1C one. */
    uint32_t tag0 = U32At(g_blob + 0xC4), tag1 = U32At(g_blob + 0x154);
    uint32_t wantHandle = g->handle == 0 ? tag0 : tag1, wantHead = g->handle == 0 ? tag1 : tag0;
    if (wantHandle != TAG_HANDLE || wantHead != TAG_HEAD) return StickyRefuse(mod, index, 11, "resource shape tags");
    if (U64At(g_blob + headShape) != (uint64_t)exe + g->headVt || U64At(g_blob + handleShape) != (uint64_t)exe + VT_CAPSULE)
        return StickyRefuse(mod, index, 12, "child vtables");
    float rHead = F32At(g_blob + headShape + 0x20), rHandle = F32At(g_blob + handleShape + 0x20);
    if (!(rHead > g->headMin && rHead < g->headMax) || !(rHandle > g->handleMin && rHandle < g->handleMax))
        return StickyRefuse(mod, index, 13, "radii");
    if (U32At(g_blob + headInst + 0x58) != 0xFFFF2F1Au || U32At(g_blob + headShape + 0x28) != 0x00002F1Au)
        return StickyRefuse(mod, index, 14, "head tags");
    uint32_t a = U32At(g_blob + handleInst + 0x58), b = U32At(g_blob + handleShape + 0x28);
    if ((a & 0xFFFFFF00u) != 0xFFFF2F00u || (b & 0xFFFFFF00u) != 0x00002F00u || (a & 0xFFu) != (b & 0xFFu))
        return StickyRefuse(mod, index, 15, "handle tag shape");
    uint8_t now = (uint8_t)(a & 0xFFu);
    if (now == MATERIAL_STICKY) return 1; /* already */
    if (now != 0x00u && now != 0x42u) return StickyRefuse(mod, index, 16, "handle material not vanilla (0 or 66)");

    /* Write both low bytes; on a refused second write, put the first back. */
    const uintptr_t at1 = data + handleInst + 0x58u, at2 = data + handleShape + 0x28u;
    const uint8_t sticky = MATERIAL_STICKY;
    if (hf->write(at1, &sticky, 1) != 0) return StickyRefuse(mod, index, 17, "write refused");
    if (hf->write(at2, &sticky, 1) != 0)
    {
        (void)hf->write(at1, &now, 1);
        return StickyRefuse(mod, index, 17, "write refused");
    }
    uint8_t back1 = 0, back2 = 0;
    if (hf->read(at1, &back1, 1) != 0 || hf->read(at2, &back2, 1) != 0 || back1 != sticky || back2 != sticky)
        return StickyRefuse(mod, index, 18, "read-back");
    if (!g_stickyLogged[index])
    {
        g_stickyLogged[index] = 1;
        hf->log(mod, "sticky handle: %s handle -> material 26 (2 bytes, was %u)", g->label, (unsigned)now);
    }
    return 1;
}

static void StickyApplyAll(HfMod* mod)
{
    if (atomic_load(&g_pack021) != 1) return;
    for (uint32_t i = 0; i < GRENADE_COUNT; i++) (void)StickyApplyOne(mod, i);
}

static void StickyOnMission(HfMod* mod, const HfStateEvent* event, void* user)
{
    (void)event;
    (void)user;
    for (uint32_t i = 0; i < GRENADE_COUNT; i++) g_stickyLogged[i] = 0;
    StickyApplyAll(mod);
}

static void StickyOnPlayer(HfMod* mod, const HfPlayerEvent* event, void* user)
{
    (void)user;
    if (event->local == 1) StickyApplyAll(mod);
}

static void StickyOnSpawn(HfMod* mod, const HfSpawnEvent* event, void* user)
{
    (void)user;
    if (atomic_load(&g_pack021) != 1) return;
    for (uint32_t i = 0; i < GRENADE_COUNT; i++)
        if (event->resource == kGrenades[i].name) (void)StickyApplyOne(mod, i);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 20) return 1; /* the manifest asks for "sdk": 20 (HellForge 0.5) */
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->size < offsetof(HfApi, mods) + sizeof(void*))
    {
        hf->log(mod, "this HellForge lacks code_matches or mods; nothing done");
        return 1;
    }
    if (hf->on(mod, HF_EVENT_GAME_LOADED, Patch, NULL) != 0)
    {
        hf->log(mod, "could not listen for the game loading; nothing done");
        return 1;
    }
    if (hf_on_mission_start(mod, CheckAtMission, NULL, 0) != 0)
        hf->log(mod, "could not listen for mission start; the per-mission offset check is off (the patch itself is unaffected)");
    if (hf_on_mission_start(mod, StickyOnMission, NULL, 0) != 0 || hf_on_player_spawn(mod, StickyOnPlayer, NULL, 0) != 0
        || hf_on_spawn(mod, StickyOnSpawn, NULL, 0) != 0)
        hf->log(mod, "sticky handle: could not listen for every trigger; the handle fix may miss some loads");
    return 0;
}
