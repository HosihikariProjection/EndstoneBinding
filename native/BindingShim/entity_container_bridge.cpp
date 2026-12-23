// Entity container bridge for the Endstone surface.
//
// Item frames are Bedrock block actors, so the bridge resolves the dimension's
// BlockSource and reads ItemFrameBlockActor's mItem through the layout derived from
// the 26.60.14 header supplement. Actor equipment is read through the actor's
// WeakEntityRef, EntityContext and ActorEquipmentComponent's SimpleContainer
// interfaces. Both reads run on the server thread and borrow all returned data.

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
#include "bedrock/entity/components/actor_data_flag_component.h"
#include "bedrock/entity/components/actor_equipment_component.h"
#include "bedrock/entity/gamerefs_entity/entity_context.h"
#include "bedrock/entity/gamerefs_entity/entity_registry.h"
#include "bedrock/entity/gamerefs_entity/weak_storage_entity.h"
#include "bedrock/entity/weak_entity_ref.h"
#include "bedrock/gamerefs/stack_ref_result.h"
#include "bedrock/gamerefs/weak_ref.h"
#include "bedrock/world/actor/armor_slot.h"
#include "bedrock/world/item/clock_sprite_calculator.h"
#include "bedrock/world/item/compass_sprite_calculator.h"
#include "bedrock/world/item/item.h"
#include "bedrock/world/item/item_instance.h"
#include "bedrock/world/item/equipment_slot.h"
#include "bedrock/world/item/item_stack.h"
#include "bedrock/world/container.h"
#include "bedrock/world/level/block/actor/block_actor.h"
#include "bedrock/world/level/block/actor/vanilla_block_actor.h"
#include "bedrock/world/level/block_source.h"
#include "endstone/core/block/block.h"
#undef protected
#undef private

#include "endstone/actor/actor.h"
#include "endstone/actor/item.h"
#include "endstone/actor/mob.h"
#include "endstone/detail.h"
#include "endstone/inventory/item_type.h"
#include "endstone/level/dimension.h"
#include "endstone/level/level.h"
#include "endstone/player.h"
#include "endstone/server.h"

#include "entity_container_bridge.h"

using hosihikari::abi::clearLastError;
using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace
{

static_assert(sizeof(endstone::Actor) == 8, "endstone::Actor layout changed");
static_assert(sizeof(endstone::Mob) == 8, "endstone::Mob layout changed");
static_assert(sizeof(endstone::Item) == 8, "endstone::Item layout changed");
static_assert(sizeof(endstone::Player) == 16, "endstone::Player layout changed");
static_assert(sizeof(::WeakEntityRef) == 24, "WeakEntityRef layout changed");
static_assert(sizeof(::ItemStackBase) == 128, "ItemStackBase layout changed");
static_assert(sizeof(::ItemStack) == 152, "ItemStack layout changed");
static_assert(sizeof(::ItemInstance) == 128, "ItemInstance layout changed");
static_assert(sizeof(::ClockSpriteCalculator) == 12, "ClockSpriteCalculator layout changed");
static_assert(sizeof(::CompassSpriteCalculator) == 32, "CompassSpriteCalculator layout changed");

constexpr std::size_t hs_actorHandleOffset  = sizeof(endstone::Actor) + sizeof(void*);
constexpr std::size_t hs_playerHandleOffset = sizeof(endstone::Player) + sizeof(void*);

constexpr std::size_t hs_alignUp(std::size_t value, std::size_t alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}

// ItemFrameBlockActor stores the two CompassSpriteCalculator fields at an 8-byte
// boundary after the 12-byte ClockSpriteCalculator, and the bool before mItem is
// followed by padding to ItemInstance's alignment.
constexpr std::size_t hs_itemFrameCompassOffset =
    hs_alignUp(sizeof(::VanillaBlockActor) + sizeof(::ClockSpriteCalculator), alignof(::CompassSpriteCalculator));
constexpr std::size_t hs_itemFrameItemOffset =
    hs_alignUp(hs_itemFrameCompassOffset + sizeof(::CompassSpriteCalculator) * 2 + sizeof(bool),
               alignof(::ItemInstance));

#ifdef _WIN32
static_assert(sizeof(::BlockActor) == 56, "BlockActor layout changed");
static_assert(sizeof(::VanillaBlockActor) == 248, "VanillaBlockActor layout changed");
static_assert(hs_itemFrameCompassOffset == 264, "ItemFrameBlockActor compass offset changed");
static_assert(hs_itemFrameItemOffset == 336, "ItemFrameBlockActor item offset changed");
#endif

int hs_entityFail(int status, std::string const& message)
{
    setLastError(message.c_str());
    return status;
}

bool hs_stackPresent(::ItemStackBase const& stack)
{
    return stack.valid_deprecated_ && stack.count_ > 0 && (stack.item_.get() != nullptr || stack.block_ != nullptr);
}

std::string hs_itemTypeName(::ItemStackBase const& stack)
{
    ::Item const* item = stack.item_.get();
    if (item == nullptr)
    {
        return {};
    }
    std::string raw = item->raw_name_id_.str_;
    if (raw.size() >= 5 && raw.compare(raw.size() - 5, 5, ".tile") == 0)
    {
        raw.resize(raw.size() - 5);
    }
    if (item->namespace_.empty())
    {
        return raw;
    }
    return item->namespace_ + ":" + raw;
}

struct alignas(8) HsItemStackData
{
    unsigned char bytes[sizeof(::ItemStack)];
};
static_assert(alignof(::ItemStack) <= alignof(HsItemStackData), "ItemStack alignment changed");

bool hs_isPlain(::ItemStackBase const& stack)
{
    return stack.aux_value_ == 0 && stack.user_data_ == nullptr && stack.charged_item_ == nullptr &&
           stack.can_place_on_.empty() && stack.can_destroy_.empty();
}

int hs_slotCount(::Container& container, int slot)
{
    auto const& stack = static_cast<::ItemStackBase const&>(container.getItem(slot));
    return hs_stackPresent(stack) ? static_cast<int>(stack.count_) : 0;
}

bool hs_buildStack(HsItemStackData& out, void* vtable, std::string_view name, int count, std::string const& canonical)
{
    out = HsItemStackData{};
    std::memcpy(out.bytes, &vtable, sizeof(vtable));
    auto* base = reinterpret_cast<::ItemStackBase*>(out.bytes);
    base->valid_deprecated_ = true;
    base->show_pick_up_ = true;
    auto* stack = reinterpret_cast<::ItemStack*>(out.bytes);
    stack->reinit(name, count, 0);
    return hs_stackPresent(*base) && hs_itemTypeName(*base) == canonical;
}

bool hs_makeEmptyStack(HsItemStackData& out, void* vtable)
{
    out = HsItemStackData{};
    std::memcpy(out.bytes, &vtable, sizeof(vtable));
    auto* base = reinterpret_cast<::ItemStackBase*>(out.bytes);
    base->valid_deprecated_ = true;
    base->show_pick_up_ = true;
    return true;
}

struct HsItemTarget
{
    std::string canonical;
    int         max_stack = 64;
};

int hs_resolveItem(std::string_view item_view, ::Container const* container, HsItemTarget& target)
{
    if (item_view.empty())
    {
        return hs_entityFail(hs_entity_container_unknown_item, "item type is empty");
    }
    std::string                                   requested(item_view);
    endstone::Identifier<endstone::ItemType> const id{std::string_view(requested)};
    endstone::ItemType const*                     item_type = endstone::ItemType::get(id);
    if (item_type == nullptr)
    {
        return hs_entityFail(hs_entity_container_unknown_item,
                             std::format("item type '{}' was not found", item_view));
    }
    endstone::Identifier<endstone::ItemType> const registered = item_type->getId();
    std::string const canonical = std::format("{}:{}", registered.getNamespace(), registered.getKey());
    if (canonical == "minecraft:air")
    {
        return hs_entityFail(hs_entity_container_invalid_argument, "item type must not be 'minecraft:air'");
    }
    int max_stack = item_type->getMaxStackSize();
    if (container != nullptr)
    {
        int const container_max = container->getMaxStackSize();
        if (container_max > 0 && container_max < max_stack)
        {
            max_stack = container_max;
        }
    }
    if (max_stack <= 0)
    {
        max_stack = 64;
    }
    if (max_stack > 255)
    {
        max_stack = 255;
    }
    target.canonical = canonical;
    target.max_stack = max_stack;
    return hs_entity_container_ok;
}

int hs_resolveEquipment(void const* actor_pointer, ::ActorEquipmentComponent*& out)
{
    auto const*       actor         = static_cast<endstone::Actor const*>(actor_pointer);
    bool const        is_player     = actor->asPlayer() != nullptr;
    std::size_t const handle_offset = is_player ? hs_playerHandleOffset : hs_actorHandleOffset;
    auto const*       bytes         = static_cast<unsigned char const*>(actor_pointer);
    auto const*       handle        = reinterpret_cast<::WeakEntityRef const*>(bytes + handle_offset);
    auto const&       weak          = handle->weak_entity;
    auto              registry      = weak.registry_.unwrap();
    if (!registry)
    {
        return hs_entityFail(hs_entity_container_not_found, "the actor entity handle is no longer valid");
    }
    ::EntityContext context(registry.value(), weak.entity_);
    auto*           equipment = context.tryGetComponent<::ActorEquipmentComponent>();
    if (equipment == nullptr)
    {
        return hs_entityFail(hs_entity_container_not_found, "the actor has no equipment component");
    }
    out = equipment;
    return hs_entity_container_ok;
}

endstone::Actor* hs_findArmorStand(endstone::Dimension& dimension,
                                   std::int32_t         x,
                                   std::int32_t         y,
                                   std::int32_t         z)
{
    for (auto* candidate : dimension.getActors())
    {
        if (candidate == nullptr || candidate->getType() != "minecraft:armor_stand")
        {
            continue;
        }
        auto const location = candidate->getLocation();
        if (location.getBlockX() == x && location.getBlockY() == y && location.getBlockZ() == z)
        {
            return candidate;
        }
    }
    return nullptr;
}

bool hs_selectEquipmentContainer(::ActorEquipmentComponent& equipment,
                                 std::int32_t               slot,
                                 ::SimpleContainer*&        container,
                                 int&                       index)
{
    switch (slot)
    {
        case 0:
            container = equipment.armor.get();
            index     = static_cast<int>(::ArmorSlot::Feet);
            return true;
        case 1:
            container = equipment.armor.get();
            index     = static_cast<int>(::ArmorSlot::Legs);
            return true;
        case 2:
            container = equipment.armor.get();
            index     = static_cast<int>(::ArmorSlot::Torso);
            return true;
        case 3:
            container = equipment.armor.get();
            index     = static_cast<int>(::ArmorSlot::Head);
            return true;
        case 4:
            container = equipment.hand.get();
            index     = static_cast<int>(::HandSlot::Mainhand);
            return true;
        case 5:
            container = equipment.hand.get();
            index     = static_cast<int>(::HandSlot::Offhand);
            return true;
        default:
            return false;
    }
}

int hs_addSlot(::Container& container, int index, HsItemTarget const& item, std::int32_t amount, std::int32_t* changed)
{
    void* const       vtable = *reinterpret_cast<void* const*>(&container.getItem(0));
    auto const&       stack  = static_cast<::ItemStackBase const&>(container.getItem(index));
    std::int32_t      added  = 0;

    if (hs_stackPresent(stack))
    {
        if (!hs_isPlain(stack) || hs_itemTypeName(stack) != item.canonical)
        {
            *changed = 0;
            return hs_entity_container_ok;
        }
        int const before = static_cast<int>(stack.count_);
        if (before >= item.max_stack)
        {
            *changed = 0;
            return hs_entity_container_ok;
        }
        int const take = std::min(amount, item.max_stack - before);
        if (take <= 0)
        {
            *changed = 0;
            return hs_entity_container_ok;
        }
        HsItemStackData built{};
        if (!hs_buildStack(built, vtable, item.canonical, before + take, item.canonical))
        {
            return hs_entityFail(hs_entity_container_internal_error,
                                 std::format("could not construct '{}' x{}", item.canonical, before + take));
        }
        container.setItemWithForceBalance(index, *reinterpret_cast<::ItemStack*>(built.bytes), true);
        int delta = hs_slotCount(container, index) - before;
        if (delta > take)
        {
            delta = take;
        }
        if (delta > 0)
        {
            container.setContainerChanged(index);
            added = delta;
        }
    }
    else
    {
        int const take = std::min(amount, item.max_stack);
        if (take <= 0)
        {
            *changed = 0;
            return hs_entity_container_ok;
        }
        HsItemStackData built{};
        if (!hs_buildStack(built, vtable, item.canonical, take, item.canonical))
        {
            return hs_entityFail(hs_entity_container_internal_error,
                                 std::format("could not construct '{}' x{}", item.canonical, take));
        }
        container.setItemWithForceBalance(index, *reinterpret_cast<::ItemStack*>(built.bytes), true);
        auto const& after_stack = static_cast<::ItemStackBase const&>(container.getItem(index));
        int         delta       = hs_stackPresent(after_stack) && hs_itemTypeName(after_stack) == item.canonical
                                      ? static_cast<int>(after_stack.count_)
                                      : 0;
        if (delta > take)
        {
            delta = take;
        }
        if (delta > 0)
        {
            container.setContainerChanged(index);
            added = delta;
        }
    }

    *changed = added;
    return hs_entity_container_ok;
}

int hs_removeSlot(::Container&         container,
                  int                  index,
                  HsItemTarget const&  item,
                  std::int32_t         amount,
                  std::int32_t*        changed)
{
    void* const  vtable = *reinterpret_cast<void* const*>(&container.getItem(0));
    auto const&  stack  = static_cast<::ItemStackBase const&>(container.getItem(index));
    if (!hs_stackPresent(stack) || hs_itemTypeName(stack) != item.canonical)
    {
        *changed = 0;
        return hs_entity_container_ok;
    }
    int const before = static_cast<int>(stack.count_);
    int const take   = std::min(amount, before);
    if (take <= 0)
    {
        *changed = 0;
        return hs_entity_container_ok;
    }
    container.removeItem(index, take);
    int delta = before - hs_slotCount(container, index);
    if (delta <= 0)
    {
        HsItemStackData built{};
        bool const      built_ok = take >= before
                                       ? hs_makeEmptyStack(built, vtable)
                                       : hs_buildStack(built, vtable, item.canonical, before - take, item.canonical);
        if (built_ok)
        {
            container.setItemWithForceBalance(index, *reinterpret_cast<::ItemStack*>(built.bytes), true);
            delta = before - hs_slotCount(container, index);
        }
    }
    if (delta > 0)
    {
        container.setContainerChanged(index);
        *changed = delta;
    }
    return hs_entity_container_ok;
}

int hs_armorStandMutate(bool                add,
                        endstone::Dimension& dimension,
                        std::int32_t        x,
                        std::int32_t        y,
                        std::int32_t        z,
                        std::int32_t        slot,
                        std::string_view    item_view,
                        std::int32_t        amount,
                        std::int32_t*       changed)
{
    endstone::Actor* actor = hs_findArmorStand(dimension, x, y, z);
    if (actor == nullptr)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("no armor stand at {}, {}, {}", x, y, z));
    }
    ::ActorEquipmentComponent* equipment = nullptr;
    int const status = hs_resolveEquipment(actor, equipment);
    if (status != hs_entity_container_ok)
    {
        return status;
    }
    ::SimpleContainer* container = nullptr;
    int                index     = -1;
    if (!hs_selectEquipmentContainer(*equipment, slot, container, index))
    {
        return hs_entityFail(hs_entity_container_invalid_argument, "armor stand slot must be in 0..5");
    }
    if (container == nullptr)
    {
        return hs_entityFail(hs_entity_container_not_found, "the armor stand has no equipment container");
    }
    int const size = container->getContainerSize();
    if (index < 0 || index >= size)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("the armor stand equipment slot {} is out of range", index));
    }
    HsItemTarget item{};
    int const    item_status = hs_resolveItem(item_view, container, item);
    if (item_status != hs_entity_container_ok)
    {
        return item_status;
    }
    if (amount == 0)
    {
        return hs_entity_container_ok;
    }
    return add ? hs_addSlot(*container, index, item, amount, changed)
               : hs_removeSlot(*container, index, item, amount, changed);
}

void hs_notifyItemFrame(::BlockActor const* actor, ::BlockSource& source)
{
    auto* vanilla         = const_cast<::VanillaBlockActor*>(static_cast<::VanillaBlockActor const*>(actor));
    auto* main_component  = static_cast<::IVanillaMainBlockActorComponent*>(vanilla);
    main_component->setChanged();
    main_component->onChanged(source);
    source.fireBlockEntityChanged(*const_cast<::BlockActor*>(actor));
}

int hs_itemFrameMutate(bool                add,
                       endstone::Dimension& dimension,
                       std::int32_t        x,
                       std::int32_t        y,
                       std::int32_t        z,
                       bool                glow,
                       std::string_view    item_view,
                       std::int32_t        amount,
                       std::int32_t*       changed)
{
    auto block = dimension.getBlockAt(x, y, z);
    if (!block)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("block at {}, {}, {} is not available", x, y, z));
    }
    auto const*    core_block = static_cast<endstone::core::EndstoneBlock const*>(block.get());
    ::BlockSource& source     = core_block->block_source_.get();
    ::BlockPos const pos      = core_block->block_pos_;
    if (pos.x != x || pos.y != y || pos.z != z)
    {
        return hs_entityFail(hs_entity_container_internal_error,
                             std::format("block at {}, {}, {} resolved to {}, {}, {}", x, y, z, pos.x, pos.y, pos.z));
    }
    ::BlockActor const* actor = source.getBlockEntity(pos);
    if (actor == nullptr)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("block at {}, {}, {} has no block entity", x, y, z));
    }
    ::BlockActorType const expected = glow ? ::BlockActorType::GlowItemFrame : ::BlockActorType::ItemFrame;
    if (actor->getType() != expected)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("block at {}, {}, {} is not a {} item frame", x, y, z,
                                         glow ? "glow" : "normal"));
    }
    HsItemTarget item{};
    int const    item_status = hs_resolveItem(item_view, nullptr, item);
    if (item_status != hs_entity_container_ok)
    {
        return item_status;
    }
    if (amount == 0)
    {
        return hs_entity_container_ok;
    }

    auto* bytes     = reinterpret_cast<unsigned char*>(const_cast<::BlockActor*>(actor));
    auto* frameItem = reinterpret_cast<::ItemStackBase*>(bytes + hs_itemFrameItemOffset);
    bool  modified  = false;
    if (add)
    {
        if (!hs_stackPresent(*frameItem))
        {
            frameItem->reinit(std::string_view(item.canonical), 1, 0);
            if (!hs_stackPresent(*frameItem) || hs_itemTypeName(*frameItem) != item.canonical)
            {
                return hs_entityFail(hs_entity_container_internal_error, "item frame item reinit failed");
            }
            modified = true;
        }
    }
    else
    {
        if (hs_stackPresent(*frameItem) && hs_itemTypeName(*frameItem) == item.canonical)
        {
            frameItem->setNull(std::nullopt);
            if (hs_stackPresent(*frameItem))
            {
                return hs_entityFail(hs_entity_container_internal_error, "item frame item clear failed");
            }
            modified = true;
        }
    }
    if (modified)
    {
        hs_notifyItemFrame(actor, source);
        *changed = 1;
    }
    return hs_entity_container_ok;
}

enum class HsEntityContainerKind
{
    ArmorStand,
    ItemFrame,
    GlowItemFrame,
};

int hs_entityContainerMutate(bool                add,
                             char const*         world,
                             std::size_t         world_len,
                             std::int32_t        x,
                             std::int32_t        y,
                             std::int32_t        z,
                             char const*         container_type,
                             std::size_t         container_type_len,
                             std::int32_t        slot,
                             char const*         item_type,
                             std::size_t         item_type_len,
                             std::int32_t        amount,
                             std::int32_t*       out_changed) noexcept
{
    if (out_changed == nullptr)
    {
        hs_entityFail(hs_entity_container_invalid_argument, "changed output must not be null");
        return hs_entity_container_invalid_argument;
    }
    *out_changed = 0;
    try
    {
        clearLastError();
        if ((world == nullptr && world_len != 0) || (container_type == nullptr && container_type_len != 0) ||
            (item_type == nullptr && item_type_len != 0))
        {
            return hs_entityFail(hs_entity_container_invalid_argument, "string pointer is null");
        }
        if (amount < 0)
        {
            return hs_entityFail(hs_entity_container_invalid_argument,
                                 std::format("amount must not be negative (got {})", amount));
        }
        std::string_view const world_view(world != nullptr ? world : "", world_len);
        std::string_view const container_view(container_type != nullptr ? container_type : "", container_type_len);
        std::string_view const item_view(item_type != nullptr ? item_type : "", item_type_len);

        HsEntityContainerKind kind{};
        if (container_view == "minecraft:armor_stand")
        {
            kind = HsEntityContainerKind::ArmorStand;
        }
        else if (container_view == "minecraft:item_frame")
        {
            kind = HsEntityContainerKind::ItemFrame;
        }
        else if (container_view == "minecraft:glow_item_frame")
        {
            kind = HsEntityContainerKind::GlowItemFrame;
        }
        else
        {
            return hs_entityFail(hs_entity_container_invalid_argument,
                                 std::format("container type '{}' is not an entity container", container_view));
        }
        if (kind == HsEntityContainerKind::ArmorStand)
        {
            if (slot < 0 || slot > 5)
            {
                return hs_entityFail(hs_entity_container_invalid_argument, "armor stand slot must be in 0..5");
            }
        }
        else if (slot != 0)
        {
            return hs_entityFail(hs_entity_container_invalid_argument, "item frame slot must be 0");
        }
        if (world_view.empty())
        {
            return hs_entityFail(hs_entity_container_unknown_world, "world name is empty");
        }
        auto const& server = endstone::detail::getServer();
        if (!server.isPrimaryThread())
        {
            return hs_entityFail(hs_entity_container_wrong_thread,
                                 "entity container mutation must run on the server thread");
        }
        auto* level = server.getLevel();
        if (level == nullptr)
        {
            return hs_entityFail(hs_entity_container_unknown_world, "the server level is not available");
        }
        auto* dimension = level->getDimension(std::string(world_view));
        if (dimension == nullptr)
        {
            return hs_entityFail(hs_entity_container_unknown_world,
                                 std::format("world '{}' was not found", world_view));
        }
        if (kind == HsEntityContainerKind::ArmorStand)
        {
            return hs_armorStandMutate(add, *dimension, x, y, z, slot, item_view, amount, out_changed);
        }
        return hs_itemFrameMutate(add, *dimension, x, y, z, kind == HsEntityContainerKind::GlowItemFrame, item_view,
                                  amount, out_changed);
    }
    catch (std::exception const& error)
    {
        *out_changed = 0;
        return hs_entityFail(hs_entity_container_internal_error,
                             std::format("entity container mutation failed: {}", error.what()));
    }
    catch (...)
    {
        *out_changed = 0;
        return hs_entityFail(hs_entity_container_internal_error,
                             "entity container mutation failed: unknown exception");
    }
}

int hs_writeStack(
    ::ItemStackBase const& stack, char* out_type, std::size_t capacity, std::size_t* length, std::int32_t* out_amount)
{
    bool const        present = hs_stackPresent(stack);
    std::string const name    = present ? hs_itemTypeName(stack) : std::string{};
    bool const        hasItem = present && !name.empty();
    int const         amount  = hasItem ? static_cast<int>(stack.count_) : 0;

    *length     = name.size() + 1;
    *out_amount = amount;
    if (out_type == nullptr)
    {
        return hs_entity_container_ok;
    }
    if (capacity < name.size() + 1)
    {
        return hs_entityFail(hs_entity_container_invalid_argument, "item output buffer is too small");
    }
    std::memcpy(out_type, name.c_str(), name.size() + 1);
    return hs_entity_container_ok;
}

int hs_writeEmpty(char* out_type, std::size_t capacity, std::size_t* length, std::int32_t* out_amount)
{
    *length     = 1;
    *out_amount = 0;
    if (out_type == nullptr)
    {
        return hs_entity_container_ok;
    }
    if (capacity < 1)
    {
        return hs_entityFail(hs_entity_container_invalid_argument, "item output buffer is too small");
    }
    out_type[0] = '\0';
    return hs_entity_container_ok;
}

bool hs_validateOutputs(char const*   world,
                        std::size_t   world_len,
                        char*         out_type,
                        std::size_t   capacity,
                        std::size_t*  length,
                        std::int32_t* out_amount)
{
    if (length == nullptr || out_amount == nullptr)
    {
        hs_entityFail(hs_entity_container_invalid_argument, "length and amount outputs must not be null");
        return false;
    }
    *length     = 0;
    *out_amount = 0;
    if (world == nullptr && world_len != 0)
    {
        hs_entityFail(hs_entity_container_invalid_argument, "world pointer is null");
        return false;
    }
    if (out_type == nullptr && capacity != 0)
    {
        hs_entityFail(hs_entity_container_invalid_argument, "output pointer is required with capacity");
        return false;
    }
    return true;
}

int hs_itemFrameRead(char const*   world,
                     std::size_t   world_len,
                     std::int32_t  x,
                     std::int32_t  y,
                     std::int32_t  z,
                     char*         out_type,
                     std::size_t   capacity,
                     std::size_t*  length,
                     std::int32_t* out_amount)
{
    if (!hs_validateOutputs(world, world_len, out_type, capacity, length, out_amount))
    {
        return hs_entity_container_invalid_argument;
    }
    std::string_view const world_view(world != nullptr ? world : "", world_len);
    if (world_view.empty())
    {
        return hs_entityFail(hs_entity_container_unknown_world, "world name is empty");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_entityFail(hs_entity_container_wrong_thread, "item frame read must run on the server thread");
    }
    auto* level = server.getLevel();
    if (level == nullptr)
    {
        return hs_entityFail(hs_entity_container_unknown_world, "the server level is not available");
    }
    auto* dimension = level->getDimension(std::string(world_view));
    if (dimension == nullptr)
    {
        return hs_entityFail(hs_entity_container_unknown_world, std::format("world '{}' was not found", world_view));
    }
    auto block = dimension->getBlockAt(x, y, z);
    if (!block)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("block at {}, {}, {} in '{}' is not available", x, y, z, world_view));
    }
    auto const*      core_block = static_cast<endstone::core::EndstoneBlock const*>(block.get());
    ::BlockSource&   source     = core_block->block_source_.get();
    ::BlockPos const pos        = core_block->block_pos_;
    if (pos.x != x || pos.y != y || pos.z != z)
    {
        return hs_entityFail(hs_entity_container_internal_error,
                             std::format("block at {}, {}, {} in '{}' resolved to {}, {}, {}", x, y, z, world_view,
                                         pos.x, pos.y, pos.z));
    }
    ::BlockActor const* actor = source.getBlockEntity(pos);
    if (actor == nullptr)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("block at {}, {}, {} in '{}' has no block entity", x, y, z, world_view));
    }
    auto const type = actor->getType();
    if (type != ::BlockActorType::ItemFrame && type != ::BlockActorType::GlowItemFrame)
    {
        return hs_entityFail(hs_entity_container_not_found,
                             std::format("block at {}, {}, {} in '{}' is not an item frame", x, y, z, world_view));
    }
    auto const* bytes = reinterpret_cast<unsigned char const*>(actor);
    auto const* item  = reinterpret_cast<::ItemStackBase const*>(bytes + hs_itemFrameItemOffset);
    return hs_writeStack(*item, out_type, capacity, length, out_amount);
}

int hs_actorEquipmentRead(void const*   actor_pointer,
                          std::int32_t  slot,
                          char*         out_type,
                          std::size_t   capacity,
                          std::size_t*  length,
                          std::int32_t* out_amount)
{
    if (length == nullptr || out_amount == nullptr)
    {
        return hs_entityFail(hs_entity_container_invalid_argument, "length and amount outputs must not be null");
    }
    *length     = 0;
    *out_amount = 0;
    if (actor_pointer == nullptr || slot < 0 || slot > 5 || (out_type == nullptr && capacity != 0))
    {
        return hs_entityFail(hs_entity_container_invalid_argument, "actor, slot 0..5 and outputs must be valid");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_entityFail(hs_entity_container_wrong_thread, "actor equipment read must run on the server thread");
    }

    auto const*       actor         = static_cast<endstone::Actor const*>(actor_pointer);
    bool const        is_player     = actor->asPlayer() != nullptr;
    std::size_t const handle_offset = is_player ? hs_playerHandleOffset : hs_actorHandleOffset;
    auto const*       bytes         = static_cast<unsigned char const*>(actor_pointer);
    auto const*       handle        = reinterpret_cast<::WeakEntityRef const*>(bytes + handle_offset);
    auto const&       weak          = handle->weak_entity;
    auto              registry      = weak.registry_.unwrap();
    if (!registry)
    {
        return hs_entityFail(hs_entity_container_not_found, "the actor entity handle is no longer valid");
    }

    ::EntityContext context(registry.value(), weak.entity_);
    auto*           equipment = context.tryGetComponent<::ActorEquipmentComponent>();
    if (equipment == nullptr)
    {
        return hs_entityFail(hs_entity_container_not_found, "the actor has no equipment component");
    }

    ::SimpleContainer* container = nullptr;
    int                index     = -1;
    switch (slot)
    {
        case 0:
            container = equipment->armor.get();
            index     = static_cast<int>(::ArmorSlot::Feet);
            break;
        case 1:
            container = equipment->armor.get();
            index     = static_cast<int>(::ArmorSlot::Legs);
            break;
        case 2:
            container = equipment->armor.get();
            index     = static_cast<int>(::ArmorSlot::Torso);
            break;
        case 3:
            container = equipment->armor.get();
            index     = static_cast<int>(::ArmorSlot::Head);
            break;
        case 4:
            container = equipment->hand.get();
            index     = static_cast<int>(::HandSlot::Mainhand);
            break;
        case 5:
            container = equipment->hand.get();
            index     = static_cast<int>(::HandSlot::Offhand);
            break;
        default:
            break;
    }
    if (container == nullptr)
    {
        return hs_writeEmpty(out_type, capacity, length, out_amount);
    }
    int const size = container->getContainerSize();
    if (index < 0 || index >= size)
    {
        return hs_writeEmpty(out_type, capacity, length, out_amount);
    }
    auto const& stack = static_cast<::ItemStackBase const&>(container->getItem(index));
    return hs_writeStack(stack, out_type, capacity, length, out_amount);
}

} // namespace

extern "C"
{

int hosihikari_endstone_item_frame_read(const char*   world,
                                        std::size_t   world_len,
                                        std::int32_t  x,
                                        std::int32_t  y,
                                        std::int32_t  z,
                                        char*         out_type,
                                        std::size_t   capacity,
                                        std::size_t*  length,
                                        std::int32_t* out_amount) noexcept
{
    try
    {
        clearLastError();
        return hs_itemFrameRead(world, world_len, x, y, z, out_type, capacity, length, out_amount);
    }
    catch (std::exception const& error)
    {
        return hs_entityFail(hs_entity_container_internal_error,
                             std::format("item frame read failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_entityFail(hs_entity_container_internal_error, "item frame read failed: unknown exception");
    }
}

int hosihikari_endstone_actor_equipment_read(const void*   actor,
                                             std::int32_t  slot,
                                             char*         out_type,
                                             std::size_t   capacity,
                                             std::size_t*  length,
                                             std::int32_t* out_amount) noexcept
{
    try
    {
        clearLastError();
        return hs_actorEquipmentRead(actor, slot, out_type, capacity, length, out_amount);
    }
    catch (std::exception const& error)
    {
        return hs_entityFail(hs_entity_container_internal_error,
                             std::format("actor equipment read failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_entityFail(hs_entity_container_internal_error, "actor equipment read failed: unknown exception");
    }
}

int hosihikari_endstone_entity_container_add(const char*   world,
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
                                             std::int32_t* out_changed) noexcept
{
    return hs_entityContainerMutate(true, world, world_len, x, y, z, container_type, container_type_len, slot,
                                    item_type, item_type_len, amount, out_changed);
}

int hosihikari_endstone_entity_container_remove(const char*   world,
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
                                                std::int32_t* out_changed) noexcept
{
    return hs_entityContainerMutate(false, world, world_len, x, y, z, container_type, container_type_len, slot,
                                    item_type, item_type_len, amount, out_changed);
}

const char* hosihikari_endstone_entity_container_last_error() noexcept
{
    return lastError();
}

} // extern "C"
