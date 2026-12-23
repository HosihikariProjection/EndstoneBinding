// Container transaction bridge for the Endstone surface.
//
// Endstone 0.11.16 has no public container transaction event. A detour over the Bedrock
// server's InventoryTransaction::executeFull (pinned RVA from Endstone's symbol table, chained
// in front of Endstone's own funchook detour) reads the container-side actions after a
// successful transaction and reports one event per net stack change.
//
// Coordinates and container type come from the player's open container manager, read through
// the layout derived from the 26.60.14 header supplement. Both the manager's player back-pointer
// and the screen context's player pointer must match the transaction's player before the
// layout is trusted; otherwise the event still fires with has_block = 0 and 0,0,0.
//
// Single owner: attach fails while another callback owns the hook. Detach closes an admission
// gate, removes the hook, then waits (bounded) for in-flight callbacks to drain before clearing
// the callback slot.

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

// The Bedrock headers keep their fields private/protected; read them directly so the shim
// needs no out-of-line Endstone/Bedrock symbols for the field accessors.
#include "bedrock/platform/brstd/associative_adapter.h"

#define private public
#define protected public
#include "bedrock/world/actor/player/player.h"
#include "bedrock/world/inventory/transaction/inventory_transaction.h"
#include "bedrock/world/item/item.h"
#undef protected
#undef private

#include "container_bridge.h"
#include "hook_bridge.h"

using hosihikari::abi::clearLastError;
using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace {

#ifdef _WIN32
constexpr std::uintptr_t hs_executeFullRva = 77385376;
#else
constexpr std::uintptr_t hs_executeFullRva = 211691360;
#endif

// Mirrors ContainerScreenContext from the 26.60.14 header supplement.
struct HsContainerScreenContext {
    ::Player*                                                 player;
    std::int8_t                                               screenContainerType;
    std::variant<std::monostate, ::ActorUniqueID, ::BlockPos> owner;
};
#ifdef _WIN32
static_assert(sizeof(HsContainerScreenContext) == 40, "ContainerScreenContext layout changed");
static_assert(sizeof(::InventoryAction) == 512, "InventoryAction layout changed");
#endif

// BDS 1.26.65 keeps two 8-byte fields (a vtable pointer among them) in front of the action map;
// Endstone 0.11.16's InventoryTransaction header starts at the map instead.
using HsActionMap = std::unordered_map<::InventorySource, std::vector<::InventoryAction>>;
constexpr std::size_t hs_transactionActionsOffset = 0x10;
#ifdef _WIN32
static_assert(sizeof(HsActionMap) == 64, "unordered_map layout changed");
#endif

// Mirrors ContainerManagerModel from the 26.60.14 header supplement. Fields whose exact type
// is not available through Endstone's headers use size-equivalent standard types so the
// compiler computes offsets for the active STL.
struct HsContainerManagerModel {
    void*                                                        vptr;
    void*                                                        containerRefresher;
    std::shared_ptr<void>                                        dynamicContainerTracker;
    std::shared_ptr<void>                                        registryAccess;
    ::Player*                                                    player;
    std::vector<::ItemStack>                                     lastSlots;
    std::int8_t                                                  containerId;
    std::int8_t                                                  containerType;
    void*                                                        containerTypeSubscribers;
    std::unordered_map<void*, std::function<void(void*)>>        callbacks;
    HsContainerScreenContext                                     screen;
    std::unordered_map<void*, void*>                             containers;
    ::Bedrock::PubSub::Publisher<
        void(),
        ::Bedrock::PubSub::ThreadModel::MultiThreaded,
        ::Bedrock::PubSub::ReturnPolicyType::Aggregate>
        publisher;
};

#ifdef _WIN32
static_assert(sizeof(HsContainerManagerModel) == 392, "ContainerManagerModel layout changed");
#endif

static_assert(sizeof(HosihikariContainerEvent) == 120, "HosihikariContainerEvent layout changed");
static_assert(offsetof(HosihikariContainerEvent, player) == 8, "player offset");
static_assert(offsetof(HosihikariContainerEvent, player_name) == 16, "player_name offset");
static_assert(offsetof(HosihikariContainerEvent, player_xuid) == 32, "player_xuid offset");
static_assert(offsetof(HosihikariContainerEvent, world) == 48, "world offset");
static_assert(offsetof(HosihikariContainerEvent, item_type) == 64, "item_type offset");
static_assert(offsetof(HosihikariContainerEvent, container_id) == 80, "container_id offset");
static_assert(offsetof(HosihikariContainerEvent, container_type) == 84, "container_type offset");
static_assert(offsetof(HosihikariContainerEvent, x) == 88, "x offset");
static_assert(offsetof(HosihikariContainerEvent, has_block) == 100, "has_block offset");
static_assert(offsetof(HosihikariContainerEvent, amount) == 104, "amount offset");
static_assert(offsetof(HosihikariContainerEvent, action) == 108, "action offset");
static_assert(offsetof(HosihikariContainerEvent, slot) == 112, "slot offset");

// ---------------------------------------------------------------------------- callback gate

std::mutex                 g_stateMutex;
std::condition_variable    g_stateCv;
std::atomic<bool>          g_accepting{false};
std::atomic<std::uint32_t> g_inflight{0};
HosihikariContainerCallback g_callback = nullptr;
void*                      g_userData = nullptr;
std::atomic<void*>         g_original{nullptr};
void*                      g_hook = nullptr;

struct hs_admission {
    HosihikariContainerCallback callback{nullptr};
    void*                        user_data{nullptr};
    bool                         active{false};

    hs_admission() = default;
    hs_admission(hs_admission const&)            = delete;
    hs_admission& operator=(hs_admission const&) = delete;
    hs_admission(hs_admission&& other) noexcept
        : callback(other.callback), user_data(other.user_data), active(other.active) {
        other.active = false;
    }
    hs_admission& operator=(hs_admission&&) = delete;
    ~hs_admission() {
        if (active) {
            if (g_inflight.fetch_sub(1, std::memory_order_acq_rel) == 1) {
                std::lock_guard lock{g_stateMutex};
                g_stateCv.notify_all();
            }
        }
    }
    explicit operator bool() const noexcept { return active; }
};

hs_admission hs_admit()
{
    hs_admission ticket;
    std::lock_guard lock{g_stateMutex};
    if (!g_accepting.load(std::memory_order_acquire) || g_callback == nullptr) {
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
    char const* value = std::getenv("HOSIHIKARI_CONTAINER_TRACE");
    return value != nullptr && *value != '\0';
}

void hs_trace(std::string const& line)
{
    if (!hs_traceEnabled()) {
        return;
    }
    std::ofstream out("container_trace.log", std::ios::app);
    if (out) {
        out << line << '\n';
    }
}

HosihikariStringView hs_view(std::string const& text)
{
    return HosihikariStringView{text.data(), text.size()};
}

// ---------------------------------------------------------------------------- game readers

std::string hs_worldName(::Player const& player)
{
    auto const dim = player.dimension_.unwrap();
    if (!dim) {
        return {};
    }
    return dim->name_;
}

bool hs_stackPresent(::ItemStackBase const& stack)
{
    return stack.valid_deprecated_ && stack.count_ > 0 &&
           (stack.item_.get() != nullptr || stack.block_ != nullptr);
}

std::string hs_itemTypeName(::ItemStackBase const& stack)
{
    ::Item const* item = stack.item_.get();
    if (item == nullptr) {
        return {};
    }
    std::string raw = item->raw_name_id_.str_;
    if (raw.size() >= 5 && raw.compare(raw.size() - 5, 5, ".tile") == 0) {
        raw.resize(raw.size() - 5);
    }
    if (item->namespace_.empty()) {
        return raw;
    }
    return item->namespace_ + ":" + raw;
}

HsActionMap const& hs_actionsOf(::InventoryTransaction const& transaction)
{
    return *reinterpret_cast<HsActionMap const*>(
        reinterpret_cast<std::uint8_t const*>(&transaction) + hs_transactionActionsOffset);
}

void hs_traceTransaction(::InventoryTransaction const& transaction)
{
    auto const& entries = hs_actionsOf(transaction);
    hs_trace(std::format("txn sources={}", entries.size()));
    for (auto const& entry : entries) {
        auto const& source  = entry.first;
        auto const& actions = entry.second;
        hs_trace(std::format("txn source cid={} type={} flags={} actions={}",
            static_cast<int>(source.getContainerId()), static_cast<int>(source.getType()),
            static_cast<int>(source.getFlags()), actions.size()));
        for (auto const& action : actions) {
            auto const& from    = action.getFromItem();
            auto const& to      = action.getToItem();
            bool const  hasFrom = hs_stackPresent(from);
            bool const  hasTo   = hs_stackPresent(to);
            hs_trace(std::format("txn action slot={} from='{}' x{} to='{}' x{}",
                action.getSlot(), hasFrom ? hs_itemTypeName(from) : std::string{},
                hasFrom ? static_cast<int>(from.count_) : 0, hasTo ? hs_itemTypeName(to) : std::string{},
                hasTo ? static_cast<int>(to.count_) : 0));
        }
    }
}

bool hs_isPlayerOnlyContainer(int id)
{
    switch (id) {
    case -1:  // CONTAINER_ID_NONE
    case 0:   // CONTAINER_ID_INVENTORY
    case 119: // CONTAINER_ID_OFFHAND
    case 120: // CONTAINER_ID_ARMOR
    case 122: // CONTAINER_ID_SELECTION_SLOTS
    case 124: // CONTAINER_ID_PLAYER_ONLY_UI
    case 125: // CONTAINER_ID_REGISTRY
        return true;
    default:
        return false;
    }
}

struct hs_open_container {
    bool valid          = false;
    int  containerId    = -1;
    int  containerType  = -1;
    int  x              = 0;
    int  y              = 0;
    int  z              = 0;
    bool hasBlock       = false;
};

hs_open_container hs_readOpenContainer(::Player const& player)
{
    hs_open_container result;
    auto const* raw = player.container_manager_.get();
    if (hs_traceEnabled()) {
        hs_trace(std::format("open raw={:x} player={:x}", reinterpret_cast<std::uintptr_t>(raw),
            reinterpret_cast<std::uintptr_t>(&player)));
    }
    if (raw == nullptr) {
        return result;
    }
    auto const* manager = reinterpret_cast<HsContainerManagerModel const*>(raw);
    if (hs_traceEnabled()) {
        hs_trace(std::format("manager player={:x} match={} id={} type={} screen_player={:x} screen_match={} owner_index={}",
            reinterpret_cast<std::uintptr_t>(manager->player), manager->player == &player,
            static_cast<int>(manager->containerId), static_cast<int>(manager->containerType),
            reinterpret_cast<std::uintptr_t>(manager->screen.player), manager->screen.player == &player,
            static_cast<int>(manager->screen.owner.index())));
        auto const* words = reinterpret_cast<std::uint64_t const*>(raw);
        for (std::size_t row = 0; row < 32; row += 8) {
            std::string line = std::format("manager+{:03x}:", row * 8);
            for (std::size_t col = 0; col < 8; ++col) {
                line += std::format(" {:016x}", words[row + col]);
            }
            hs_trace(line);
        }
    }
    if (manager->player != &player) {
        return result;
    }
    result.valid         = true;
    result.containerId   = static_cast<int>(manager->containerId);
    result.containerType = static_cast<int>(manager->containerType);
    if (manager->screen.player == &player) {
        if (auto const* pos = std::get_if<::BlockPos>(&manager->screen.owner)) {
            result.hasBlock = true;
            result.x        = pos->x;
            result.y        = pos->y;
            result.z        = pos->z;
        }
    }
    return result;
}

// ---------------------------------------------------------------------------- publishing

void hs_emit(
    HosihikariContainerEvent&   event,
    std::string const&          itemType,
    int                         amount,
    int                         action
)
{
    event.item_type = hs_view(itemType);
    event.amount    = amount;
    event.action    = action;
    auto ticket     = hs_admit();
    if (hs_traceEnabled()) {
        hs_trace(std::format("emit item={} amount={} action={} admitted={}", itemType, amount, action, ticket.active));
    }
    if (!ticket) {
        return;
    }
    try {
        ticket.callback(ticket.user_data, &event);
    } catch (...) {
    }
}

void hs_publishTransaction(::InventoryTransaction const& transaction, ::Player const& player)
{
    thread_local int s_depth = 0;
    struct gate_guard {
        gate_guard() { ++s_depth; }
        ~gate_guard() { --s_depth; }
    };
    if (s_depth > 0) {
        return;
    }
    gate_guard const guard;

    auto const open = hs_readOpenContainer(player);

    std::string const name = player.name_;
    std::string const xuid = player.getXuid();
    std::string const world = hs_worldName(player);
    if (hs_traceEnabled()) {
        hs_trace(std::format("publish player={} xuid={} world={} open_valid={} open_id={} open_type={} has_block={} pos={},{},{} sources={}",
            name, xuid, world, open.valid, open.containerId, open.containerType, open.hasBlock, open.x, open.y, open.z,
            hs_actionsOf(transaction).size()));
    }

    HosihikariContainerEvent base{};
    base.size           = sizeof(HosihikariContainerEvent);
    base.version        = hs_container_event_version;
    base.player         = const_cast<::Player*>(&player);
    base.player_name    = hs_view(name);
    base.player_xuid    = hs_view(xuid);
    base.world          = hs_view(world);
    base.container_type = open.containerType;

    for (auto const& entry : hs_actionsOf(transaction)) {
        auto const& source  = entry.first;
        auto const& actions = entry.second;
        int const   cid     = static_cast<int>(source.getContainerId());
        bool const  trace   = hs_traceEnabled();
        if (trace) {
            hs_trace(std::format("source cid={} type={} actions={} player_only={}", cid,
                static_cast<int>(source.getType()), actions.size(), hs_isPlayerOnlyContainer(cid)));
        }
        if (hs_isPlayerOnlyContainer(cid)) {
            continue;
        }
        if (open.valid) {
            if (cid != open.containerId) {
                if (trace) {
                    hs_trace(std::format("source skipped cid={} != open_id={}", cid, open.containerId));
                }
                continue;
            }
        } else if (source.getType() != ::InventorySourceType::ContainerInventory) {
            if (trace) {
                hs_trace("source skipped non-container-inventory");
            }
            continue;
        }

        for (auto const& action : actions) {
            ::ItemStackBase const& from = action.getFromItem();
            ::ItemStackBase const& to   = action.getToItem();
            std::uint32_t const    rawSlot = action.getSlot();
            int const              slot =
                rawSlot <= static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
                    ? static_cast<int>(rawSlot)
                    : -1;
            bool const             hasFrom = hs_stackPresent(from);
            bool const             hasTo   = hs_stackPresent(to);

            std::string const fromType  = hasFrom ? hs_itemTypeName(from) : std::string{};
            std::string const toType    = hasTo ? hs_itemTypeName(to) : std::string{};
            int const         fromCount = hasFrom ? static_cast<int>(from.count_) : 0;
            int const         toCount   = hasTo ? static_cast<int>(to.count_) : 0;
            if (trace) {
                hs_trace(std::format("action from='{}' x{} to='{}' x{}", fromType, fromCount, toType, toCount));
            }

            auto emit = [&](std::string const& type, int amount, int actionKind) {
                if (type.empty() || amount <= 0) {
                    return;
                }
                HosihikariContainerEvent event = base;
                event.container_id             = cid;
                event.has_block                = open.hasBlock ? 1 : 0;
                event.x                        = open.hasBlock ? open.x : 0;
                event.y                        = open.hasBlock ? open.y : 0;
                event.z                        = open.hasBlock ? open.z : 0;
                event.slot                     = slot;
                hs_emit(event, type, amount, actionKind);
            };

            if (hasFrom && hasTo) {
                if (fromType == toType) {
                    int const delta = toCount - fromCount;
                    if (delta > 0) {
                        emit(toType, delta, hs_container_added);
                    } else if (delta < 0) {
                        emit(fromType, -delta, hs_container_removed);
                    }
                } else {
                    emit(fromType, fromCount, hs_container_removed);
                    emit(toType, toCount, hs_container_added);
                }
            } else if (hasTo) {
                emit(toType, toCount, hs_container_added);
            } else if (hasFrom) {
                emit(fromType, fromCount, hs_container_removed);
            }
        }
    }
}

// ---------------------------------------------------------------------------- detour

std::int32_t hs_executeFullDetour(void* self, ::Player* player, bool isSenderAuthority) noexcept
{
    using Fn = std::int32_t (*)(void*, ::Player*, bool);
    auto const original = g_original.load(std::memory_order_acquire);
    if (original == nullptr) {
        return 0;
    }
    std::int32_t result = 0;
    try {
        result = reinterpret_cast<Fn>(original)(self, player, isSenderAuthority);
    } catch (...) {
        return 0;
    }
    if (result == static_cast<std::int32_t>(::InventoryTransactionError::NoError) && self != nullptr &&
        player != nullptr) {
        try {
            hs_publishTransaction(*static_cast<::InventoryTransaction const*>(self), *player);
        } catch (...) {
            if (hs_traceEnabled()) {
                hs_trace("publish threw");
            }
        }
    } else if (hs_traceEnabled()) {
        hs_trace(std::format("executeFull result={} self={:x} player={:x}", result,
            reinterpret_cast<std::uintptr_t>(self), reinterpret_cast<std::uintptr_t>(player)));
        if (self != nullptr && player != nullptr) {
            try {
                auto const open = hs_readOpenContainer(*player);
                hs_trace(std::format("failed open_valid={} open_id={} open_type={} has_block={} pos={},{},{}",
                    open.valid, open.containerId, open.containerType, open.hasBlock, open.x, open.y, open.z));
                hs_traceTransaction(*static_cast<::InventoryTransaction const*>(self));
            } catch (...) {
                hs_trace("failed txn trace threw");
            }
        }
    }
    return result;
}

}  // namespace

extern "C" {

int hosihikari_endstone_container_attach(void* callback, void* user_data) noexcept
{
    clearLastError();
    if (callback == nullptr) {
        setLastError("the callback is null");
        return -1;
    }
    try {
        std::lock_guard lock{g_stateMutex};
        if (g_accepting.load(std::memory_order_acquire)) {
            if (g_callback == reinterpret_cast<HosihikariContainerCallback>(callback) &&
                g_userData == user_data) {
                return 0;
            }
            setLastError("another callback already owns the container bridge");
            return -2;
        }
        if (g_hook != nullptr) {
            setLastError("a previous container hook is still installed");
            return -2;
        }
        void* base = hosihikari_endstone_module_base();
        if (base == nullptr) {
            setLastError("the module base is unavailable");
            return -3;
        }
        void* target   = static_cast<char*>(base) + hs_executeFullRva;
        void* handle   = nullptr;
        void* original = nullptr;
        int const status = hosihikari_endstone_hook_prepare(
            target,
            reinterpret_cast<void*>(&hs_executeFullDetour),
            100,
            1,
            &handle,
            &original
        );
        if (status != 0) {
            setLastError(hosihikari_endstone_hook_last_error());
            return -4;
        }
        g_original.store(original, std::memory_order_release);
        int const commit = hosihikari_endstone_hook_commit(handle);
        if (commit != 0) {
            setLastError(hosihikari_endstone_hook_last_error());
            g_original.store(nullptr, std::memory_order_release);
            hosihikari_endstone_hook_unhook(handle, 0);
            return -5;
        }
        g_hook      = handle;
        g_callback  = reinterpret_cast<HosihikariContainerCallback>(callback);
        g_userData  = user_data;
        g_accepting.store(true, std::memory_order_release);
        if (hs_traceEnabled()) {
            hs_trace(std::format("attach raw_target={:x} original={:x}", reinterpret_cast<std::uintptr_t>(target),
                reinterpret_cast<std::uintptr_t>(original)));
        }
        return 0;
    } catch (...) {
        setLastError("unknown native exception");
        return -1;
    }
}

void hosihikari_endstone_container_detach() noexcept
{
    try {
        void* handle = nullptr;
        {
            std::lock_guard lock{g_stateMutex};
            g_accepting.store(false, std::memory_order_release);
            handle = g_hook;
            g_hook = nullptr;
        }
        if (handle != nullptr) {
            hosihikari_endstone_hook_unhook(handle, 1);
        }
        std::unique_lock lock{g_stateMutex};
        g_stateCv.wait_for(lock, std::chrono::seconds(2), [] {
            return g_inflight.load(std::memory_order_acquire) == 0;
        });
        g_callback = nullptr;
        g_userData = nullptr;
        g_original.store(nullptr, std::memory_order_release);
    } catch (...) {
    }
}

const char* hosihikari_endstone_container_last_error() noexcept
{
    return lastError();
}

}  // extern "C"
