// Container transaction bridge for the Endstone surface.
//
// Endstone 0.11.16 publishes no container transaction event, so a detour over the Bedrock
// server's InventoryTransaction::executeFull feeds the managed event capability. The bridge
// reads the completed transaction's container-side actions and reports one event per net stack
// change, with the open block container's coordinates and legacy container type when the
// player's open container manager can be read. This header is deliberately local to the shim
// rather than part of the shared binding ABI.
#pragma once

#include <cstddef>
#include <cstdint>

#include "hosihikari_abi.h"

extern "C" {

enum HosihikariContainerAction : std::int32_t {
    hs_container_added   = 0, // the stack went into the container
    hs_container_removed = 1, // the stack came out of the container
};

constexpr std::uint32_t hs_container_event_version = 3;

struct HosihikariContainerEvent {
    std::uint32_t        size;          // sizeof(HosihikariContainerEvent)
    std::uint32_t        version;       // hs_container_event_version
    void*                player;        // Bedrock Player*, borrowed for the callback only
    HosihikariStringView player_name;   // UTF-8, borrowed
    HosihikariStringView player_xuid;   // UTF-8, borrowed; may be empty
    HosihikariStringView world;         // dimension name, borrowed; may be empty
    HosihikariStringView item_type;     // e.g. minecraft:stone, borrowed
    std::int32_t         container_id;  // Bedrock ContainerID of the container source
    std::int32_t         container_type; // legacy ContainerType value, or -1 when unreadable
    std::int32_t         x;             // container block coordinates when has_block is 1
    std::int32_t         y;
    std::int32_t         z;
    std::int32_t         has_block;     // 1 when x/y/z came from the open block container
    std::int32_t         amount;        // changed stack count
    std::int32_t         action;        // HosihikariContainerAction
    std::int32_t         slot;          // InventoryAction slot, or -1 when unknown

    // Version 3 additions, in declaration order after the version-2 record.
    std::int32_t         player_slot;         // uniquely paired player inventory slot, or -1
    std::int32_t         item_data;           // moved stack aux/data value
    HosihikariStringView item_display_name;   // display.Name raw UTF-8, borrowed; may be empty
    HosihikariStringView item_lore;           // display.Lore as a UTF-8 JSON string array, borrowed
};

typedef void (*HosihikariContainerCallback)(void* user_data, HosihikariContainerEvent* event);

// Installs the detour and registers the single owner callback. Re-attaching with the same
// callback and user data is a no-op; a different owner fails. Returns 0 on success.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_container_attach(void* callback, void* user_data) noexcept;

// Removes the detour and waits (bounded) for in-flight callbacks to drain.
HOSIHIKARI_SHIM_EXPORT void hosihikari_endstone_container_detach() noexcept;

HOSIHIKARI_SHIM_EXPORT const char* hosihikari_endstone_container_last_error() noexcept;

}  // extern "C"
