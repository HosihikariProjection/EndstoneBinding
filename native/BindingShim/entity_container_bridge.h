// Entity container bridge for the Endstone surface.
//
// Reads the item held by an item frame block actor and the equipment held by an
// actor through Endstone's Actor handle and Bedrock's block/entity storage. The
// exports are local to the shim, like the other fixed bridges.
#pragma once

#include <cstddef>
#include <cstdint>

#include "hosihikari_abi.h"

extern "C"
{

enum HosihikariEntityContainerStatus : std::int32_t
{
    hs_entity_container_ok               = 0,
    hs_entity_container_invalid_argument = 1, // null/out-of-range argument, slot outside 0..5, small buffer
    hs_entity_container_unknown_world    = 2,
    hs_entity_container_not_found        = 3, // block/block entity is not an item frame, or the actor has no equipment
    hs_entity_container_unknown_item     = 4,
    hs_entity_container_wrong_thread     = 5,
    hs_entity_container_internal_error   = 6,
};

// Reads the item in an item frame or glow item frame block actor at the block position.
// The world name is Overworld/Nether/TheEnd and the read must run on the server thread.
// out_type receives a NUL-terminated UTF-8 item identifier (for example minecraft:stone)
// and *length receives the total byte count including the terminating NUL (1 for an empty
// item, whose contents are the empty string). *out_amount receives the stack count (0 for
// an empty item). out_type == null && capacity == 0 queries without writing the string,
// while still filling length and amount.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_item_frame_read(const char*   world,
                                                               std::size_t   world_len,
                                                               std::int32_t  x,
                                                               std::int32_t  y,
                                                               std::int32_t  z,
                                                               char*         out_type,
                                                               std::size_t   capacity,
                                                               std::size_t*  length,
                                                               std::int32_t* out_amount) noexcept;

// Reads an actor's equipment item. actor is an Endstone public endstone::Actor pointer
// (the same argument as hosihikari_endstone_actor_state). slot uses the CoreProtect
// armor-stand order: 0 = feet, 1 = legs, 2 = chest, 3 = head, 4 = mainhand, 5 = offhand.
// The string output convention matches hosihikari_endstone_item_frame_read. Must run on
// the server thread; both the actor pointer and returned strings are borrowed for the call.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_actor_equipment_read(const void*   actor,
                                                                    std::int32_t  slot,
                                                                    char*         out_type,
                                                                    std::size_t   capacity,
                                                                    std::size_t*  length,
                                                                    std::int32_t* out_amount) noexcept;

// Adds or removes items in an armor stand equipment slot or an item frame.
// container_type is one of the normalized identifiers minecraft:armor_stand,
// minecraft:item_frame, or minecraft:glow_item_frame. Armor stands use the same
// slot order as hosihikari_endstone_actor_equipment_read and are matched by the
// floored block coordinates of the actor's location; item frames match the block
// actor type and require slot 0. *out_changed receives the inserted/removed count
// (0 when nothing fit, no matching item existed, or a frame was already occupied)
// and is zeroed on every failure. Returns a HosihikariEntityContainerStatus value
// and must run on the server thread; the changed slots are announced through the
// equipment container or item frame update path without raising player container
// transaction events.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_entity_container_add(const char*   world,
                                                                    std::size_t   world_len,
                                                                    std::int32_t  x,
                                                                    std::int32_t  y,
                                                                    std::int32_t  z,
                                                                    const char*   container_type,
                                                                    std::size_t   container_type_len,
                                                                    std::int32_t  slot,
                                                                    const char*   item_type,
                                                                    std::size_t   item_type_len,
                                                                    std::int32_t  amount,
                                                                    std::int32_t* out_changed) noexcept;

HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_entity_container_remove(const char*   world,
                                                                       std::size_t   world_len,
                                                                       std::int32_t  x,
                                                                       std::int32_t  y,
                                                                       std::int32_t  z,
                                                                       const char*   container_type,
                                                                       std::size_t   container_type_len,
                                                                       std::int32_t  slot,
                                                                       const char*   item_type,
                                                                       std::size_t   item_type_len,
                                                                       std::int32_t  amount,
                                                                       std::int32_t* out_changed) noexcept;

HOSIHIKARI_SHIM_EXPORT const char* hosihikari_endstone_entity_container_last_error() noexcept;

} // extern "C"
