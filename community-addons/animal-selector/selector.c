/* Local animal selector for SSSV Recompiled 0.2.0, USA 1.0. */
#include <ultra64.h>
#include "common.h"
#include "pp.h"
#include "modding.h"
#include "recomputils.h"

/* This variable was renamed between the port's symbol snapshot and the
 * decomp headers. Its address and layout are identical. */
extern LevelConfig gLevelConfig;
#define D_803F2D50 gLevelConfig

_Static_assert(sizeof(Animal) == 0x3D4, "Animal ABI mismatch");
_Static_assert(sizeof(struct035) == 0xEC, "Species ABI mismatch");
_Static_assert(__builtin_offsetof(struct050, animals) == 0x3EB0, "Animal slots ABI mismatch");
_Static_assert(__builtin_offsetof(Animal, movementMode) == 0x366, "Movement ABI mismatch");

typedef struct { s16 id; const char *name; } Choice;
static const Choice choices[] = {
    {ARMED_DESERT_FOX, "Armed Desert Fox"}, {BEAR, "Bear"},
    {BOXING_KANGAROO, "Boxing Kangaroo"}, {CAMEL, "Camel"},
    {CANNON_CAMEL, "Cannon Camel"}, {CHAMELEON, "Chameleon"},
    {COOL_COD, "Cool Cod"}, {CRAZY_BEAR, "Crazy Bear"},
    {CRAZY_HUSKY, "Crazy Husky"},
    {DESERT_FOX, "Desert Fox"}, {DESERT_FOX_ATTACKING, "Desert Fox (attack)"},
    {DOG, "Dog"}, {ELEPHANT, "Elephant"}, {EVO_SHELLSUIT, "Evo Shellsuit"},
    {FIRE_FOX, "Fire Fox"}, {FLYING_DOG, "Flying Dog"}, {FOX, "Fox"},
    {FROG, "Frog"}, {GORILLA, "Gorilla"}, {HARD_MOUSE, "Hard Mouse"},
    {HELI_MOUSE, "Heli Mouse"}, {HELI_RABBIT, "Heli Rabbit"}, {HIPPO, "Hippo"},
    {HUSKY, "Husky"}, {HYENA, "Hyena"}, {HYENA_BIKER, "Hyena Biker"},
    {KING_PENGUIN, "King Penguin"}, {KING_RAT, "King Rat"}, {LION, "Lion"},
    {MOUSE, "Mouse"}, {MOUSE2, "Mouse (attack)"}, {MYSTERY_BEAR, "Mystery Bear"},
    {PARROT, "Parrot"}, {PARROT_ATTACKING, "Parrot (attack)"},
    {PENGUIN, "Penguin"}, {PIRANHA, "Piranha"}, {POGO_KANGAROO, "Pogo Kangaroo"},
    {POLAR_BEAR, "Polar Bear"}, {POLAR_BEAR_DEFENDING, "Polar Bear (defend)"},
    {POLAR_TANK, "Polar Tank"}, {RABBIT, "Rabbit"}, {RACING_DOG, "Racing Dog"},
    {RACING_FOX, "Racing Fox"}, {RACING_HIPPO, "Racing Hippo"},
    {RACING_MOUSE, "Racing Mouse"}, {RACING_TORTOISE, "Racing Tortoise"},
    {RACING_TORTOISE_DEFENDING, "Racing Tortoise (defend)"},
    {RAM, "Ram"}, {RAT, "Rat"}, {SCORPION, "Scorpion"},
    {SEAGULL, "Seagull"}, {SEAGULL2, "Seagull (dive)"}, {SHEEP, "Sheep"},
    {SKI_HUSKY, "Ski Husky"}, {SNEAKY_CHAMELEON, "Sneaky Chameleon"},
    {SPRINGY_RAM, "Springy Ram"}, {SPRINGY_THINGY, "Springy Thingy"},
    {TORTOISE_TANK, "Tortoise Tank"},
    {TORTOISE_TANK_DEFENDING, "Tortoise Tank (defend)"},
    {VULTURE, "Vulture"}, {VULTURE2, "Vulture (dive)"}, {WALRUS, "Walrus"},
};
#define CHOICE_COUNT ((s16)(sizeof(choices) / sizeof(choices[0])))
#define PAGE_ROWS 8

static s16 selection;
static s16 pending = -1;
static u8 selector_open;
static u8 pad_hidden;
static u16 previous_buttons;
static s16 previous_direction;
static s16 repeat_timer;
static OSContPad saved_pad;
static const char *notice;

/* Keep every animal graphics bank resident. The unmodified game only holds
 * one bank in _gfxanimSegmentStart and reuses it for the pause menu. */
static u8 *banks[5];
static u8 *ice_billboard_bank;
static u8 bank_ready;
static const u32 bank_starts[5] = {0xC7A30, 0xDD5C0, 0xE75B0, 0xF1060, 0xFFD50};
static const u32 bank_ends[5] = {0xDD5C0, 0xE75B0, 0xF1060, 0xFFD50, 0x116BD0};
static void prepare_object_graphics(void);

static int ensure_banks(void) {
    s16 i;
    if (bank_ready) return 1;
    for (i = 0; i < 5; i++) {
        if (!banks[i]) banks[i] = recomp_alloc(bank_ends[i] - bank_starts[i]);
        if (!banks[i]) return 0;
        dma_read((u8*)bank_starts[i], banks[i], bank_ends[i] - bank_starts[i]);
    }
    if (!ice_billboard_bank) {
        u8 *compressed = recomp_alloc(0x19C0);
        ice_billboard_bank = recomp_alloc(0x5000);
        if (!compressed || !ice_billboard_bank) return 0;
        dma_read((u8*)0x4F95B0, compressed, 0x19C0);
        UnpackRNC((RNC_fileptr)compressed, ice_billboard_bank);
        recomp_free(compressed);
    }
    bank_ready = 1;
    prepare_object_graphics();
    return 1;
}

static void set_context(s16 slot) {
    D_803D5520 = &gAnimalState.animals[slot];
    D_803D5524 = D_803D5520->unk0;
    D_803D5528 = D_803D5520->animal;
    D_803D552C = D_803D5528;
    D_803D5530 = (Entity*)D_803D5528;
    D_803D5538 = 1;
    D_803D553C = slot;
    D_803D553A = 0;
}

static int valid_player(void) {
    return gCurrentAnimalIndex >= 0 && gCurrentAnimalIndex < gNumAnimalsInLevel &&
        gCurrentAnimalIndex < 50 && gAnimalState.animals[gCurrentAnimalIndex].animal;
}

#include "spawn_body.inc"

static int switch_animal(s16 id) {
    Animal *player;
    s16 i;
    if (!valid_player() || id < 0 || id >= 68 || !ensure_banks()) return 0;
    set_context(gCurrentAnimalIndex);
    player = D_803D552C;

    /* Slot zero belongs to Evo. Spawn a body rather than overwriting Evo's
     * reserved slot; this keeps normal Z transfers and later deaths usable. */
    if (gCurrentAnimalIndex == 0) {
        Animal2 *body;
        for (i = 1; i < gNumAnimalsInLevel; i++) {
            if (gAnimalState.animals[i].animal &&
                gAnimalState.animals[i].animal->movementMode == MOVEMENT_MODE_DELETED) break;
        }
        if (i == gNumAnimalsInLevel && gNumAnimalsInLevel >= 50) return 0;
        body = selector_spawn_body(player->position.xPos.h, player->position.zPos.h,
            player->position.yPos.h, player->heading, player->Info.health, id, 1);
        gCurrentAnimalIndex = body - gAnimalState.animals;
        body->animal->energy[0] = player->energy[0];
        body->animal->energy[1] = player->energy[1];
        body->animal->unk163 = player->unk163;
        body->animal->unk18C = player->unk18C;
        gAnimalState.animals[0].unk0 = &gAnimalState.unk0[EVO_TRANSFER];
        player->unk16C = &gAnimalState.unk0[EVO_TRANSFER];
        player->unk4A = 0;
        set_context(gCurrentAnimalIndex);
        player = D_803D552C;
    } else {
        /* Release held objects and the old species' tail before changing its
         * behaviour table. Never erase entity scripts or collision links. */
        func_8032AA94_73C144();
        unload_dynamic_tail(player->unk3C8.unk2);
        player->unk3C8.unk2 = 0;
    }

    player->unk365 = ATTACK_NONE;
    player->attackState = ATTACK_STATE_NONE;
    player->attackTarget = NULL;
    player->attackTimer = 0;
    player->unk308 = player->unk30A = player->unk30C = player->unk30E = 0;
    player->unk2EC = 0;
    player->isLaughing = 0;
    player->laughterDuration = player->laughterThreshold = 0;
    player->unk348 = player->unk34A = player->unk356 = 0;
    player->unk369 = player->unk36E = 0;
    player->jumpCooldownTimer = 0;
    player->gaitPhase = player->gaitPhaseOffset = player->prevGaitPhaseOffset = 0;
    player->missileScaleLeft = player->missileScaleRight = 8;
    player->movementMode = MOVEMENT_MODE_NORMAL;
    player->unk4A = 0;
    player->xVelocity.w = player->zVelocity.w = player->yVelocity.w = 0;
    player->zRotation = 0;
    player->unk40 = 0x800;
    load_animal(id);
    func_803283DC_739A8C();
    func_802B2EA8_6C4558();
    func_802C9BA4_6DB254(player);
    if (!player->unk3C8.unk2) player->unk3C8.unk2 = load_dynamic_tail(id);
    return 1;
}

/* This runs after the menu has restored the level's assets, before that
 * frame's animal simulation and rendering. */
RECOMP_HOOK("func_802C87E0_6D9E90")
void selector_apply_pending(void) {
    if (pending >= 0) {
        s16 id = pending;
        pending = -1;
        switch_animal(id);
    }
}

RECOMP_HOOK("func_802C7C80_6D9330")
void selector_reset_level(void) {
    pending = -1;
    selector_open = pad_hidden = 0;
}

static void open_selector(void) {
    s16 i;
    selection = 0;
    if (valid_player()) {
        s16 id = gAnimalState.animals[gCurrentAnimalIndex].unk0->animalType;
        for (i = 0; i < CHOICE_COUNT; i++) if (choices[i].id == id) selection = i;
    }
    selector_open = 1;
    previous_buttons = START_BUTTON | A_BUTTON | B_BUTTON | L_TRIG;
    previous_direction = repeat_timer = 0;
    notice = NULL;
}

RECOMP_HOOK_RETURN("trigger_pause_menu")
void selector_on_pause(void) { if (valid_player()) open_selector(); }

static void resume_game(void) {
    selector_open = 0;
    gOverlayMenuState.unk22 = 1;
    gOverlayMenuState.unk20 = 0;
    D_803C0420 = 2;
    start_sequence_volume_fade(0, 60.0f, 6.0f, 20.0f);
}

/* Consume selector input before the original menu sees it, then restore the
 * pad in the return hook. The original menu and its animations keep running. */
static int in_pause_menu(void) {
    return gOverlayMenuState.unk0 && gOverlayMenuState.unk29 == 1 &&
        gOverlayMenuState.unk18 == 0;
}

RECOMP_HOOK("func_8039CE38_7AE4E8")
void selector_capture_pad(s32 unused, s16 unused2) {
    if (!in_pause_menu() || !gControllerInput) return;
    if (!selector_open && (gControllerInput->button & L_TRIG) &&
        !gOverlayMenuState.unk22 && !gOverlayMenuState.unk24) open_selector();
    if (selector_open) {
        saved_pad = *gControllerInput;
        gControllerInput->button = 0;
        gControllerInput->stick_x = gControllerInput->stick_y = 0;
        pad_hidden = 1;
    }
}

static void text(const char *label, s16 x, s16 y, f32 width, f32 height) {
    s16 wide[96];
    prepare_text((u8*)label, wide);
    func_8012D374(&gMainDL, wide, x, y, width, height, -1);
}

RECOMP_HOOK_RETURN("func_8039D034_7AE6E4")
void selector_draw(void) {
    s16 i, first, direction = 0;
    u16 pressed;
    if (pad_hidden) {
        *gControllerInput = saved_pad;
        pad_hidden = 0;
    }
    if (!in_pause_menu() || gOverlayMenuState.unk22 || gOverlayMenuState.unk24) return;
    if (!selector_open) {
        load_default_display_list(&gMainDL);
        select_font(0, FONT_DEFAULT, 0, 0);
        set_menu_text_color(100, 230, 255, 255);
        text("L: SWITCH ANIMAL", 24, 231, 9, 9);
        return;
    }
    pressed = saved_pad.button & ~previous_buttons;
    previous_buttons = saved_pad.button;
    if (pressed & B_BUTTON) { selector_open = 0; return; }
    if (pressed & START_BUTTON) { resume_game(); return; }
    if (pressed & A_BUTTON) {
        if (!valid_player()) notice = "No active animal";
        else if (!ensure_banks()) notice = "Could not load animal graphics";
        else if (gCurrentAnimalIndex == 0 && gNumAnimalsInLevel >= 50) {
            notice = "No free animal slot for Evo";
            for (i = 1; i < gNumAnimalsInLevel; i++) {
                if (gAnimalState.animals[i].animal->movementMode == MOVEMENT_MODE_DELETED) {
                    notice = NULL;
                    break;
                }
            }
        } else notice = NULL;
        if (!notice) {
            pending = choices[selection].id;
            resume_game();
            return;
        }
    }
    if ((saved_pad.button & (U_JPAD | U_CBUTTONS)) || saved_pad.stick_y > 40) direction = -1;
    if ((saved_pad.button & (D_JPAD | D_CBUTTONS)) || saved_pad.stick_y < -40) direction = 1;
    if ((saved_pad.button & (L_JPAD | L_CBUTTONS)) || saved_pad.stick_x < -40) direction = -PAGE_ROWS;
    if ((saved_pad.button & (R_JPAD | R_CBUTTONS)) || saved_pad.stick_x > 40) direction = PAGE_ROWS;
    if (direction) {
        if (direction != previous_direction || repeat_timer == 0) {
            selection = (selection + direction + CHOICE_COUNT) % CHOICE_COUNT;
            repeat_timer = direction != previous_direction ? 12 : 4;
        } else repeat_timer--;
    } else repeat_timer = 0;
    previous_direction = direction;

    draw_rectangle(&gMainDL, 14, 14, 306, 225, 10, 18, 32, 255);
    load_default_display_list(&gMainDL);
    select_font(0, FONT_DEFAULT, 0, 0);
    set_menu_text_color(100, 230, 255, 255);
    text("SWITCH ANIMAL", 26, 23, 15, 15);
    set_menu_text_color(180, 190, 205, 255);
    text("UP/DOWN: select   LEFT/RIGHT: page", 26, 43, 8, 10);
    first = (selection / PAGE_ROWS) * PAGE_ROWS;
    for (i = first; i < first + PAGE_ROWS && i < CHOICE_COUNT; i++) {
        s16 y = 62 + (i - first) * 16;
        if (i == selection) {
            draw_rectangle(&gMainDL, 23, y - 1, 298, y + 13, 38, 70, 100, 255);
            load_default_display_list(&gMainDL);
            select_font(0, FONT_DEFAULT, 0, 0);
            set_menu_text_color(255, 235, 90, 255);
        } else set_menu_text_color(230, 235, 245, 255);
        text(choices[i].name, 30, y, 10, 12);
    }
    set_menu_text_color(180, 220, 230, 255);
    text(notice ? notice : "A: BECOME ANIMAL    START: RESUME", 26, 199, 8, 10);
    text("B: NORMAL PAUSE MENU", 26, 213, 8, 9);
}

/* Species routines use segment 4 for geometry and D_801D9EC4 for CPU-side
 * palette/vertex edits. Temporarily match the species' biome as well, since
 * their visibility tests otherwise suppress animals from another biome. */
typedef struct { s16 segment; u8 *base; u8 changed; } BankFrame;
static BankFrame bank_stack[8];
static s16 bank_depth;

static void emit_extended(Gfx **list) {
    Gfx *command = (*list)++;
    /* gEXSetRDRAMExtended(true), using the port's 0x64 extended opcode.
     * Mod heap addresses exceed the original 24-bit RSP DMA address range.
     * Preserve their KSEG bit so RT64 resolves them as extended addresses. */
    command->words.w0 = 0x6400002C;
    command->words.w1 = 1;
}

static void emit_bank_to(Gfx **list, u8 *base) {
    emit_extended(list);
    gSPSegment((*list)++, 4, (u32)base);
}

typedef struct { u16 object; u8 slot, bank; u32 address; } ObjectBankRef;
static const ObjectBankRef object_refs[] = {
#include "object_banks.inc"
};
static Gfx object_wrappers[sizeof(object_refs)/sizeof(object_refs[0])][5];

/* Spawned mines and other biome-specific objects outlive the animal render
 * pass. Their descriptors must carry self-contained bank selection, since
 * the game's object queues draw them later alongside ordinary level props. */
static void prepare_object_graphics(void) {
    u32 i;
    if (!bank_ready) return;
    for (i = 0; i < sizeof(object_refs)/sizeof(object_refs[0]); i++) {
        const ObjectBankRef *ref = &object_refs[i];
        Gfx **slot = (&D_803A8528_7B9BD8[ref->object].displayList1) + ref->slot;
        Gfx *dl = object_wrappers[i];
        if ((u32)*slot != ref->address) continue;
        emit_bank_to(&dl, banks[ref->bank]);
        gSPDisplayList(dl++, ref->address);
        gSPSegment(dl++, 4, (u32)_gfxanimSegmentStart);
        gSPEndDisplayList(dl++);
        *slot = object_wrappers[i];
    }
}

static void emit_bank(u8 *base) {
    emit_bank_to(&gOpaqueDL, base);
    emit_bank_to(&gLayer0DL, base);
    emit_bank_to(&gAuxDL, base);
}

/* The original racing-hippo renderer is an empty eight-byte stub. Use the
 * existing hippo model while retaining the racing form's stats and skills. */
RECOMP_HOOK("func_802F036C_701A1C")
void selector_render_racing_hippo(void) { update_hippo(); }

/* Preserve native billboard queueing for every object, assigning snowballs
 * a separate texture category so their ice texture survives in other biomes. */
#include "billboard_patches.inc"

static void enter_bank(s16 biome) {
    BankFrame *frame;
    if (bank_depth >= 8) return;
    frame = &bank_stack[bank_depth++];
    frame->segment = D_803F2D50.segment;
    frame->base = D_801D9EC4;
    frame->changed = 0;
    if (!bank_ready) return;
    if (biome < 0 || biome >= 5) return;
    if (biome == frame->segment) return;
    frame->changed = 1;
    D_803F2D50.segment = biome;
    D_801D9EC4 = banks[biome];
    emit_bank(banks[biome]);
}

static void leave_animal_bank(void) {
    BankFrame *frame;
    if (!bank_depth) return;
    frame = &bank_stack[--bank_depth];
    if (frame->changed) emit_bank(frame->base);
    D_803F2D50.segment = frame->segment;
    D_801D9EC4 = frame->base;
}

static u8 rendering_animals;
static u8 rendering_tails;

/* Use shared boundaries rather than recompiling each species routine. Some
 * originals call private/static helpers absent from the runtime's lookup
 * table; regenerating those originals would make their calls fail. */
RECOMP_HOOK("func_802DE950_6F0000")
void selector_begin_animals(void) {
    while (bank_depth) leave_animal_bank();
    if (bank_ready) {
        prepare_object_graphics();
        emit_extended(&gOpaqueDL);
        emit_extended(&gXluDL);
        emit_extended(&gLayer0DL);
        emit_extended(&gAuxDL);
    }
    rendering_tails = 0;
    rendering_animals = 1;
}

RECOMP_HOOK("func_802FB49C_70CB4C")
void selector_bind_animal(Animal *animal) {
    if (!rendering_animals || animal != D_803D5528) return;
    while (bank_depth) leave_animal_bank();
    if (D_803D5524) {
        /* Frog is classified as a Europe animal for gameplay, but its model
         * exists only in the city graphics bank. City also reuses a subset
         * of Europe models; other Europe species still need the full bank. */
        enter_bank(D_803D5524->animalType == FROG ? 4 : D_803D5524->biome);
    }
}

RECOMP_HOOK("func_802E072C_6F1DDC")
void selector_end_animals(void) {
    while (bank_depth) leave_animal_bank();
    rendering_animals = 0;
    rendering_tails = 1;
}

/* Trunks and tails are drawn after the species loop, using their own
 * segment-4 display lists. Bind the correct bank when each curve is updated,
 * before its geometry is emitted. Tail type identifies the geometry even
 * when its animal has died or the tail has no anchorObject pointer. */
RECOMP_HOOK("func_802DD548_6EEBF8")
void selector_bind_tail(s16 index) {
    s16 biome = -1;
    if (!rendering_tails || index < 0 || index >= D_803E1B02) return;
    while (bank_depth) leave_animal_bank();
    switch (D_803E00C0[index].tailType) {
    case TAIL_TYPE_MOUSE: case TAIL_TYPE_MOUSE_DEAD:
    case TAIL_TYPE_KING_RAT: case TAIL_TYPE_KING_RAT_DEAD:
    case TAIL_TYPE_MOUSE_VARIANT:
        biome = 0; break;
    case TAIL_TYPE_HUSKY: case TAIL_TYPE_CRAZY_HUSKY:
        biome = 1; break;
    case TAIL_TYPE_KANGAROO:
    case TAIL_TYPE_SCORPION: case TAIL_TYPE_SCORPION_RAISED:
        biome = 2; break;
    case TAIL_TYPE_ELEPHANT: case TAIL_TYPE_ELEPHANT_WALK:
    case TAIL_TYPE_ELEPHANT_ATTACK:
    case TAIL_TYPE_LION:
        biome = 3; break;
    }
    if (biome >= 0) enter_bank(biome);
}

RECOMP_HOOK_RETURN("func_802E072C_6F1DDC")
void selector_finish_tails(void) {
    while (bank_depth) leave_animal_bank();
    rendering_tails = 0;
}
