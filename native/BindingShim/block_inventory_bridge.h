// Block container inventory bridge for the Endstone surface.
//
// Endstone 0.11.16 publishes no block-inventory API, so the bridge resolves the
// block entity behind a dimension's block source and mutates its Bedrock Container
// directly. The mutation runs on the server thread and reports the amount that
// actually changed; a full container or a short supply is not an error.
#pragma once

#include <cstddef>
#include <cstdint>

#include "hosihikari_abi.h"

extern "C" {

enum HosihikariBlockInventoryStatus : std::int32_t {
    hs_block_inventory_ok               = 0,
    hs_block_inventory_invalid_argument = 1, // null string, negative amount, or air
    hs_block_inventory_unknown_world    = 2, // no dimension with that name
    hs_block_inventory_not_container    = 3, // block or block entity has no container
    hs_block_inventory_unknown_item     = 4, // item type is not in the item registry
    hs_block_inventory_wrong_thread     = 5, // called off the server thread
    hs_block_inventory_internal_error   = 6, // native exception
};

// Inserts up to `amount` items of `item_type` (an identifier such as "minecraft:dirt";
// the namespace defaults to "minecraft") into the block container at (x, y, z) in the
// dimension named `world` ("Overworld", "Nether", "TheEnd"; matched case-insensitively).
// Existing plain stacks of the type are topped up before empty slots are filled.
// `changed` receives the actual inserted count (0..amount) and is zeroed on entry; it
// may be null. Returns a HosihikariBlockInventoryStatus value; details for a failure
// are in hosihikari_endstone_block_inventory_last_error().
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_block_inventory_add(
    const char *world, std::size_t world_size, std::int32_t x, std::int32_t y, std::int32_t z,
    const char *item_type, std::size_t item_type_size, std::int32_t amount, std::int32_t *changed) noexcept;

// Removes up to `amount` items of `item_type` from matching stacks in the block
// container, draining one stack before the next. Returns a HosihikariBlockInventoryStatus
// value and writes the actual removed count (0..amount) to `changed`.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_block_inventory_remove(
    const char *world, std::size_t world_size, std::int32_t x, std::int32_t y, std::int32_t z,
    const char *item_type, std::size_t item_type_size, std::int32_t amount, std::int32_t *changed) noexcept;

HOSIHIKARI_SHIM_EXPORT const char *hosihikari_endstone_block_inventory_last_error() noexcept;

} // extern "C"
