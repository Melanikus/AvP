// save_layout_shared.cpp: the maps that kinds share: the dynamics block, the damage block and the obstruction report, which many kinds hold as members. Moved out of
// save_layout_map.cpp 2026-12-22 for the AvP port, so that a unit test that compiles a game file holding one kind links with this and not with every kind's file.
#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "dynblock.h"
#include "hmodel.h"
#include "bh_ais.h"

#include "save_layout_map.h"

// ---- the maps that kinds share ---------------------------------------------------------------------------------------------------------------------
// The dynamics block (dynblock.h), which every moving thing holds. It has one pointer, CollisionReportPtr (a pointer to the report of the last frame's
// collisions: never meaningful in a file), at 168 on the Windows 32-bit build, where the block is 328 bytes (MSVC x86, the save-layout probe tool). On a 64-bit
// build the pointer is 8 bytes and the block is 8-aligned, so what follows the pointer moves 4 bytes and the block ends in 4 bytes of padding. Its flag bits
// are 18 (GravityOn to IgnoresNotVisPolys), in the unit that follows ToppleForce: the other 14 bits of the unit are padding.
static constexpr SaveLayoutRegion kDynamicsRegions[] =
{
	SAVE_LAYOUT_PTR(DYNAMICSBLOCK, CollisionReportPtr, 168),
	SAVE_LAYOUT_BITS_AFTER(DYNAMICSBLOCK, ToppleForce, CollisionRadius, 208, 0x0003FFFFu),
};
static constexpr SaveLayoutKind kSaveLayoutDynamicsKindLocal = SAVE_LAYOUT_KIND(DYNAMICSBLOCK, 328, kDynamicsRegions);
extern const SaveLayoutKind kSaveLayoutDynamicsKind = kSaveLayoutDynamicsKindLocal;
static_assert(SaveLayout_KindIsSound(kSaveLayoutDynamicsKindLocal), "the dynamics block's save layout map is not sound");
static_assert(kSaveLayoutDynamicsKindLocal.fileSize == kSaveLayoutDynamicsFileSize, "the dynamics block's file size is the one the macros use");

// The damage block (hmodel.h): Health, Armour, one bit (IsOnFire), then SBHEALTHFLAGS, eight bits (AcidResistant ... Indestructable). 16 bytes, the same on every
// build, but its two bit-field units have unused bits.
static constexpr SaveLayoutRegion kDamageRegions[] =
{
	SAVE_LAYOUT_BITS_AFTER(DAMAGEBLOCK, Armour, SB_H_flags, 8, 0x1u),
	SAVE_LAYOUT_BITS_AT(DAMAGEBLOCK, SB_H_flags, 12, 0xFFu),
};
static constexpr SaveLayoutKind kSaveLayoutDamageKindLocal = SAVE_LAYOUT_KIND(DAMAGEBLOCK, 16, kDamageRegions);
extern const SaveLayoutKind kSaveLayoutDamageKind = kSaveLayoutDamageKindLocal;
static_assert(SaveLayout_KindIsSound(kSaveLayoutDamageKindLocal), "the damage block's save layout map is not sound");

// What a walking creature ran into (bh_ais.h): four bits in one unit, 4 bytes.
static constexpr SaveLayoutRegion kObstructionRegions[] =
{
	SaveLayoutRegion{ 0u, 4u, 0u, 4u, kSaveLayoutBits, nullptr, 0xFu },
};
static constexpr SaveLayoutKind kSaveLayoutObstructionKindLocal = SAVE_LAYOUT_KIND(NPC_OBSTRUCTIONREPORT, 4, kObstructionRegions);
extern const SaveLayoutKind kSaveLayoutObstructionKind = kSaveLayoutObstructionKindLocal;
static_assert(SaveLayout_KindIsSound(kSaveLayoutObstructionKindLocal), "the obstruction report's save layout map is not sound");
