// Inventory event bridge for the Endstone surface.
//
// Endstone 0.11.16 exposes no public container-open, container-close, inventory-slot or craft
// event. A detour in front of Endstone's ScriptPlayerGameplayHandler::handleEvent1 reads the
// player gameplay event variant and reports the four observations to the single owner callback.
// The detour always calls the original handler and never changes its result. This header is
// deliberately local to the shim rather than part of the shared binding ABI.
#pragma once

#include <cstddef>
#include <cstdint>

#include "hosihikari_abi.h"

extern "C"
{

enum HosihikariInventoryKind : std::int32_t
{
    hs_inventory_open  = 0, // PlayerOpenedContainerEvent
    hs_inventory_close = 1, // PlayerClosedContainerEvent
    hs_inventory_click = 2, // PlayerInventoryItemChangeEvent
    hs_inventory_craft = 3, // PlayerCraftRecipeAfterEvent
};

constexpr std::uint32_t hs_inventory_event_version = 1;

struct HosihikariInventoryEvent
{
    std::uint32_t        size;    // sizeof(HosihikariInventoryEvent)
    std::uint32_t        version; // hs_inventory_event_version
    void*                player;  // Bedrock Player*, borrowed for the callback only
    std::int32_t         kind;    // HosihikariInventoryKind
    std::int32_t         x;       // block coordinates when has_block is 1
    std::int32_t         y;
    std::int32_t         z;
    std::int32_t         has_block;                // 1 for an open/craft block position
    std::int32_t         container_type_id;        // legacy ContainerType value, or -1
    std::int32_t         slot;                     // player-inventory slot for a slot change
    std::int32_t         amount;                   // new/crafted stack count
    std::int32_t         data;                     // new/crafted stack data/aux value
    std::int32_t         previous_amount;          // previous stack count for a slot change
    std::int32_t         previous_data;            // previous stack data for a slot change
    std::int32_t         is_quantity_changed_only; // 1 when a slot change only changed count
    std::int64_t         entity_id;                // opened entity container id, or 0
    HosihikariStringView player_name;              // UTF-8, borrowed
    HosihikariStringView player_xuid;              // UTF-8, borrowed; may be empty
    HosihikariStringView world;                    // dimension name, borrowed; may be empty
    HosihikariStringView item_type;                // new/crafted stack identifier, borrowed
    HosihikariStringView previous_item_type;       // previous stack identifier, borrowed
};

typedef void (*HosihikariInventoryCallback)(void* user_data, HosihikariInventoryEvent* event);

// Installs the detour and registers the single owner callback. Re-attaching with the same
// callback and user data is a no-op; a different owner fails. Returns 0 on success.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_inventory_attach(void* callback, void* user_data) noexcept;

// Removes the detour and waits (bounded) for in-flight callbacks to drain.
HOSIHIKARI_SHIM_EXPORT void hosihikari_endstone_inventory_detach() noexcept;

HOSIHIKARI_SHIM_EXPORT const char* hosihikari_endstone_inventory_last_error() noexcept;

} // extern "C"
