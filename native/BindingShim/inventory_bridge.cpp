// Inventory event bridge for the Endstone surface.
//
// Endstone 0.11.16 hooks the server's player gameplay handler through funchook. This bridge
// chains in front of Endstone's handleEvent1 detour, reads the four player container/inventory
// events out of PlayerGameplayEvent<void>, and calls the original Endstone handler unchanged.
// The player handle is recovered from WeakEntityRef through the entity registry and
// PlayerComponent because the runtime exports no core unwrap symbols.

#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <bit>
#include <charconv>
#include <chrono>
#include <compare>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iosfwd>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <numeric>
#include <optional>
#include <random>
#include <ranges>
#include <regex>
#include <set>
#include <shared_mutex>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "bedrock/platform/brstd/associative_adapter.h"

#define private   public
#define protected public
#include "bedrock/entity/components/actor_owner_component.h"
#include "bedrock/entity/components/player_component.h"
#include "bedrock/entity/gamerefs_entity/entity_context.h"
#include "bedrock/entity/gamerefs_entity/entity_registry.h"
#include "bedrock/entity/gamerefs_entity/gamerefs_entity.h"
#include "bedrock/entity/gamerefs_entity/weak_storage_entity.h"
#include "bedrock/entity/weak_entity_ref.h"
#include "bedrock/gamerefs/stack_ref_result.h"
#include "bedrock/gamerefs/weak_ref.h"
#include "bedrock/world/actor/player/player.h"
#include "bedrock/world/level/dimension/dimension.h"
#undef protected
#undef private

#include "bedrock/gameplayhandlers/gameplay_handler_result.h"
#include "bedrock/world/events/server_player_event_coordinator.h"
#include "endstone/core/level/level.h"
#include "endstone/detail.h"
#include "endstone/level/level.h"
#include "endstone/server.h"

#include "hook_bridge.h"
#include "inventory_bridge.h"
#include "item_meta.h"

using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace
{

#ifdef _WIN32
constexpr int hs_handleEvent1Ordinal = 3;
#else
constexpr int hs_handleEvent1Ordinal = 2;
#endif

static_assert(sizeof(::WeakEntityRef) == 24, "WeakEntityRef layout changed");
static_assert(sizeof(endstone::Level) == sizeof(void*), "endstone::Level layout changed");

// Mirrors EndstoneLevel's private fields after its endstone::Level base.
struct HsEndstoneLevelObject
{
    void*                                               vptr;
    void*                                               server;
    ::Level*                                            level;
    std::map<int, std::unique_ptr<endstone::Dimension>> dimensions;
};
static_assert(sizeof(HsEndstoneLevelObject) == sizeof(endstone::core::EndstoneLevel), "EndstoneLevel layout changed");

static_assert(sizeof(HosihikariInventoryEvent) == 152, "HosihikariInventoryEvent layout changed");
static_assert(offsetof(HosihikariInventoryEvent, player) == 8, "player offset");
static_assert(offsetof(HosihikariInventoryEvent, kind) == 16, "kind offset");
static_assert(offsetof(HosihikariInventoryEvent, x) == 20, "x offset");
static_assert(offsetof(HosihikariInventoryEvent, has_block) == 32, "has_block offset");
static_assert(offsetof(HosihikariInventoryEvent, container_type_id) == 36, "container_type_id offset");
static_assert(offsetof(HosihikariInventoryEvent, slot) == 40, "slot offset");
static_assert(offsetof(HosihikariInventoryEvent, amount) == 44, "amount offset");
static_assert(offsetof(HosihikariInventoryEvent, data) == 48, "data offset");
static_assert(offsetof(HosihikariInventoryEvent, previous_amount) == 52, "previous_amount offset");
static_assert(offsetof(HosihikariInventoryEvent, previous_data) == 56, "previous_data offset");
static_assert(offsetof(HosihikariInventoryEvent, is_quantity_changed_only) == 60, "is_quantity_changed_only offset");
static_assert(offsetof(HosihikariInventoryEvent, entity_id) == 64, "entity_id offset");
static_assert(offsetof(HosihikariInventoryEvent, player_name) == 72, "player_name offset");
static_assert(offsetof(HosihikariInventoryEvent, player_xuid) == 88, "player_xuid offset");
static_assert(offsetof(HosihikariInventoryEvent, world) == 104, "world offset");
static_assert(offsetof(HosihikariInventoryEvent, item_type) == 120, "item_type offset");
static_assert(offsetof(HosihikariInventoryEvent, previous_item_type) == 136, "previous_item_type offset");

// ---------------------------------------------------------------------------- callback gate

std::mutex                  g_stateMutex;
std::condition_variable     g_stateCv;
std::atomic<bool>           g_accepting{false};
std::atomic<std::uint32_t>  g_inflight{0};
HosihikariInventoryCallback g_callback = nullptr;
void*                       g_userData = nullptr;
std::atomic<void*>          g_original{nullptr};
void*                       g_hook = nullptr;

struct hs_admission
{
    HosihikariInventoryCallback callback{nullptr};
    void*                       user_data{nullptr};
    bool                        active{false};

    hs_admission()                               = default;
    hs_admission(hs_admission const&)            = delete;
    hs_admission& operator=(hs_admission const&) = delete;
    hs_admission(hs_admission&& other) noexcept
        : callback(other.callback)
        , user_data(other.user_data)
        , active(other.active)
    {
        other.active = false;
    }
    hs_admission& operator=(hs_admission&&) = delete;
    ~hs_admission()
    {
        if (active)
        {
            if (g_inflight.fetch_sub(1, std::memory_order_acq_rel) == 1)
            {
                std::lock_guard lock{g_stateMutex};
                g_stateCv.notify_all();
            }
        }
    }
    explicit operator bool() const noexcept
    {
        return active;
    }
};

hs_admission hs_admit()
{
    hs_admission    ticket;
    std::lock_guard lock{g_stateMutex};
    if (!g_accepting.load(std::memory_order_acquire) || g_callback == nullptr)
    {
        return ticket;
    }
    ticket.callback  = g_callback;
    ticket.user_data = g_userData;
    ticket.active    = true;
    g_inflight.fetch_add(1, std::memory_order_acq_rel);
    return ticket;
}

bool hs_traceEnabled()
{
    char const* value = std::getenv("HOSIHIKARI_INVENTORY_TRACE");
    return value != nullptr && *value != '\0';
}

void hs_trace(std::string const& line)
{
    if (!hs_traceEnabled())
    {
        return;
    }
    std::ofstream out("inventory_trace.log", std::ios::app);
    if (out)
    {
        out << line << '\n';
    }
}

HosihikariStringView hs_view(std::string const& text)
{
    return HosihikariStringView{text.data(), text.size()};
}

// ---------------------------------------------------------------------------- game readers

::Player* hs_unwrapPlayer(::WeakEntityRef const& ref)
{
    auto const& weak     = ref.weak_entity;
    auto        registry = weak.registry_.unwrap();
    if (!registry)
    {
        return nullptr;
    }
    ::EntityContext context(registry.value(), weak.entity_);
    if (!context.hasComponent<::PlayerComponent>())
    {
        return nullptr;
    }
    auto* owner = context.tryGetComponent<::ActorOwnerComponent>();
    if (owner == nullptr)
    {
        return nullptr;
    }
    return static_cast<::Player*>(&owner->getActor());
}

std::string hs_worldName(::Player const& player)
{
    auto const dim = player.dimension_.unwrap();
    if (!dim)
    {
        return {};
    }
    return dim->name_;
}

struct hs_inventory_record
{
    HosihikariInventoryEvent event{};
    std::string              playerName;
    std::string              playerXuid;
    std::string              world;
    std::string              itemType;
    std::string              previousItemType;

    hs_inventory_record(::Player const& player, int kind)
    {
        event.size              = sizeof(HosihikariInventoryEvent);
        event.version           = hs_inventory_event_version;
        event.player            = const_cast<::Player*>(&player);
        event.kind              = kind;
        event.container_type_id = -1;
        event.entity_id         = 0;
        playerName              = player.name_;
        playerXuid              = player.getXuid();
        world                   = hs_worldName(player);
    }

    void send()
    {
        event.player_name        = hs_view(playerName);
        event.player_xuid        = hs_view(playerXuid);
        event.world              = hs_view(world);
        event.item_type          = hs_view(itemType);
        event.previous_item_type = hs_view(previousItemType);
        auto ticket              = hs_admit();
        if (hs_traceEnabled())
        {
            hs_trace(std::format("emit kind={} player='{}' xuid='{}' world='{}' pos={},{},{} has_block={} "
                                 "type_id={} slot={} amount={} data={} prev_amount={} prev_data={} qty={} entity={} "
                                 "item='{}' prev_item='{}' admitted={}",
                                 event.kind, playerName, playerXuid, world, event.x, event.y, event.z, event.has_block,
                                 event.container_type_id, event.slot, event.amount, event.data, event.previous_amount,
                                 event.previous_data, event.is_quantity_changed_only, event.entity_id, itemType,
                                 previousItemType, ticket.active));
        }
        if (!ticket)
        {
            return;
        }
        try
        {
            ticket.callback(ticket.user_data, &event);
        }
        catch (...)
        {
        }
    }
};

void hs_emitOpen(::Player const& player, ::PlayerOpenedContainerEvent const& event)
{
    hs_inventory_record record(player, hs_inventory_open);
    record.event.container_type_id = static_cast<std::int32_t>(event.container_type);
    if (auto const* pos = std::get_if<::BlockPos>(&event.owner))
    {
        record.event.has_block = 1;
        record.event.x         = pos->x;
        record.event.y         = pos->y;
        record.event.z         = pos->z;
    }
    else if (auto const* id = std::get_if<::ActorUniqueID>(&event.owner))
    {
        record.event.entity_id = id->raw_id;
    }
    record.send();
}

void hs_emitClose(::Player const& player, ::PlayerClosedContainerEvent const&)
{
    hs_inventory_record record(player, hs_inventory_close);
    record.send();
}

void hs_emitClick(::Player const& player, ::PlayerInventoryItemChangeEvent const& event)
{
    hs_inventory_record record(player, hs_inventory_click);
    auto const&         previous = static_cast<::ItemStackBase const&>(event.previous_item);
    auto const&         current  = static_cast<::ItemStackBase const&>(event.new_item);
    bool const          hasPrev  = hosihikari::shim::stackPresent(previous);
    bool const          hasNew   = hosihikari::shim::stackPresent(current);
    record.event.slot            = event.slot_number;
    if (hasPrev)
    {
        record.previousItemType      = hosihikari::shim::itemTypeName(previous);
        record.event.previous_amount = hosihikari::shim::itemCount(previous);
        record.event.previous_data   = hosihikari::shim::itemData(previous);
    }
    if (hasNew)
    {
        record.itemType     = hosihikari::shim::itemTypeName(current);
        record.event.amount = hosihikari::shim::itemCount(current);
        record.event.data   = hosihikari::shim::itemData(current);
    }
    record.event.is_quantity_changed_only = event.is_quantity_changed_only ? 1 : 0;
    record.send();
}

void hs_emitCraft(::Player const& player, ::PlayerCraftRecipeAfterEvent const& event)
{
    hs_inventory_record record(player, hs_inventory_craft);
    auto const&         stack   = static_cast<::ItemStackBase const&>(event.item);
    bool const          hasItem = hosihikari::shim::stackPresent(stack);
    if (hasItem)
    {
        record.itemType     = hosihikari::shim::itemTypeName(stack);
        record.event.amount = hosihikari::shim::itemCount(stack);
        record.event.data   = hosihikari::shim::itemData(stack);
    }
    if (event.block_pos.has_value())
    {
        record.event.has_block = 1;
        record.event.x         = event.block_pos->x;
        record.event.y         = event.block_pos->y;
        record.event.z         = event.block_pos->z;
    }
    record.send();
}

void hs_visitInventoryEvent(::PlayerGameplayEvent<void> const& event)
{
    event.visit([](auto&& arg) {
        using Event = std::remove_cvref_t<decltype(arg.value())>;
        if constexpr (std::is_same_v<Event, ::PlayerOpenedContainerEvent> ||
                      std::is_same_v<Event, ::PlayerClosedContainerEvent> ||
                      std::is_same_v<Event, ::PlayerInventoryItemChangeEvent> ||
                      std::is_same_v<Event, ::PlayerCraftRecipeAfterEvent>)
        {
            ::Player* player = hs_unwrapPlayer(arg.value().player);
            if (player == nullptr)
            {
                return;
            }
            if constexpr (std::is_same_v<Event, ::PlayerOpenedContainerEvent>)
            {
                hs_emitOpen(*player, arg.value());
            }
            else if constexpr (std::is_same_v<Event, ::PlayerClosedContainerEvent>)
            {
                hs_emitClose(*player, arg.value());
            }
            else if constexpr (std::is_same_v<Event, ::PlayerInventoryItemChangeEvent>)
            {
                hs_emitClick(*player, arg.value());
            }
            else if constexpr (std::is_same_v<Event, ::PlayerCraftRecipeAfterEvent>)
            {
                hs_emitCraft(*player, arg.value());
            }
        }
    });
}

// ---------------------------------------------------------------------------- target resolution

void* hs_resolveHandleEvent1()
{
    auto&            server = endstone::detail::getServer();
    endstone::Level* view   = server.getLevel();
    if (view == nullptr)
    {
        return nullptr;
    }
    auto*    object = reinterpret_cast<HsEndstoneLevelObject*>(view);
    ::Level* level  = object->level;
    if (level == nullptr)
    {
        return nullptr;
    }
    auto& coordinator = level->getServerPlayerEventCoordinator();
    auto* handler     = coordinator.player_gameplay_handler.get();
    if (handler == nullptr)
    {
        return nullptr;
    }
    auto** vtable = *reinterpret_cast<void***>(handler);
    if (vtable == nullptr)
    {
        return nullptr;
    }
    return vtable[hs_handleEvent1Ordinal];
}

// ---------------------------------------------------------------------------- detour

::HandlerResult hs_inventoryDetour(void* self, ::PlayerGameplayEvent<void> const& event) noexcept
{
    using Fn            = ::HandlerResult (*)(void*, ::PlayerGameplayEvent<void> const&);
    auto const original = g_original.load(std::memory_order_acquire);
    try
    {
        hs_visitInventoryEvent(event);
    }
    catch (...)
    {
        if (hs_traceEnabled())
        {
            hs_trace("publish threw");
        }
    }
    if (original == nullptr)
    {
        return ::HandlerResult::NotifyListeners;
    }
    try
    {
        return reinterpret_cast<Fn>(original)(self, event);
    }
    catch (...)
    {
        return ::HandlerResult::NotifyListeners;
    }
}

} // namespace

extern "C"
{

int hosihikari_endstone_inventory_attach(void* callback, void* user_data) noexcept
{
    if (callback == nullptr)
    {
        setLastError("callback is null");
        return -2;
    }
    try
    {
        std::lock_guard lock{g_stateMutex};
        if (g_accepting.load(std::memory_order_acquire))
        {
            if (g_callback == reinterpret_cast<HosihikariInventoryCallback>(callback) && g_userData == user_data)
            {
                return 0;
            }
            setLastError("another callback already owns the inventory bridge");
            return -2;
        }
        if (g_hook != nullptr)
        {
            setLastError("a previous inventory hook is still installed");
            return -2;
        }
        void* target = hs_resolveHandleEvent1();
        if (target == nullptr)
        {
            setLastError("the player gameplay handler is unavailable");
            return -3;
        }
        void*     handle   = nullptr;
        void*     original = nullptr;
        int const status   = hosihikari_endstone_hook_prepare(target, reinterpret_cast<void*>(&hs_inventoryDetour), 100,
                                                              1, &handle, &original);
        if (status != 0)
        {
            setLastError(hosihikari_endstone_hook_last_error());
            return -4;
        }
        g_original.store(original, std::memory_order_release);
        int const commit = hosihikari_endstone_hook_commit(handle);
        if (commit != 0)
        {
            setLastError(hosihikari_endstone_hook_last_error());
            g_original.store(nullptr, std::memory_order_release);
            hosihikari_endstone_hook_unhook(handle, 0);
            return -5;
        }
        g_hook     = handle;
        g_callback = reinterpret_cast<HosihikariInventoryCallback>(callback);
        g_userData = user_data;
        g_accepting.store(true, std::memory_order_release);
        if (hs_traceEnabled())
        {
            hs_trace(std::format("attach raw_target={:x} original={:x}", reinterpret_cast<std::uintptr_t>(target),
                                 reinterpret_cast<std::uintptr_t>(original)));
        }
        return 0;
    }
    catch (...)
    {
        setLastError("unknown native exception");
        return -1;
    }
}

void hosihikari_endstone_inventory_detach() noexcept
{
    try
    {
        void* handle = nullptr;
        {
            std::lock_guard lock{g_stateMutex};
            g_accepting.store(false, std::memory_order_release);
            handle = g_hook;
            g_hook = nullptr;
        }
        if (handle != nullptr)
        {
            hosihikari_endstone_hook_unhook(handle, 1);
        }
        std::unique_lock lock{g_stateMutex};
        g_stateCv.wait_for(lock, std::chrono::seconds(2), [] {
            return g_inflight.load(std::memory_order_acquire) == 0;
        });
        g_callback = nullptr;
        g_userData = nullptr;
        g_original.store(nullptr, std::memory_order_release);
    }
    catch (...)
    {
    }
}

const char* hosihikari_endstone_inventory_last_error() noexcept
{
    return lastError();
}

} // extern "C"
