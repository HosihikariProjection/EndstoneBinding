// Container transaction bridge for the Endstone surface.
//
// Endstone 0.11.15 has no public container transaction event. A detour over the Bedrock
// server's InventoryTransaction::executeFull (pinned BDS 1.26.60 RVAs, chained in front of
// Endstone's own funchook detour when 0.11.16 installed one) reports the container-side actions
// before the transaction runs (version 4, one transaction record) and, after a successful
// execution, one version 3 record per net stack change. The version 4 callback may cancel the
// whole transaction or rewrite individual change quantities before the original function runs.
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
#include "bedrock/nbt/compound_tag.h"
#include "bedrock/world/actor/player/player.h"
#include "bedrock/world/inventory/transaction/inventory_transaction.h"
#include "bedrock/world/item/item.h"
#undef protected
#undef private

#include "container_bridge.h"
#include "hook_bridge.h"
#include "item_meta.h"

using hosihikari::abi::clearLastError;
using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace {

// InventoryTransaction::executeFull from BDS 1.26.60 (Endstone 0.11.15) and BDS 1.26.65
// (Endstone 0.11.16). On Windows the two RVAs are told apart by the shared function prologue,
// so a shim built against the 0.11.15 headers still attaches correctly to either server.
#ifdef _WIN32
constexpr std::uintptr_t hs_executeFullRva12660 = 77380752;
constexpr std::uintptr_t hs_executeFullRva12665 = 77385376;
#else
constexpr std::uintptr_t hs_executeFullRva12660 = 211688816;
constexpr std::uintptr_t hs_executeFullRva12665 = 211691360;
#endif

#ifdef _WIN32
constexpr unsigned char hs_executeFullPrologue[] = {
    0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56,
    0x57, 0x53, 0x48, 0x81, 0xec, 0x28, 0x01, 0x00, 0x00,
};
#endif

std::uintptr_t hs_executeFullRva(void* base)
{
#ifdef _WIN32
    auto const matches = [base](std::uintptr_t rva) {
        auto const* bytes = static_cast<unsigned char const*>(base) + rva;
        return std::memcmp(bytes, hs_executeFullPrologue, sizeof(hs_executeFullPrologue)) == 0;
    };
    if (matches(hs_executeFullRva12665) && !matches(hs_executeFullRva12660)) {
        return hs_executeFullRva12665;
    }
#else
    (void)base;
#endif
    return hs_executeFullRva12660;
}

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

// BDS 1.26.60 and 1.26.65 keep two 8-byte fields (a vtable pointer among them) in front of the
// action map; Endstone 0.11.15/0.11.16's InventoryTransaction header starts at the map instead.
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

static_assert(sizeof(HosihikariContainerEvent) == 160, "HosihikariContainerEvent layout changed");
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
static_assert(offsetof(HosihikariContainerEvent, player_slot) == 116, "player_slot offset");
static_assert(offsetof(HosihikariContainerEvent, item_data) == 120, "item_data offset");
static_assert(offsetof(HosihikariContainerEvent, item_display_name) == 128, "item_display_name offset");
static_assert(offsetof(HosihikariContainerEvent, item_lore) == 144, "item_lore offset");

static_assert(sizeof(HosihikariContainerTransactionChange) == 80, "HosihikariContainerTransactionChange layout changed");
static_assert(offsetof(HosihikariContainerTransactionChange, slot) == 0, "change slot offset");
static_assert(offsetof(HosihikariContainerTransactionChange, player_slot) == 4, "change player_slot offset");
static_assert(offsetof(HosihikariContainerTransactionChange, amount) == 8, "change amount offset");
static_assert(offsetof(HosihikariContainerTransactionChange, action) == 12, "change action offset");
static_assert(offsetof(HosihikariContainerTransactionChange, item_data) == 16, "change item_data offset");
static_assert(offsetof(HosihikariContainerTransactionChange, write_amount) == 20, "change write_amount offset");
static_assert(offsetof(HosihikariContainerTransactionChange, reserved) == 24, "change reserved offset");
static_assert(offsetof(HosihikariContainerTransactionChange, pad) == 28, "change pad offset");
static_assert(offsetof(HosihikariContainerTransactionChange, item_type) == 32, "change item_type offset");
static_assert(offsetof(HosihikariContainerTransactionChange, item_display_name) == 48, "change display offset");
static_assert(offsetof(HosihikariContainerTransactionChange, item_lore) == 64, "change lore offset");
static_assert(sizeof(HosihikariContainerTransactionEvent) == 104, "HosihikariContainerTransactionEvent layout changed");
static_assert(offsetof(HosihikariContainerTransactionEvent, size) == 0, "transaction size offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, version) == 4, "transaction version offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, player) == 8, "transaction player offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, player_name) == 16, "transaction player_name offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, player_xuid) == 32, "transaction player_xuid offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, world) == 48, "transaction world offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, x) == 64, "transaction x offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, has_block) == 76, "transaction has_block offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, container_id) == 80, "transaction container_id offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, container_type) == 84, "transaction container_type offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, change_count) == 88, "transaction change_count offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, cancel) == 92, "transaction cancel offset");
static_assert(offsetof(HosihikariContainerTransactionEvent, changes) == 96, "transaction changes offset");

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
    return hosihikari::shim::stackPresent(stack);
}

std::string hs_itemTypeName(::ItemStackBase const& stack)
{
    return hosihikari::shim::itemTypeName(stack);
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
    int                         action,
    int                         data,
    int                         playerSlot,
    std::string const&          displayName,
    std::string const&          loreJson
)
{
    event.item_type         = hs_view(itemType);
    event.amount            = amount;
    event.action            = action;
    event.player_slot       = playerSlot;
    event.item_data         = data;
    event.item_display_name = hs_view(displayName);
    event.item_lore         = hs_view(loreJson);
    auto ticket             = hs_admit();
    if (hs_traceEnabled()) {
        hs_trace(std::format("emit item={} amount={} action={} slot={} player_slot={} data={} name='{}' lore='{}' admitted={}",
            itemType, amount, action, event.slot, playerSlot, data, displayName, loreJson, ticket.active));
    }
    if (!ticket) {
        return;
    }
    try {
        ticket.callback(ticket.user_data, &event);
    } catch (...) {
    }
}

int hs_actionSlot(::InventoryAction const& action)
{
    std::uint32_t const rawSlot = action.getSlot();
    return rawSlot <= static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
               ? static_cast<int>(rawSlot)
               : -1;
}

int hs_oppositeAction(int action)
{
    return action == hs_container_added ? hs_container_removed : hs_container_added;
}

template <typename Fn>
void hs_visitActionChanges(::InventoryAction const& action, Fn&& visit)
{
    ::ItemStackBase const& from      = action.getFromItem();
    ::ItemStackBase const& to        = action.getToItem();
    bool const             hasFrom   = hs_stackPresent(from);
    bool const             hasTo     = hs_stackPresent(to);
    std::string const      fromType  = hasFrom ? hs_itemTypeName(from) : std::string{};
    std::string const      toType    = hasTo ? hs_itemTypeName(to) : std::string{};
    int const              fromCount = hasFrom ? hosihikari::shim::itemCount(from) : 0;
    int const              toCount   = hasTo ? hosihikari::shim::itemCount(to) : 0;

    if (hasFrom && hasTo) {
        if (fromType == toType) {
            int const delta = toCount - fromCount;
            if (delta > 0) {
                visit(hs_container_added, to, delta);
            } else if (delta < 0) {
                visit(hs_container_removed, from, -delta);
            }
        } else {
            visit(hs_container_removed, from, fromCount);
            visit(hs_container_added, to, toCount);
        }
    } else if (hasTo) {
        visit(hs_container_added, to, toCount);
    } else if (hasFrom) {
        visit(hs_container_removed, from, fromCount);
    }
}

struct hs_player_change {
    int                 action;
    std::string         type;
    int                 data;
    int                 amount;
    int                 slot;
    ::InventoryAction*  source_action;
    int                 source_kind;
};

struct hs_pair_result {
    int slot;
    int index;
};

hs_pair_result hs_pairPlayer(
    std::vector<hs_player_change> const& changes,
    std::string const&                   type,
    int                                  data,
    int                                  action,
    int                                  amount
)
{
    std::vector<int> exactIndices;
    std::vector<int> allIndices;
    for (std::size_t i = 0; i < changes.size(); ++i) {
        auto const& change = changes[i];
        if (change.action != action || change.data != data || change.type != type) {
            continue;
        }
        allIndices.push_back(static_cast<int>(i));
        if (change.amount == amount) {
            exactIndices.push_back(static_cast<int>(i));
        }
    }
    auto const uniqueSlot = [&](std::vector<int> const& indices) -> int {
        if (indices.empty()) {
            return -1;
        }
        int const first = changes[static_cast<std::size_t>(indices.front())].slot;
        for (int const index : indices) {
            if (changes[static_cast<std::size_t>(index)].slot != first) {
                return -1;
            }
        }
        return first;
    };
    if (!exactIndices.empty()) {
        return {uniqueSlot(exactIndices), exactIndices.size() == 1 ? exactIndices.front() : -1};
    }
    return {uniqueSlot(allIndices), allIndices.size() == 1 ? allIndices.front() : -1};
}

struct hs_change_entry {
    int                 action;
    std::string         type;
    int                 data;
    int                 amount;
    int                 slot;
    int                 player_slot;
    int                 container_id;
    std::string         display_name;
    std::string         lore_json;
    ::InventoryAction*  container_action;
    ::InventoryAction*  paired_player_action;
    int                 paired_player_kind;
};

struct hs_collected_transaction {
    std::string                    name;
    std::string                    xuid;
    std::string                    world;
    hs_open_container              open;
    std::vector<hs_change_entry>   changes;
};

hs_collected_transaction hs_collect(::InventoryTransaction const& transaction, ::Player const& player)
{
    hs_collected_transaction collected;
    collected.open  = hs_readOpenContainer(player);
    collected.name  = player.name_;
    collected.xuid  = player.getXuid();
    collected.world = hs_worldName(player);
    if (hs_traceEnabled()) {
        hs_trace(std::format("publish player={} xuid={} world={} open_valid={} open_id={} open_type={} has_block={} pos={},{},{} sources={}",
            collected.name, collected.xuid, collected.world, collected.open.valid, collected.open.containerId,
            collected.open.containerType, collected.open.hasBlock, collected.open.x, collected.open.y, collected.open.z,
            hs_actionsOf(transaction).size()));
    }

    std::vector<hs_player_change> playerChanges;
    for (auto const& entry : hs_actionsOf(transaction)) {
        int const cid = static_cast<int>(entry.first.getContainerId());
        if (cid == -1 || !hs_isPlayerOnlyContainer(cid)) {
            continue;
        }
        for (auto const& action : entry.second) {
            int const             playerSlot = hs_actionSlot(action);
            ::InventoryAction*    actionPtr  = const_cast<::InventoryAction*>(&action);
            hs_visitActionChanges(action, [&](int kind, ::ItemStackBase const& stack, int amount) {
                if (amount <= 0) {
                    return;
                }
                playerChanges.push_back(hs_player_change{
                    hs_oppositeAction(kind),
                    hs_itemTypeName(stack),
                    hosihikari::shim::itemData(stack),
                    amount,
                    playerSlot,
                    actionPtr,
                    kind,
                });
            });
        }
    }
    if (hs_traceEnabled()) {
        for (auto const& change : playerChanges) {
            hs_trace(std::format("player_change action={} slot={} item={} data={} amount={}", change.action,
                change.slot, change.type, change.data, change.amount));
        }
    }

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
        if (collected.open.valid) {
            if (cid != collected.open.containerId) {
                if (trace) {
                    hs_trace(std::format("source skipped cid={} != open_id={}", cid, collected.open.containerId));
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
            ::ItemStackBase const& from    = action.getFromItem();
            ::ItemStackBase const& to      = action.getToItem();
            int const              slot    = hs_actionSlot(action);
            bool const             hasFrom = hs_stackPresent(from);
            bool const             hasTo   = hs_stackPresent(to);

            std::string const fromType  = hasFrom ? hs_itemTypeName(from) : std::string{};
            std::string const toType    = hasTo ? hs_itemTypeName(to) : std::string{};
            int const         fromCount = hasFrom ? static_cast<int>(from.count_) : 0;
            int const         toCount   = hasTo ? static_cast<int>(to.count_) : 0;
            if (trace) {
                hs_trace(std::format("action from='{}' x{} to='{}' x{}", fromType, fromCount, toType, toCount));
            }

            ::InventoryAction* actionPtr = const_cast<::InventoryAction*>(&action);
            hs_visitActionChanges(action, [&](int kind, ::ItemStackBase const& moved, int movedAmount) {
                if (movedAmount <= 0) {
                    return;
                }
                std::string const type = hs_itemTypeName(moved);
                if (type.empty()) {
                    return;
                }
                auto const meta = hosihikari::shim::readItemMeta(moved);
                auto const pair = hs_pairPlayer(playerChanges, type, meta.data, kind, movedAmount);
                hs_change_entry change;
                change.action               = kind;
                change.type                 = type;
                change.data                 = meta.data;
                change.amount               = movedAmount;
                change.slot                 = slot;
                change.player_slot          = pair.slot;
                change.container_id         = cid;
                change.display_name         = meta.displayName;
                change.lore_json            = meta.loreJson;
                change.container_action     = actionPtr;
                change.paired_player_action =
                    pair.index >= 0 ? playerChanges[static_cast<std::size_t>(pair.index)].source_action : nullptr;
                change.paired_player_kind =
                    pair.index >= 0 ? playerChanges[static_cast<std::size_t>(pair.index)].source_kind : -1;
                collected.changes.push_back(std::move(change));
            });
        }
    }
    return collected;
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

    auto collected = hs_collect(transaction, player);
    HosihikariContainerEvent base{};
    base.size           = sizeof(HosihikariContainerEvent);
    base.version        = hs_container_event_version;
    base.player         = const_cast<::Player*>(&player);
    base.player_name    = hs_view(collected.name);
    base.player_xuid    = hs_view(collected.xuid);
    base.world          = hs_view(collected.world);
    base.container_type = collected.open.containerType;

    for (auto const& change : collected.changes) {
        HosihikariContainerEvent event = base;
        event.container_id             = change.container_id;
        event.has_block                = collected.open.hasBlock ? 1 : 0;
        event.x                        = collected.open.hasBlock ? collected.open.x : 0;
        event.y                        = collected.open.hasBlock ? collected.open.y : 0;
        event.z                        = collected.open.hasBlock ? collected.open.z : 0;
        event.slot                     = change.slot;
        hs_emit(event, change.type, change.amount, change.action, change.data, change.player_slot,
            change.display_name, change.lore_json);
    }
}

// ---------------------------------------------------------------------------- version 4 write-back

enum class hs_rewrite_mode {
    set_to_count,
    clear_to,
    rebuild_to,
};

struct hs_action_rewrite_plan {
    ::InventoryAction* action    = nullptr;
    hs_rewrite_mode    mode      = hs_rewrite_mode::set_to_count;
    int                new_count = 0;
    std::string        type;
    int                aux       = 0;
};

std::optional<hs_action_rewrite_plan> hs_planRewrite(
    ::InventoryAction* action,
    int                expectedKind,
    std::string const& expectedType,
    int                expectedData,
    int                expectedAmount,
    int                writeAmount,
    std::string&       reason
)
{
    if (action == nullptr) {
        reason = "action missing";
        return std::nullopt;
    }
    ::ItemStackBase const& from    = action->from_item_;
    ::ItemStackBase const& to      = action->to_item_;
    bool const             hasFrom = hs_stackPresent(from);
    bool const             hasTo   = hs_stackPresent(to);
    int const              fCount  = hasFrom ? static_cast<int>(from.count_) : 0;
    int const              tCount  = hasTo ? static_cast<int>(to.count_) : 0;
    std::string const      fType   = hasFrom ? hs_itemTypeName(from) : std::string{};
    std::string const      tType   = hasTo ? hs_itemTypeName(to) : std::string{};

    if (!hasFrom && !hasTo) {
        reason = "action empty";
        return std::nullopt;
    }

    int                     movedKind  = -1;
    int                     movedAmount = 0;
    std::string             movedType;
    int                     movedData = 0;
    hs_rewrite_mode         mode       = hs_rewrite_mode::set_to_count;
    int                     newCount   = 0;

    if (hasFrom && hasTo && fType == tType) {
        if (tCount > fCount) {
            movedKind   = 0;
            movedAmount = tCount - fCount;
            movedType   = tType;
            movedData   = hosihikari::shim::itemData(to);
            if (writeAmount < 1 || writeAmount > 255 - fCount) {
                reason = "write amount overflows stack";
                return std::nullopt;
            }
            mode     = hs_rewrite_mode::set_to_count;
            newCount = fCount + writeAmount;
        } else if (fCount > tCount) {
            movedKind   = 1;
            movedAmount = fCount - tCount;
            movedType   = fType;
            movedData   = hosihikari::shim::itemData(from);
            if (writeAmount < 1 || writeAmount > fCount) {
                reason = "write amount exceeds available";
                return std::nullopt;
            }
            newCount = fCount - writeAmount;
            mode     = newCount == 0 ? hs_rewrite_mode::clear_to : hs_rewrite_mode::set_to_count;
        } else {
            reason = "action has no net change";
            return std::nullopt;
        }
    } else if (hasFrom && hasTo) {
        reason = "replace action unsupported";
        return std::nullopt;
    } else if (hasTo) {
        movedKind   = 0;
        movedAmount = tCount;
        movedType   = tType;
        movedData   = hosihikari::shim::itemData(to);
        if (writeAmount < 1 || writeAmount > 255) {
            reason = "write amount overflows stack";
            return std::nullopt;
        }
        mode     = hs_rewrite_mode::set_to_count;
        newCount = writeAmount;
    } else {
        movedKind   = 1;
        movedAmount = fCount;
        movedType   = fType;
        movedData   = hosihikari::shim::itemData(from);
        if (writeAmount < 1 || writeAmount > fCount) {
            reason = "write amount exceeds available";
            return std::nullopt;
        }
        newCount = fCount - writeAmount;
        if (newCount == 0) {
            mode = hs_rewrite_mode::clear_to;
        } else {
            mode = hs_rewrite_mode::rebuild_to;
        }
    }

    if (expectedKind != movedKind || expectedType != movedType || expectedData != movedData ||
        expectedAmount != movedAmount) {
        reason = "action change mismatch";
        return std::nullopt;
    }

    hs_action_rewrite_plan plan;
    plan.action    = action;
    plan.mode      = mode;
    plan.new_count = newCount;
    plan.type      = movedType;
    plan.aux       = movedData;
    return plan;
}

void hs_commitRewrite(hs_action_rewrite_plan const& plan)
{
    auto& to   = plan.action->to_item_;
    auto& from = plan.action->from_item_;
    if (plan.mode == hs_rewrite_mode::set_to_count) {
        to.count_ = static_cast<std::uint8_t>(plan.new_count);
        return;
    }
    if (plan.mode == hs_rewrite_mode::clear_to) {
        to.setNull(std::nullopt);
        return;
    }
    to.reinit(std::string_view{plan.type}, plan.new_count, plan.aux);
    to.user_data_.reset();
    if (from.user_data_) {
        auto copy = from.user_data_->copy();
        if (copy) {
            to.user_data_.reset(static_cast<::CompoundTag*>(copy.release()));
        }
    }
}

void hs_applyWrite(
    hs_change_entry const&                   change,
    std::size_t                              index,
    int                                      writeAmount,
    std::set<::InventoryAction const*>&      touched
)
{
    bool const trace = hs_traceEnabled();
    if (change.container_action == nullptr || change.paired_player_action == nullptr) {
        if (trace) {
            hs_trace(std::format("v4 rewrite ignored index={} reason=player pair not unique", index));
        }
        return;
    }
    if (change.container_action == change.paired_player_action) {
        if (trace) {
            hs_trace(std::format("v4 rewrite ignored index={} reason=container and player action are the same", index));
        }
        return;
    }
    if (touched.contains(change.container_action) || touched.contains(change.paired_player_action)) {
        if (trace) {
            hs_trace(std::format("v4 rewrite ignored index={} reason=action already rewritten", index));
        }
        return;
    }

    std::string containerReason;
    auto const containerPlan = hs_planRewrite(change.container_action, change.action, change.type, change.data,
        change.amount, writeAmount, containerReason);
    if (!containerPlan) {
        if (trace) {
            hs_trace(std::format("v4 rewrite ignored index={} slot={} reason=container {}", index, change.slot,
                containerReason));
        }
        return;
    }
    std::string playerReason;
    auto const playerPlan = hs_planRewrite(change.paired_player_action, change.paired_player_kind, change.type,
        change.data, change.amount, writeAmount, playerReason);
    if (!playerPlan) {
        if (trace) {
            hs_trace(std::format("v4 rewrite ignored index={} slot={} player_slot={} reason=player {}",
                index, change.slot, change.player_slot, playerReason));
        }
        return;
    }
    hs_commitRewrite(*containerPlan);
    hs_commitRewrite(*playerPlan);
    touched.insert(change.container_action);
    touched.insert(change.paired_player_action);
    if (trace) {
        hs_trace(std::format("v4 rewrite index={} slot={} player_slot={} action={} amount={} -> {}", index,
            change.slot, change.player_slot, change.action, change.amount, writeAmount));
    }
}

bool hs_preTransaction(::InventoryTransaction& transaction, ::Player& player)
{
    auto collected = hs_collect(transaction, player);
    if (collected.changes.empty()) {
        return false;
    }

    std::vector<HosihikariContainerTransactionChange> native;
    native.reserve(collected.changes.size());
    for (auto const& change : collected.changes) {
        HosihikariContainerTransactionChange item{};
        item.slot              = change.slot;
        item.player_slot       = change.player_slot;
        item.amount            = change.amount;
        item.action            = change.action;
        item.item_data         = change.data;
        item.write_amount      = change.amount;
        item.reserved          = 0;
        item.pad               = 0;
        item.item_type         = hs_view(change.type);
        item.item_display_name = hs_view(change.display_name);
        item.item_lore         = hs_view(change.lore_json);
        native.push_back(item);
    }

    HosihikariContainerTransactionEvent event{};
    event.size           = sizeof(HosihikariContainerTransactionEvent);
    event.version        = hs_container_transaction_event_version;
    event.player         = &player;
    event.player_name    = hs_view(collected.name);
    event.player_xuid    = hs_view(collected.xuid);
    event.world          = hs_view(collected.world);
    event.x              = collected.open.hasBlock ? collected.open.x : 0;
    event.y              = collected.open.hasBlock ? collected.open.y : 0;
    event.z              = collected.open.hasBlock ? collected.open.z : 0;
    event.has_block      = collected.open.hasBlock ? 1 : 0;
    event.container_id   = collected.changes.front().container_id;
    event.container_type = collected.open.containerType;
    event.change_count   = static_cast<std::uint32_t>(native.size());
    event.cancel         = 0;
    event.changes        = native.data();

    if (hs_traceEnabled()) {
        hs_trace(std::format("v4 pre player={} changes={} container_id={} container_type={} has_block={} pos={},{},{}",
            collected.name, native.size(), event.container_id, event.container_type, event.has_block, event.x,
            event.y, event.z));
        for (std::size_t i = 0; i < native.size(); ++i) {
            auto const& item = native[i];
            hs_trace(std::format("v4 change index={} slot={} player_slot={} action={} amount={} item={} data={} name='{}' lore='{}'",
                i, item.slot, item.player_slot, item.action, item.amount, collected.changes[i].type, item.item_data,
                collected.changes[i].display_name, collected.changes[i].lore_json));
        }
    }

    {
        auto ticket = hs_admit();
        if (ticket) {
            try {
                ticket.callback(ticket.user_data,
                    reinterpret_cast<HosihikariContainerEvent*>(&event));
            } catch (...) {
                if (hs_traceEnabled()) {
                    hs_trace("v4 callback threw");
                }
                event.cancel = 0;
                for (auto& item : native) {
                    item.write_amount = item.amount;
                }
            }
        }
    }

    if (event.cancel != 0) {
        if (hs_traceEnabled()) {
            hs_trace(std::format("v4 cancel player={} changes={}", collected.name, native.size()));
        }
        return true;
    }

    std::set<::InventoryAction const*> touched;
    for (std::size_t i = 0; i < native.size(); ++i) {
        int const writeAmount = native[i].write_amount;
        if (writeAmount >= 1 && writeAmount != collected.changes[i].amount) {
            hs_applyWrite(collected.changes[i], i, writeAmount, touched);
        }
    }
    return false;
}

// ---------------------------------------------------------------------------- detour

std::int32_t hs_executeFullDetour(void* self, ::Player* player, bool isSenderAuthority) noexcept
{
    using Fn = std::int32_t (*)(void*, ::Player*, bool);
    auto const original = g_original.load(std::memory_order_acquire);
    if (original == nullptr) {
        return 0;
    }
    if (self != nullptr && player != nullptr) {
        try {
            if (hs_preTransaction(*static_cast<::InventoryTransaction*>(self), *player)) {
                return static_cast<std::int32_t>(::InventoryTransactionError::ApiDenied);
            }
        } catch (...) {
            if (hs_traceEnabled()) {
                hs_trace("pre threw");
            }
        }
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
        void* target   = static_cast<char*>(base) + hs_executeFullRva(base);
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
