// Block container inventory bridge for the Endstone surface.
//
// Endstone 0.11.16 exposes no block inventory on Block, so the bridge resolves the
// block entity through Endstone's Dimension::getBlockAt (EndstoneBlock carries the
// Bedrock BlockSource) and calls BlockSource::getBlockEntity. VanillaBlockActor's
// IVanillaMainBlockActorComponent interface (secondary vtable at +56) yields the
// Container the block entity owns. Container operations stay virtual and item stacks
// are built in a local ItemStack buffer whose vtable is taken from the container's own
// slot zero, so the shim needs no out-of-line Endstone or Bedrock symbols.
//
// Only the server thread mutates; each changed slot is announced through
// Container::setContainerChanged. The direct Container writes do not go through
// InventoryTransaction and therefore do not raise ContainerTransactionEvent.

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

#define private public
#define protected public
#include "bedrock/world/container.h"
#include "bedrock/world/item/item.h"
#include "bedrock/world/item/item_stack.h"
#include "bedrock/world/level/block/actor/block_actor.h"
#include "bedrock/world/level/block/actor/vanilla_block_actor.h"
#include "bedrock/world/level/block_source.h"
#include "endstone/core/block/block.h"
#undef protected
#undef private

#include "endstone/detail.h"
#include "endstone/inventory/item_type.h"
#include "endstone/level/dimension.h"
#include "endstone/level/level.h"
#include "endstone/server.h"

#include "block_inventory_bridge.h"

using hosihikari::abi::clearLastError;
using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace {

static_assert(sizeof(::ItemStackBase) == 128, "ItemStackBase layout changed");
static_assert(sizeof(::ItemStack) == 152, "ItemStack layout changed");
static_assert(sizeof(::BlockActor) == 56, "BlockActor layout changed");

struct alignas(8) HsItemStackData {
    unsigned char bytes[sizeof(::ItemStack)];
};
static_assert(alignof(::ItemStack) <= alignof(HsItemStackData), "ItemStack alignment changed");

struct HsTarget {
    ::Container *container = nullptr;
    std::string canonical;
    int max_stack = 64;
};

int hs_fail(int status, std::string const &message)
{
    setLastError(message.c_str());
    return status;
}

bool hs_stackPresent(::ItemStackBase const &stack)
{
    return stack.valid_deprecated_ && stack.count_ > 0 &&
           (stack.item_.get() != nullptr || stack.block_ != nullptr);
}

std::string hs_itemTypeName(::ItemStackBase const &stack)
{
    ::Item const *item = stack.item_.get();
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

// Stacks with a data value, user data, or block compatibility lists are left alone when
// adding, so topping up a slot never discards the fields a fresh stack would not carry.
bool hs_isPlain(::ItemStackBase const &stack)
{
    return stack.aux_value_ == 0 && stack.user_data_ == nullptr && stack.charged_item_ == nullptr &&
           stack.can_place_on_.empty() && stack.can_destroy_.empty();
}

int hs_slotCount(::Container &container, int slot)
{
    auto const &stack = static_cast<::ItemStackBase const &>(container.getItem(slot));
    return hs_stackPresent(stack) ? static_cast<int>(stack.count_) : 0;
}

// A fresh stack is a zeroed ItemStack body carrying the container's ItemStack vtable.
// reinit is virtual, so the Bedrock implementation populates the stack itself; the
// buffer is never constructed or destroyed through the ItemStack symbols the shim
// does not link.
bool hs_buildStack(HsItemStackData &out, void *vtable, std::string_view name, int count,
                   std::string const &canonical)
{
    out = HsItemStackData{};
    std::memcpy(out.bytes, &vtable, sizeof(vtable));
    auto *base = reinterpret_cast<::ItemStackBase *>(out.bytes);
    base->valid_deprecated_ = true;
    base->show_pick_up_ = true;
    auto *stack = reinterpret_cast<::ItemStack *>(out.bytes);
    stack->reinit(name, count, 0);
    return hs_stackPresent(*base) && hs_itemTypeName(*base) == canonical;
}

bool hs_makeEmptyStack(HsItemStackData &out, void *vtable)
{
    out = HsItemStackData{};
    std::memcpy(out.bytes, &vtable, sizeof(vtable));
    auto *base = reinterpret_cast<::ItemStackBase *>(out.bytes);
    base->valid_deprecated_ = true;
    base->show_pick_up_ = true;
    return true;
}

int hs_resolve(std::string_view world_name, std::string_view item_name, std::int32_t x, std::int32_t y,
               std::int32_t z, HsTarget &target)
{
    auto &server = endstone::detail::getServer();
    if (!server.isPrimaryThread()) {
        return hs_fail(hs_block_inventory_wrong_thread, "block inventory mutation must run on the server thread");
    }
    auto *level = server.getLevel();
    if (level == nullptr) {
        return hs_fail(hs_block_inventory_unknown_world, "the server level is not available");
    }
    auto *dimension = level->getDimension(std::string(world_name));
    if (dimension == nullptr) {
        return hs_fail(hs_block_inventory_unknown_world, std::format("world '{}' was not found", world_name));
    }
    auto block = dimension->getBlockAt(x, y, z);
    if (!block) {
        return hs_fail(hs_block_inventory_not_container,
                       std::format("block at {}, {}, {} in '{}' is not available", x, y, z, world_name));
    }
    auto const *core_block = static_cast<endstone::core::EndstoneBlock const *>(block.get());
    ::BlockSource &source = core_block->block_source_.get();
    ::BlockPos const pos = core_block->block_pos_;
    if (pos.x != x || pos.y != y || pos.z != z) {
        return hs_fail(hs_block_inventory_internal_error,
                       std::format("block at {}, {}, {} in '{}' resolved to {}, {}, {}", x, y, z, world_name, pos.x,
                                   pos.y, pos.z));
    }
    ::BlockActor const *actor = source.getBlockEntity(pos);
    if (actor == nullptr) {
        return hs_fail(hs_block_inventory_not_container,
                       std::format("block at {}, {}, {} in '{}' has no block entity", x, y, z, world_name));
    }
    if (actor->getType() == ::BlockActorType::DataDriven) {
        return hs_fail(hs_block_inventory_not_container,
                       std::format("block at {}, {}, {} in '{}' is not a vanilla container", x, y, z, world_name));
    }
    auto *vanilla = const_cast<::VanillaBlockActor *>(static_cast<::VanillaBlockActor const *>(actor));
    auto *main_component = static_cast<::IVanillaMainBlockActorComponent *>(vanilla);
    ::Container *container = main_component->getContainer();
    if (container == nullptr) {
        return hs_fail(hs_block_inventory_not_container,
                       std::format("block at {}, {}, {} in '{}' is not a container", x, y, z, world_name));
    }
    int const size = container->getContainerSize();
    if (size <= 0 || size > 4096) {
        return hs_fail(hs_block_inventory_not_container,
                       std::format("container at {}, {}, {} in '{}' reported an invalid size {}", x, y, z, world_name,
                                   size));
    }

    std::string requested(item_name);
    endstone::Identifier<endstone::ItemType> const id{std::string_view(requested)};
    endstone::ItemType const *item_type = endstone::ItemType::get(id);
    if (item_type == nullptr) {
        return hs_fail(hs_block_inventory_unknown_item, std::format("item type '{}' was not found", item_name));
    }
    endstone::Identifier<endstone::ItemType> const registered = item_type->getId();
    std::string canonical = std::format("{}:{}", registered.getNamespace(), registered.getKey());
    if (canonical == "minecraft:air") {
        return hs_fail(hs_block_inventory_invalid_argument, "item type must not be 'minecraft:air'");
    }
    int max_stack = item_type->getMaxStackSize();
    int const container_max = container->getMaxStackSize();
    if (container_max > 0 && container_max < max_stack) {
        max_stack = container_max;
    }
    if (max_stack <= 0) {
        max_stack = 64;
    }
    if (max_stack > 255) {
        max_stack = 255;
    }

    target.container = container;
    target.canonical = std::move(canonical);
    target.max_stack = max_stack;
    return hs_block_inventory_ok;
}

int hs_add(HsTarget &target, int amount, std::int32_t *changed)
{
    ::Container &container = *target.container;
    int const size = container.getContainerSize();
    void *const vtable = *reinterpret_cast<void *const *>(&container.getItem(0));
    int remaining = amount;
    int added = 0;

    // Top up existing plain stacks of the same item type before opening empty slots.
    for (int slot = 0; slot < size && remaining > 0; ++slot) {
        auto const &stack = static_cast<::ItemStackBase const &>(container.getItem(slot));
        if (!hs_stackPresent(stack) || !hs_isPlain(stack) || hs_itemTypeName(stack) != target.canonical) {
            continue;
        }
        int const before = static_cast<int>(stack.count_);
        if (before >= target.max_stack) {
            continue;
        }
        int const take = std::min(remaining, target.max_stack - before);
        HsItemStackData built{};
        if (!hs_buildStack(built, vtable, target.canonical, before + take, target.canonical)) {
            return hs_fail(hs_block_inventory_internal_error,
                           std::format("could not construct '{}' x{}", target.canonical, before + take));
        }
        container.setItemWithForceBalance(slot, *reinterpret_cast<::ItemStack *>(built.bytes), true);
        int delta = hs_slotCount(container, slot) - before;
        if (delta > take) {
            delta = take;
        }
        if (delta > 0) {
            container.setContainerChanged(slot);
            added += delta;
            remaining -= delta;
        }
    }

    // Fill empty slots stack by stack.
    for (int slot = 0; slot < size && remaining > 0; ++slot) {
        auto const &stack = static_cast<::ItemStackBase const &>(container.getItem(slot));
        if (hs_stackPresent(stack)) {
            continue;
        }
        int const take = std::min(remaining, target.max_stack);
        HsItemStackData built{};
        if (!hs_buildStack(built, vtable, target.canonical, take, target.canonical)) {
            return hs_fail(hs_block_inventory_internal_error,
                           std::format("could not construct '{}' x{}", target.canonical, take));
        }
        container.setItemWithForceBalance(slot, *reinterpret_cast<::ItemStack *>(built.bytes), true);
        auto const &after_stack = static_cast<::ItemStackBase const &>(container.getItem(slot));
        int delta = hs_stackPresent(after_stack) && hs_itemTypeName(after_stack) == target.canonical
                        ? static_cast<int>(after_stack.count_)
                        : 0;
        if (delta > take) {
            delta = take;
        }
        if (delta > 0) {
            container.setContainerChanged(slot);
            added += delta;
            remaining -= delta;
        }
    }

    if (changed != nullptr) {
        *changed = added;
    }
    return hs_block_inventory_ok;
}

int hs_remove(HsTarget &target, int amount, std::int32_t *changed)
{
    ::Container &container = *target.container;
    int const size = container.getContainerSize();
    void *const vtable = *reinterpret_cast<void *const *>(&container.getItem(0));
    int remaining = amount;
    int removed = 0;

    for (int slot = 0; slot < size && remaining > 0; ++slot) {
        auto const &stack = static_cast<::ItemStackBase const &>(container.getItem(slot));
        if (!hs_stackPresent(stack) || hs_itemTypeName(stack) != target.canonical) {
            continue;
        }
        int const before = static_cast<int>(stack.count_);
        int const take = std::min(remaining, before);
        container.removeItem(slot, take);
        int delta = before - hs_slotCount(container, slot);
        if (delta <= 0) {
            // Containers that ignore removeItem still get the reduced stack written directly.
            HsItemStackData built{};
            bool built_ok = take >= before
                                ? hs_makeEmptyStack(built, vtable)
                                : hs_buildStack(built, vtable, target.canonical, before - take, target.canonical);
            if (built_ok) {
                container.setItemWithForceBalance(slot, *reinterpret_cast<::ItemStack *>(built.bytes), true);
                delta = before - hs_slotCount(container, slot);
            }
        }
        if (delta > 0) {
            container.setContainerChanged(slot);
            removed += delta;
            remaining -= delta;
        }
    }

    if (changed != nullptr) {
        *changed = removed;
    }
    return hs_block_inventory_ok;
}

int hs_mutate(bool add, const char *world, std::size_t world_size, std::int32_t x, std::int32_t y, std::int32_t z,
              const char *item_type, std::size_t item_type_size, std::int32_t amount, std::int32_t *changed) noexcept
{
    if (changed != nullptr) {
        *changed = 0;
    }
    try {
        clearLastError();
        if ((world == nullptr && world_size != 0) || (item_type == nullptr && item_type_size != 0)) {
            return hs_fail(hs_block_inventory_invalid_argument, "string pointer is null");
        }
        if (amount < 0) {
            return hs_fail(hs_block_inventory_invalid_argument,
                           std::format("amount must not be negative (got {})", amount));
        }
        std::string_view const world_view(world != nullptr ? world : "", world_size);
        std::string_view const item_view(item_type != nullptr ? item_type : "", item_type_size);
        if (world_view.empty()) {
            return hs_fail(hs_block_inventory_unknown_world, "world name is empty");
        }
        if (item_view.empty()) {
            return hs_fail(hs_block_inventory_unknown_item, "item type is empty");
        }
        HsTarget target{};
        int const status = hs_resolve(world_view, item_view, x, y, z, target);
        if (status != hs_block_inventory_ok) {
            return status;
        }
        if (amount == 0) {
            return hs_block_inventory_ok;
        }
        return add ? hs_add(target, amount, changed) : hs_remove(target, amount, changed);
    } catch (std::exception const &error) {
        return hs_fail(hs_block_inventory_internal_error,
                       std::format("block inventory mutation failed: {}", error.what()));
    } catch (...) {
        return hs_fail(hs_block_inventory_internal_error, "block inventory mutation failed: unknown exception");
    }
}

} // namespace

extern "C" HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_block_inventory_add(
    const char *world, std::size_t world_size, std::int32_t x, std::int32_t y, std::int32_t z, const char *item_type,
    std::size_t item_type_size, std::int32_t amount, std::int32_t *changed) noexcept
{
    return hs_mutate(true, world, world_size, x, y, z, item_type, item_type_size, amount, changed);
}

extern "C" HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_block_inventory_remove(
    const char *world, std::size_t world_size, std::int32_t x, std::int32_t y, std::int32_t z, const char *item_type,
    std::size_t item_type_size, std::int32_t amount, std::int32_t *changed) noexcept
{
    return hs_mutate(false, world, world_size, x, y, z, item_type, item_type_size, amount, changed);
}

extern "C" HOSIHIKARI_SHIM_EXPORT const char *hosihikari_endstone_block_inventory_last_error() noexcept
{
    return lastError();
}
