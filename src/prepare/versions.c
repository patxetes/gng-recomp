/*
 * versions.c - The versions of the game that the port can prepare.
 *
 * Each one is described by what changes from gngb. Same data as
 * tools/versions.py: when adding a version, change both
 * (tools/check_prepare.py checks that they match).
 */
#include "roms.h"
#include "../version.h"

/* What each hook is for (gng_hook in src/debug.c) */
enum {
    HOOK_GOD_ENEMY = 1,         /* Arthur-enemy collision */
    HOOK_GOD_SHOT = 2,          /* Arthur-enemy shot collision */
    HOOK_WIDE_VISIBLE = 3,      /* wide 16:9: objects visible 43 px beyond the edges */
    HOOK_DR_DEATH = 4,          /* diamrun: death by what is above (rock, enemy) */
    HOOK_DR_DEATH_SUB = 5,      /* diamrun: death by what is beside (subroutine c568) */
    HOOK_DR_CRUSHED = 6,        /* diamrun: death because the square is no longer yours */
    HOOK_CAM_MIN = 8,           /* 16:9 A: the camera may go back 43 px more */
    HOOK_CAM_MOVE = 9,          /* 16:9 A: camera step within those 43 px */
    HOOK_EDGE = 10,             /* 16:9 A: Arthur gets close to the edge of the wide picture (right, left, in the air) */
    HOOK_CAM_ARTHUR = 11        /* 16:9 A: with Arthur left of the 4:3 screen the camera does not advance */
};

const rom_version_t rom_versions[] = {
    /* The base of the port */
    { .id = "gngb", .name = "WORLD 3", .desc = "GNGB: WORLD SET 3 (THE BASE)",
      .code = "gngb", .ram_code = 0x55D1,
      .hooks = { { 0xF0FB, 0xF157, HOOK_GOD_ENEMY }, { 0xF530, 0xF5A1, HOOK_GOD_SHOT },
                 { 0x8E54, 0x8E54, HOOK_WIDE_VISIBLE }, { 0x8430, 0x8430, HOOK_CAM_MIN },
                 { 0x844F, 0x844F, HOOK_CAM_MOVE },
                 { 0x81A3, 0x81A3, HOOK_CAM_ARTHUR }, { 0x9427, 0x9427, HOOK_EDGE },
                 { 0x944A, 0x944A, HOOK_EDGE }, { 0x9594, 0x9594, HOOK_EDGE } } },

    { .id = "gng", .name = "WORLD 1", .desc = "GNG: WORLD SET 1",
      .code = "gng", .ram_code = 0x55D1,
      .hooks = { { 0xF108, 0xF164, HOOK_GOD_ENEMY }, { 0xF53D, 0xF5AE, HOOK_GOD_SHOT },
                 { 0x8E61, 0x8E61, HOOK_WIDE_VISIBLE }, { 0x843D, 0x843D, HOOK_CAM_MIN },
                 { 0x845C, 0x845C, HOOK_CAM_MOVE },
                 { 0x81B0, 0x81B0, HOOK_CAM_ARTHUR }, { 0x9434, 0x9434, HOOK_EDGE },
                 { 0x9457, 0x9457, HOOK_EDGE }, { 0x95A1, 0x95A1, HOOK_EDGE } },
      .npatches = 3, .patches = {
          { GG4, 1, { { 0x4f94130f, 0x4000 } } },
          { GG3, 1, { { 0x1def138a, 0x8000 } } },
          { GG5, 1, { { 0xed28e86e, 0x8000 } } } } },

    /* Same program as gngb, on a board with 32 KB graphics chips (two 16 KB ones inside) */
    { .id = "gnga", .name = "WORLD 2", .desc = "GNGA: WORLD 2, JAPANESE GRAPHICS",
      .code = "gngb", .ram_code = 0x55D1, .cross = 1,
      .hooks = { { 0xF0FB, 0xF157, HOOK_GOD_ENEMY }, { 0xF530, 0xF5A1, HOOK_GOD_SHOT },
                 { 0x8E54, 0x8E54, HOOK_WIDE_VISIBLE }, { 0x8430, 0x8430, HOOK_CAM_MIN },
                 { 0x844F, 0x844F, HOOK_CAM_MOVE },
                 { 0x81A3, 0x81A3, HOOK_CAM_ARTHUR }, { 0x9427, 0x9427, HOOK_EDGE },
                 { 0x944A, 0x944A, HOOK_EDGE }, { 0x9594, 0x9594, HOOK_EDGE } },
      .npatches = 3, .patches = {
          { GG1, 1, { { 0x178366b4, 0x4000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } } } },

    { .id = "gngc", .name = "WORLD 4", .desc = "GNGC: WORLD SET 4",
      .code = "gngc", .ram_code = 0x55D1,
      .hooks = { { 0xF028, 0xF084, HOOK_GOD_ENEMY }, { 0xF45D, 0xF4CE, HOOK_GOD_SHOT },
                 { 0x8CB7, 0x8CB7, HOOK_WIDE_VISIBLE }, { 0x8293, 0x8293, HOOK_CAM_MIN },
                 { 0x82B2, 0x82B2, HOOK_CAM_MOVE },
                 { 0x8006, 0x8006, HOOK_CAM_ARTHUR }, { 0x928A, 0x928A, HOOK_EDGE },
                 { 0x92AD, 0x92AD, HOOK_EDGE }, { 0x93F7, 0x93F7, HOOK_EDGE } },
      .npatches = 3, .patches = {
          { GG4, 1, { { 0x60343188, 0x4000 } } },
          { GG3, 2, { { 0xb6b91cfb, 0x4000 }, { 0xa5cfa928, 0x4000 } } },
          { GG5, 2, { { 0xfd9a8dda, 0x4000 }, { 0x13cf6238, 0x4000 } } } } },

    { .id = "gngt", .name = "USA", .desc = "GNGT: UNITED STATES (TAITO)",
      .code = "gngt", .ram_code = 0x55E7,
      .hooks = { { 0xF11B, 0xF177, HOOK_GOD_ENEMY }, { 0xF550, 0xF5C1, HOOK_GOD_SHOT },
                 { 0x8E64, 0x8E64, HOOK_WIDE_VISIBLE }, { 0x8440, 0x8440, HOOK_CAM_MIN },
                 { 0x845F, 0x845F, HOOK_CAM_MOVE },
                 { 0x81B3, 0x81B3, HOOK_CAM_ARTHUR }, { 0x9437, 0x9437, HOOK_EDGE },
                 { 0x945A, 0x945A, HOOK_EDGE }, { 0x95A4, 0x95A4, HOOK_EDGE } },
      .npatches = 3, .patches = {
          { GG4, 1, { { 0x652406f6, 0x4000 } } },
          { GG3, 1, { { 0xfb040b42, 0x8000 } } },
          { GG5, 1, { { 0x8f7cff61, 0x8000 } } } } },

    /* The only one with the invincibility switch */
    { .id = "makaimur", .name = "JAPAN A", .desc = "MAKAIMURA: JAPAN REVISION A",
      .code = "makaimur", .ram_code = 0x560C, .cross = 1, .invincible = 1,
      .hooks = { { 0xF04B, 0xF0AD, HOOK_GOD_ENEMY }, { 0xF486, 0xF4FD, HOOK_GOD_SHOT },
                 { 0x8CAB, 0x8CAB, HOOK_WIDE_VISIBLE }, { 0x8287, 0x8287, HOOK_CAM_MIN },
                 { 0x82A6, 0x82A6, HOOK_CAM_MOVE },
                 { 0x7FFA, 0x7FFA, HOOK_CAM_ARTHUR }, { 0x927E, 0x927E, HOOK_EDGE },
                 { 0x92A1, 0x92A1, HOOK_EDGE }, { 0x93EB, 0x93EB, HOOK_EDGE } },
      .npatches = 5, .patches = {
          { GG4, 1, { { 0x81e567e0, 0x4000 } } },
          { GG3, 1, { { 0x9612d66c, 0x8000 } } },
          { GG5, 1, { { 0x65a6a97b, 0x8000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } } } },

    { .id = "makaimurb", .name = "JAPAN B", .desc = "MAKAIMURA: JAPAN REVISION B",
      .code = "makaimurb", .ram_code = 0x560C, .cross = 1,
      .hooks = { { 0xF033, 0xF08F, HOOK_GOD_ENEMY }, { 0xF468, 0xF4D9, HOOK_GOD_SHOT },
                 { 0x8CA7, 0x8CA7, HOOK_WIDE_VISIBLE }, { 0x8283, 0x8283, HOOK_CAM_MIN },
                 { 0x82A2, 0x82A2, HOOK_CAM_MOVE },
                 { 0x7FF6, 0x7FF6, HOOK_CAM_ARTHUR }, { 0x927A, 0x927A, HOOK_EDGE },
                 { 0x929D, 0x929D, HOOK_EDGE }, { 0x93E7, 0x93E7, HOOK_EDGE } },
      .npatches = 6, .patches = {
          { GG4, 1, { { 0xf8bda78f, 0x4000 } } },
          { GG3, 1, { { 0x0ba14114, 0x8000 } } },
          { GG5, 1, { { 0x3040a574, 0x8000 } } },
          { GG1, 1, { { 0x178366b4, 0x4000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } } } },

    { .id = "makaimurc", .name = "JAPAN C", .desc = "MAKAIMURA: JAPAN REVISION C",
      .code = "makaimurc", .ram_code = 0x560C, .cross = 1,
      .hooks = { { 0xF040, 0xF09C, HOOK_GOD_ENEMY }, { 0xF475, 0xF4E6, HOOK_GOD_SHOT },
                 { 0x8CB4, 0x8CB4, HOOK_WIDE_VISIBLE }, { 0x8290, 0x8290, HOOK_CAM_MIN },
                 { 0x82AF, 0x82AF, HOOK_CAM_MOVE },
                 { 0x8003, 0x8003, HOOK_CAM_ARTHUR }, { 0x9287, 0x9287, HOOK_EDGE },
                 { 0x92AA, 0x92AA, HOOK_EDGE }, { 0x93F4, 0x93F4, HOOK_EDGE } },
      .npatches = 5, .patches = {
          { GG4, 1, { { 0x1294edb1, 0x4000 } } },
          { GG3, 1, { { 0xd343332d, 0x8000 } } },
          { GG5, 1, { { 0x535342c2, 0x8000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } } } },

    { .id = "makaimurg", .name = "JAPAN G", .desc = "MAKAIMURA: JAPAN REVISION G",
      .code = "makaimurg", .ram_code = 0x560C, .cross = 1,
      .hooks = { { 0xF057, 0xF0B3, HOOK_GOD_ENEMY }, { 0xF48C, 0xF4FD, HOOK_GOD_SHOT },
                 { 0x8CB7, 0x8CB7, HOOK_WIDE_VISIBLE }, { 0x8293, 0x8293, HOOK_CAM_MIN },
                 { 0x82B2, 0x82B2, HOOK_CAM_MOVE },
                 { 0x8006, 0x8006, HOOK_CAM_ARTHUR }, { 0x928A, 0x928A, HOOK_EDGE },
                 { 0x92AD, 0x92AD, HOOK_EDGE }, { 0x93F7, 0x93F7, HOOK_EDGE } },
      .npatches = 5, .patches = {
          { GG4, 1, { { 0x757c94d3, 0x4000 } } },
          { GG3, 1, { { 0x61b043bb, 0x8000 } } },
          { GG5, 1, { { 0xf2fdccf5, 0x8000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } } } },

    /* Does not copy code to RAM; different backgrounds and some sprites */
    { .id = "gngprot", .name = "PROTOTYPE", .desc = "GNGPROT: PROTOTYPE (UNFINISHED)",
      .code = "gngprot", .ram_code = NO_RAM_CODE,
      .hooks = { { 0xEE38, 0xEE93, HOOK_GOD_ENEMY }, { 0xF123, 0xF194, HOOK_GOD_SHOT },
                 { 0x8BD5, 0x8BD5, HOOK_WIDE_VISIBLE }, { 0x81C2, 0x81C2, HOOK_CAM_MIN },
                 { 0x81E1, 0x81E1, HOOK_CAM_MOVE },
                 { 0x7F35, 0x7F35, HOOK_CAM_ARTHUR }, { 0x91A7, 0x91A7, HOOK_EDGE },
                 { 0x91D3, 0x91D3, HOOK_EDGE }, { 0x9312, 0x9312, HOOK_EDGE } },
      .npatches = 16, .patches = {
          { GG4, 1, { { 0x5d2a2c90, 0x4000 } } },
          { GG3, 2, { { 0x30eb183d, 0x4000 }, { 0x4b5e2145, 0x4000 } } },
          { GG5, 2, { { 0x2664aae6, 0x4000 }, { 0xc7ef4ae8, 0x4000 } } },
          { GG2, 1, { { 0x55cfb196, 0x8000 } } },
          { GG6, 1, { { 0x7b9899bc, 0x4000 } } },
          { GG7, 1, { { 0x03a96d9b, 0x4000 } } },
          { GG8, 1, { { 0x7314d095, 0x4000 } } },
          { GG9, 1, { { 0x7a158323, 0x4000 } } },
          { GG10, 1, { { 0xdad8dd2f, 0x4000 } } },
          { GG11, 1, { { 0x68db22c8, 0x4000 } } },
          { GG16, 1, { { 0xe61437b1, 0x4000 } } },
          { GG13, 1, { { 0xd589caeb, 0x4000 } } },
          { GG17, 1, { { 0x49cf81b4, 0x4000 } } },
          { GG14, 1, { { 0xd5aff5a7, 0x4000 } } },
          { PROM_VIDEO, 0, { { 0, 0 } } },
          { PROM_PRIO, 0, { { 0, 0 } } } } },

    /* Same program as gngb, split into 16 KB chips; different sound */
    { .id = "gngbl", .name = "BOOTLEG CROSS", .desc = "GNGBL: BOOTLEG WITH A CROSS",
      .code = "gngb", .ram_code = 0x55D1, .cross = 1,
      .hooks = { { 0xF0FB, 0xF157, HOOK_GOD_ENEMY }, { 0xF530, 0xF5A1, HOOK_GOD_SHOT },
                 { 0x8E54, 0x8E54, HOOK_WIDE_VISIBLE }, { 0x8430, 0x8430, HOOK_CAM_MIN },
                 { 0x844F, 0x844F, HOOK_CAM_MOVE },
                 { 0x81A3, 0x81A3, HOOK_CAM_ARTHUR }, { 0x9427, 0x9427, HOOK_EDGE },
                 { 0x944A, 0x944A, HOOK_EDGE }, { 0x9594, 0x9594, HOOK_EDGE } },
      .npatches = 8, .patches = {
          { GG4, 1, { { 0x66606beb, 0x4000 } } },
          { GG3, 2, { { 0x527f5c39, 0x4000 }, { 0x1c5175d5, 0x4000 } } },
          { GG5, 2, { { 0xfd9a8dda, 0x4000 }, { 0xc83dbd10, 0x4000 } } },
          { GG2, 1, { { 0x55cfb196, 0x8000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } },
          { PROM_VIDEO, 0, { { 0, 0 } } },
          { PROM_PRIO, 0, { { 0, 0 } } } } },

    /* Exact copy of gng; its zip lacks the 4000-7fff chip, which comes from gng.zip */
    { .id = "gngbla", .name = "BOOTLEG (A)", .desc = "GNGBLA: COPY OF GNG WITH CROSS",
      .code = "gng", .ram_code = 0x55D1, .cross = 1,
      .hooks = { { 0xF108, 0xF164, HOOK_GOD_ENEMY }, { 0xF53D, 0xF5AE, HOOK_GOD_SHOT },
                 { 0x8E61, 0x8E61, HOOK_WIDE_VISIBLE }, { 0x843D, 0x843D, HOOK_CAM_MIN },
                 { 0x845C, 0x845C, HOOK_CAM_MOVE },
                 { 0x81B0, 0x81B0, HOOK_CAM_ARTHUR }, { 0x9434, 0x9434, HOOK_EDGE },
                 { 0x9457, 0x9457, HOOK_EDGE }, { 0x95A1, 0x95A1, HOOK_EDGE } },
      .npatches = 5, .patches = {
          { GG4, 1, { { 0x4f94130f, 0x4000 } } },
          { GG3, 2, { { 0x08322bef, 0x4000 }, { 0xb6582167, 0x4000 } } },
          { GG5, 2, { { 0xfd9a8dda, 0x4000 }, { 0xf32c2e55, 0x4000 } } },
          { GG17, 1, { { 0x4613afdc, 0x4000 } } },
          { GG14, 1, { { 0x608d68d5, 0x4000 } } } } },

    /* gng with 12 bytes changed */
    { .id = "gngblita", .name = "BOOTLEG ITALY", .desc = "GNGBLITA: GNG, HARDER",
      .code = "gngblita", .ram_code = 0x55D1,
      .hooks = { { 0xF108, 0xF164, HOOK_GOD_ENEMY }, { 0xF53D, 0xF5AE, HOOK_GOD_SHOT },
                 { 0x8E61, 0x8E61, HOOK_WIDE_VISIBLE }, { 0x843D, 0x843D, HOOK_CAM_MIN },
                 { 0x845C, 0x845C, HOOK_CAM_MOVE },
                 { 0x81B0, 0x81B0, HOOK_CAM_ARTHUR }, { 0x9434, 0x9434, HOOK_EDGE },
                 { 0x9457, 0x9457, HOOK_EDGE }, { 0x95A1, 0x95A1, HOOK_EDGE } },
      .npatches = 3, .patches = {
          { GG4, 1, { { 0x4859d068, 0x4000 } } },
          { GG3, 1, { { 0x233a4589, 0x8000 } } },
          { GG5, 1, { { 0xed28e86e, 0x8000 } } } } },

    /* Exact copy of makaimurb, with the sprites and letters of gngb */
    { .id = "makaimurbbl", .name = "BOOTLEG JAPAN", .desc = "MAKAIMURBBL: COPY OF JAPAN B",
      .code = "makaimurb", .ram_code = 0x560C,
      .hooks = { { 0xF033, 0xF08F, HOOK_GOD_ENEMY }, { 0xF468, 0xF4D9, HOOK_GOD_SHOT },
                 { 0x8CA7, 0x8CA7, HOOK_WIDE_VISIBLE }, { 0x8283, 0x8283, HOOK_CAM_MIN },
                 { 0x82A2, 0x82A2, HOOK_CAM_MOVE },
                 { 0x7FF6, 0x7FF6, HOOK_CAM_ARTHUR }, { 0x927A, 0x927A, HOOK_EDGE },
                 { 0x929D, 0x929D, HOOK_EDGE }, { 0x93E7, 0x93E7, HOOK_EDGE } },
      .npatches = 3, .patches = {
          { GG4, 1, { { 0xf8bda78f, 0x4000 } } },
          { GG3, 2, { { 0xac0b25fb, 0x4000 }, { 0x762b5af0, 0x4000 } } },
          { GG5, 2, { { 0xfd9a8dda, 0x4000 }, { 0x2e44634f, 0x4000 } } } } },

    /* Another game on the same board (KH Video, 1989) */
    { .id = "diamrun", .name = "DIAMOND RUN", .desc = "DIAMRUN: DIAMOND RUN (KH VIDEO)",
      .code = "diamrun", .ram_code = NO_RAM_CODE, .hw = HW_DIAMRUN,
      .hooks = { { 0xC49F, 0xC4A8, HOOK_DR_DEATH }, { 0xC588, 0xC57E, HOOK_DR_DEATH_SUB },
                 { 0xC54E, 0xC551, HOOK_DR_CRUSHED } },
      .npatches = 16, .patches = {
          { GG4, 1, { { 0xba4bf9f1, 0x4000 } } },
          { GG3, 1, { { 0xf436d6fa, 0x8000 } } },
          { GG5, 1, { { 0xae58bd3a, 0x8000 } } },
          { GG1, 1, { { 0x3a24e504, 0x4000 } } },
          { GG11, 1, { { 0x754357d7, 0x4000 } } },
          { GG10, 1, { { 0x7531edcd, 0x4000 } } },
          { GG9, 1, { { 0x22eeca08, 0x4000 } } },
          { GG8, 1, { { 0x6b61be60, 0x4000 } } },
          { GG7, 1, { { 0xfd595274, 0x4000 } } },
          { GG6, 1, { { 0x7f51dcd2, 0x4000 } } },
          { GG17, 1, { { 0x8164b005, 0x4000 } } },
          { GG14, 1, { { 0x6f132163, 0x4000 } } },
          { GG16, 0, { { 0, 0 } } },
          { GG15, 0, { { 0, 0 } } },
          { GG13, 0, { { 0, 0 } } },
          { GG12, 0, { { 0, 0 } } } } },
};
const int rom_nversions = sizeof rom_versions / sizeof *rom_versions;
