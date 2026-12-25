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

#include <windows.h>

#include "bedrock/platform/brstd/associative_adapter.h"

#define private   public
#define protected public
#include "bedrock/world/level/block_source.h"
#include "bedrock/world/item/clock_sprite_calculator.h"
#include "bedrock/world/item/compass_sprite_calculator.h"
#include "bedrock/world/item/item_instance.h"
#include "bedrock/world/item/item_stack.h"
#include "bedrock/world/level/block/actor/block_actor.h"
#include "bedrock/world/level/block/actor/vanilla_block_actor.h"
#include "endstone/core/block/block.h"
#include "endstone/core/inventory/item_stack.h"
#undef protected
#undef private

#include "endstone/endstone.hpp"
#include "binding_table.h"

HashedString::HashedString(char const* str)
    : str_hash_(computeHash(str))
    , str_(str == nullptr ? std::string{} : std::string{str})
    , last_match_(nullptr)
{
}

BaseGameVersion::BaseGameVersion() = default;

#ifndef HS_NAME_INDEX
#error "HS_NAME_INDEX must be defined by build.ps1"
#endif
#ifndef HS_VERSION_INDEX
#error "HS_VERSION_INDEX must be defined by build.ps1"
#endif
#ifndef HS_TRANSLATABLE_CREATE_INDEX
#error "HS_TRANSLATABLE_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_TRANSLATABLE_EMPTY_INDEX
#error "HS_TRANSLATABLE_EMPTY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_TRANSLATABLE_TEXT_INDEX
#error "HS_TRANSLATABLE_TEXT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_TRANSLATABLE_DESTROY_INDEX
#error "HS_TRANSLATABLE_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ARRAYTAG_INT_CREATE_INDEX
#error "HS_ARRAYTAG_INT_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ARRAYTAG_INT_SIZE_INDEX
#error "HS_ARRAYTAG_INT_SIZE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ARRAYTAG_INT_DESTROY_INDEX
#error "HS_ARRAYTAG_INT_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMPOUND_CREATE_INDEX
#error "HS_COMPOUND_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMPOUND_EMPTY_INDEX
#error "HS_COMPOUND_EMPTY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMPOUND_CONTAINS_INDEX
#error "HS_COMPOUND_CONTAINS_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMPOUND_CLEAR_INDEX
#error "HS_COMPOUND_CLEAR_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMPOUND_DESTROY_INDEX
#error "HS_COMPOUND_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SERVER_PLUGIN_MANAGER_INDEX
#error "HS_SERVER_PLUGIN_MANAGER_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLUGIN_MANAGER_PLUGINS_INDEX
#error "HS_PLUGIN_MANAGER_PLUGINS_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SERVER_CREATE_SCOREBOARD_INDEX
#error "HS_SERVER_CREATE_SCOREBOARD_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SCOREBOARD_CLEAR_SLOT_INDEX
#error "HS_SCOREBOARD_CLEAR_SLOT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SCOREBOARD_OBJECTIVES_INDEX
#error "HS_SCOREBOARD_OBJECTIVES_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SERVER_BAN_LIST_INDEX
#error "HS_SERVER_BAN_LIST_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLAYER_BAN_ENTRIES_INDEX
#error "HS_PLAYER_BAN_ENTRIES_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLAYER_BAN_ENTRY_INDEX
#error "HS_PLAYER_BAN_ENTRY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLAYER_BAN_ADD_INDEX
#error "HS_PLAYER_BAN_ADD_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLAYER_BAN_REMOVE_INDEX
#error "HS_PLAYER_BAN_REMOVE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLAYER_BANNED_INDEX
#error "HS_PLAYER_BANNED_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SERVER_ITEM_FACTORY_INDEX
#error "HS_SERVER_ITEM_FACTORY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_FACTORY_GET_META_INDEX
#error "HS_ITEM_FACTORY_GET_META_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_META_ADD_ENCHANT_INDEX
#error "HS_ITEM_META_ADD_ENCHANT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_META_GET_ENCHANTS_INDEX
#error "HS_ITEM_META_GET_ENCHANTS_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_META_DESTROY_INDEX
#error "HS_ITEM_META_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_MODAL_FORM_ADD_CONTROL_INDEX
#error "HS_MODAL_FORM_ADD_CONTROL_INDEX must be defined by build.ps1"
#endif
#ifndef HS_MODAL_FORM_GET_CONTROLS_INDEX
#error "HS_MODAL_FORM_GET_CONTROLS_INDEX must be defined by build.ps1"
#endif
#ifndef HS_DROPDOWN_DESTROY_INDEX
#error "HS_DROPDOWN_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_CONTROL_VARIANT_CREATE_DROPDOWN_INDEX
#error "HS_CONTROL_VARIANT_CREATE_DROPDOWN_INDEX must be defined by build.ps1"
#endif
#ifndef HS_CONTROL_VARIANT_INDEX_INDEX
#error "HS_CONTROL_VARIANT_INDEX_INDEX must be defined by build.ps1"
#endif
#ifndef HS_CONTROL_VARIANT_AS_DROPDOWN_INDEX
#error "HS_CONTROL_VARIANT_AS_DROPDOWN_INDEX must be defined by build.ps1"
#endif
#ifndef HS_CONTROL_VARIANT_DESTROY_INDEX
#error "HS_CONTROL_VARIANT_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PERMISSION_CREATE_INDEX
#error "HS_PERMISSION_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PERMISSION_GET_CHILDREN_INDEX
#error "HS_PERMISSION_GET_CHILDREN_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PERMISSION_DESTROY_INDEX
#error "HS_PERMISSION_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PERMISSION_NAME_INDEX
#error "HS_PERMISSION_NAME_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PLUGIN_MANAGER_ADD_PERMISSION_INDEX
#error "HS_PLUGIN_MANAGER_ADD_PERMISSION_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_CREATE_INDEX
#error "HS_COMMAND_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_GET_ALIASES_INDEX
#error "HS_COMMAND_GET_ALIASES_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_DESTROY_INDEX
#error "HS_COMMAND_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_TYPE_ID_CREATE_INDEX
#error "HS_ITEM_TYPE_ID_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_TYPE_ID_KEY_INDEX
#error "HS_ITEM_TYPE_ID_KEY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_TYPE_ID_DESTROY_INDEX
#error "HS_ITEM_TYPE_ID_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_STACK_CREATE_INDEX
#error "HS_ITEM_STACK_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_STACK_GET_AMOUNT_INDEX
#error "HS_ITEM_STACK_GET_AMOUNT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_STACK_GET_DATA_INDEX
#error "HS_ITEM_STACK_GET_DATA_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_STACK_ASSIGN_INDEX
#error "HS_ITEM_STACK_ASSIGN_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ITEM_STACK_DESTROY_INDEX
#error "HS_ITEM_STACK_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_FUNCTION_HASH_VALUE_INDEX
#error "HS_FUNCTION_HASH_VALUE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SERVER_CREATE_BLOCK_DATA_INDEX
#error "HS_SERVER_CREATE_BLOCK_DATA_INDEX must be defined by build.ps1"
#endif
#ifndef HS_BLOCK_DATA_GET_BLOCK_STATES_INDEX
#error "HS_BLOCK_DATA_GET_BLOCK_STATES_INDEX must be defined by build.ps1"
#endif
#ifndef HS_BLOCK_DATA_DESTROY_INDEX
#error "HS_BLOCK_DATA_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_BOOL_VARIANT_INDEX_INDEX
#error "HS_BOOL_VARIANT_INDEX_INDEX must be defined by build.ps1"
#endif
#ifndef HS_BOOL_VARIANT_AS_BOOL_INDEX
#error "HS_BOOL_VARIANT_AS_BOOL_INDEX must be defined by build.ps1"
#endif
#ifndef HS_BOOL_VARIANT_DESTROY_INDEX
#error "HS_BOOL_VARIANT_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_SERVER_COMMAND_SENDER_INDEX
#error "HS_SERVER_COMMAND_SENDER_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PERMISSIBLE_PERMISSION_LEVEL_INDEX
#error "HS_PERMISSIBLE_PERMISSION_LEVEL_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_NAME_INDEX
#error "HS_COMMAND_SENDER_NAME_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_WRAPPER_CREATE_INDEX
#error "HS_COMMAND_SENDER_WRAPPER_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_WRAPPER_PERMISSION_LEVEL_INDEX
#error "HS_COMMAND_SENDER_WRAPPER_PERMISSION_LEVEL_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_WRAPPER_NAME_INDEX
#error "HS_COMMAND_SENDER_WRAPPER_NAME_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_WRAPPER_DESTROY_INDEX
#error "HS_COMMAND_SENDER_WRAPPER_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_WRAPPER_AS_COMMAND_SENDER_INDEX
#error "HS_COMMAND_SENDER_WRAPPER_AS_COMMAND_SENDER_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_TRY_AS_WRAPPER_INDEX
#error "HS_COMMAND_SENDER_TRY_AS_WRAPPER_INDEX must be defined by build.ps1"
#endif
#ifndef HS_COMMAND_SENDER_TRY_AS_ACTOR_INDEX
#error "HS_COMMAND_SENDER_TRY_AS_ACTOR_INDEX must be defined by build.ps1"
#endif
#ifndef HS_WRAPPER_AS_PERMISSIBLE_INDEX
#error "HS_WRAPPER_AS_PERMISSIBLE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_PERMISSIBLE_TRY_AS_WRAPPER_INDEX
#error "HS_PERMISSIBLE_TRY_AS_WRAPPER_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ACTION_FORM_CREATE_INDEX
#error "HS_ACTION_FORM_CREATE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ACTION_FORM_SET_CONTENT_INDEX
#error "HS_ACTION_FORM_SET_CONTENT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ACTION_FORM_GET_CONTENT_INDEX
#error "HS_ACTION_FORM_GET_CONTENT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ACTION_FORM_DESTROY_INDEX
#error "HS_ACTION_FORM_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ACTION_FORM_SET_ON_SUBMIT_INDEX
#error "HS_ACTION_FORM_SET_ON_SUBMIT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_ACTION_FORM_GET_ON_SUBMIT_INDEX
#error "HS_ACTION_FORM_GET_ON_SUBMIT_INDEX must be defined by build.ps1"
#endif
#ifndef HS_CALLABLE_INVOKE_INDEX
#error "HS_CALLABLE_INVOKE_INDEX must be defined by build.ps1"
#endif
#ifndef HS_CALLABLE_DESTROY_INDEX
#error "HS_CALLABLE_DESTROY_INDEX must be defined by build.ps1"
#endif
#ifndef HS_VARIANT_CREATE_STRING_INDEX
#error "HS_VARIANT_CREATE_STRING_INDEX must be defined by build.ps1"
#endif
#ifndef HS_VARIANT_INDEX_INDEX
#error "HS_VARIANT_INDEX_INDEX must be defined by build.ps1"
#endif
#ifndef HS_VARIANT_GET_STRING_INDEX
#error "HS_VARIANT_GET_STRING_INDEX must be defined by build.ps1"
#endif
#ifndef HS_VARIANT_DESTROY_INDEX
#error "HS_VARIANT_DESTROY_INDEX must be defined by build.ps1"
#endif

namespace
{
void pluginAnchor()
{
}

int g_submitCalls    = 0;
int g_submitReleases = 0;

void smokeSubmit(void*, void*, int)
{
    ++g_submitCalls;
}
void smokeSubmitRelease(void*)
{
    ++g_submitReleases;
}
void smokeNoopMessage(void*, void*)
{
}

void pushVarUInt(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    do
    {
        std::uint8_t byte = static_cast<std::uint8_t>(value & 0x7F);
        value >>= 7;
        if (value != 0)
        {
            byte |= 0x80;
        }
        out.push_back(byte);
    } while (value != 0);
}

void pushZigZag32(std::vector<std::uint8_t>& out, std::int32_t value)
{
    const auto raw  = static_cast<std::uint32_t>(value);
    const auto sign = value < 0 ? 0xFFFFFFFFU : 0U;
    pushVarUInt(out, (raw << 1) ^ sign);
}

void pushString(std::vector<std::uint8_t>& out, const std::string& value)
{
    pushVarUInt(out, static_cast<std::uint32_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

void pushTagHeader(std::vector<std::uint8_t>& out, std::uint8_t type, const char* name)
{
    out.push_back(type);
    pushString(out, name);
}

void pushByteTag(std::vector<std::uint8_t>& out, const char* name, std::uint8_t value)
{
    pushTagHeader(out, 1, name);
    out.push_back(value);
}

void pushIntTag(std::vector<std::uint8_t>& out, const char* name, std::int32_t value)
{
    pushTagHeader(out, 3, name);
    pushZigZag32(out, value);
}

void pushStringTag(std::vector<std::uint8_t>& out, const char* name, const std::string& value)
{
    pushTagHeader(out, 8, name);
    pushString(out, value);
}

void pushSignSide(std::vector<std::uint8_t>& out, const char* name, const char* text)
{
    pushTagHeader(out, 10, name);
    pushStringTag(out, "Text", text);
    pushByteTag(out, "HideGlowOutline", 0);
    pushIntTag(out, "SignTextColor", -16777216);
    pushStringTag(out, "TextOwner", "smoke");
    pushTagHeader(out, 4, "LongValue");
    out.push_back(0);
    pushTagHeader(out, 5, "FloatValue");
    out.insert(out.end(), 4, 0);
    pushTagHeader(out, 6, "DoubleValue");
    out.insert(out.end(), 8, 0);
    pushTagHeader(out, 7, "ByteArray");
    pushZigZag32(out, 2);
    out.push_back(1);
    out.push_back(2);
    pushTagHeader(out, 9, "ListValue");
    out.push_back(1);
    pushZigZag32(out, 1);
    out.push_back(0);
    pushTagHeader(out, 10, "Nested");
    out.push_back(0);
    pushTagHeader(out, 11, "IntArray");
    pushZigZag32(out, 1);
    out.insert(out.end(), 4, 0);
    pushTagHeader(out, 12, "LongArray");
    pushZigZag32(out, 1);
    out.insert(out.end(), 8, 0);
    out.push_back(0);
}

std::vector<std::uint8_t> buildSignBlockActorData(
    std::int32_t x, std::int32_t y, std::int32_t z, const char* front, bool hasFront, const char* back, bool hasBack)
{
    std::vector<std::uint8_t> out;
    pushZigZag32(out, x);
    pushZigZag32(out, y);
    pushZigZag32(out, z);
    out.push_back(10);
    pushString(out, "");
    if (hasFront)
    {
        pushSignSide(out, "FrontText", front);
    }
    if (hasBack)
    {
        pushSignSide(out, "BackText", back);
    }
    pushByteTag(out, "IsWaxed", 0);
    pushTagHeader(out, 4, "LockedForEditingBy");
    out.push_back(0);
    pushStringTag(out, "id", "Sign");
    pushIntTag(out, "x", x);
    pushIntTag(out, "y", y);
    pushIntTag(out, "z", z);
    out.push_back(0);
    return out;
}

std::vector<std::uint8_t> buildOpenSign(std::int32_t x, std::int32_t y, std::int32_t z, bool isFront)
{
    std::vector<std::uint8_t> out;
    pushZigZag32(out, x);
    pushZigZag32(out, y);
    pushZigZag32(out, z);
    out.push_back(isFront ? 1 : 0);
    return out;
}

std::vector<std::string> splitNulLines(const char* data, std::size_t size, std::size_t count)
{
    std::vector<std::string> lines;
    std::size_t              start = 0;
    for (std::size_t index = 0; index < size && lines.size() < count; ++index)
    {
        if (data[index] == '\0')
        {
            lines.emplace_back(data + start, index - start);
            start = index + 1;
        }
    }
    return lines;
}

std::string buildSignWritePayload(const std::array<const char*, 4>& front, const std::array<const char*, 4>& back)
{
    std::string payload;
    for (auto const* line : front)
    {
        payload += line;
        payload.push_back('\0');
    }
    for (auto const* line : back)
    {
        payload += line;
        payload.push_back('\0');
    }
    return payload;
}

struct NativeSignDecoration
{
    std::uint32_t front_color;
    std::uint32_t back_color;
    std::uint8_t  front_glowing;
    std::uint8_t  back_glowing;
    std::uint8_t  waxed;
    std::uint8_t  reserved;
};
static_assert(sizeof(NativeSignDecoration) == 12, "sign decoration ABI changed");
constexpr std::size_t alignUp(std::size_t value, std::size_t alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}

constexpr std::size_t itemFrameCompassOffset =
    alignUp(sizeof(::VanillaBlockActor) + sizeof(::ClockSpriteCalculator), alignof(::CompassSpriteCalculator));
constexpr std::size_t itemFrameItemOffset =
    alignUp(itemFrameCompassOffset + sizeof(::CompassSpriteCalculator) * 2 + sizeof(bool), alignof(::ItemInstance));
static_assert(itemFrameItemOffset == 336, "ItemFrameBlockActor item offset changed");

bool setItemFrameItem(endstone::Block* block, const char* item_id)
{
    if (block == nullptr)
    {
        return false;
    }
    auto const*         core   = static_cast<endstone::core::EndstoneBlock const*>(block);
    ::BlockSource&      source = core->block_source_.get();
    ::BlockActor const* actor  = source.getBlockEntity(core->block_pos_);
    if (actor == nullptr)
    {
        return false;
    }
    auto const type = actor->getType();
    if (type != ::BlockActorType::ItemFrame && type != ::BlockActorType::GlowItemFrame)
    {
        return false;
    }
    endstone::ItemStack stack(endstone::ItemTypeId(item_id), 1, 0);
    auto const*         coreStack = static_cast<endstone::core::EndstoneItemStack const*>(stack.impl_.get());
    auto*               bytes     = reinterpret_cast<unsigned char*>(const_cast<::BlockActor*>(actor));
    std::memcpy(bytes + itemFrameItemOffset, static_cast<void const*>(&coreStack->item_), sizeof(::ItemInstance));
    return true;
}

} // namespace

class ShimSmokePlugin : public endstone::Plugin
{
public:
    void onEnable() override
    {
        std::ofstream out("shim-smoke-result.txt");
        auto&         server = getServer();

        try
        {
            HMODULE self = nullptr;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCSTR>(&pluginAnchor), &self);
            char path[MAX_PATH]{};
            GetModuleFileNameA(self, path, MAX_PATH);
            std::string directory(path);
            const auto  separator = directory.find_last_of("\\/");
            if (separator != std::string::npos)
            {
                directory.resize(separator + 1);
            }

            std::string shimPath = directory + "Hosihikari.Binding.Endstone.Shim.dll";
            auto        shim     = LoadLibraryA(shimPath.c_str());
            if (!shim)
            {
                shimPath = directory + "..\\Hosihikari.Binding.Endstone.Shim.dll";
                shim     = LoadLibraryA(shimPath.c_str());
            }
            if (!shim)
            {
                WIN32_FIND_DATAA data{};
                const auto       search =
                    FindFirstFileA((directory + "Hosihikari.Binding.Endstone.Shim-*.dll").c_str(), &data);
                if (search != INVALID_HANDLE_VALUE)
                {
                    shimPath = directory + data.cFileName;
                    shim     = LoadLibraryA(shimPath.c_str());
                    FindClose(search);
                }
            }
            out << "path=" << shimPath << "\n";
            out << "load=" << (shim ? "ok" : "failed") << "\n";
            if (!shim)
            {
                out << "winerror=" << GetLastError() << "\n";
            }
            if (!shim)
            {
                out << "result=FAIL\n";
                server.shutdown();
                return;
            }

            auto getTable = reinterpret_cast<const HosihikariBindingTableV1* (*)()>(
                GetProcAddress(shim, "hosihikari_get_binding_table_v1"));
            auto getServer = reinterpret_cast<void* (*)()>(GetProcAddress(shim, "hosihikari_endstone_get_server"));
            if (!getTable || !getServer)
            {
                out << "exports=failed\n";
                out << "result=FAIL\n";
                FreeLibrary(shim);
                server.shutdown();
                return;
            }

            out << "exports=ok\n";
            out.flush();
            const auto* table = getTable();
            out << "table=" << (table != nullptr) << "\n";
            out.flush();
            auto* handle = getServer();
            out << "handle=" << (handle != nullptr) << "\n";
            out.flush();
            out << "server.match=" << (handle == &server ? "true" : "false") << "\n";
            out.flush();
            // A direct virtual call first: if this crashes, the vtable the plugin sees is not
            // the one the runtime built, and the shim's slots are not to blame.
            out << "direct.name=" << server.getName() << "\n";
            out.flush();

            const auto* slots =
                reinterpret_cast<void* const*>(reinterpret_cast<const char*>(table) + 2 * sizeof(std::uint32_t));
            out << "idx=" << HS_NAME_INDEX << " slot=" << slots[HS_NAME_INDEX] << "\n";
            out.flush();

            const auto           nameFunction = reinterpret_cast<HosihikariStringView (*)(void*)>(slots[HS_NAME_INDEX]);
            HosihikariStringView nameView{};
            nameView = nameFunction(handle);
            const std::string actualName(nameView.data, nameView.size);
            const auto versionFunction = reinterpret_cast<HosihikariStringView (*)(void*)>(slots[HS_VERSION_INDEX]);
            HosihikariStringView versionView{};
            versionView = versionFunction(handle);
            const std::string actualVersion(versionView.data, versionView.size);

            out << "expected_name=" << server.getName() << "\n";
            out.flush();
            out << "expected_version=" << server.getVersion() << "\n";
            out.flush();
            out << "name=" << actualName << "\n";
            out.flush();
            out << "version=" << actualVersion << "\n";
            out.flush();

            using HashValueFn = std::uint64_t (*)(const void*);
            const endstone::UUID uuid{};
            const auto           shimHash   = reinterpret_cast<HashValueFn>(slots[HS_FUNCTION_HASH_VALUE_INDEX])(&uuid);
            const auto           nativeHash = endstone::hash_value(uuid);
            out << "function.hash=" << (shimHash == nativeHash ? "ok" : "FAIL") << "\n";
            out.flush();

            bool vectorsOk = true;

            using CreateTranslatableFn = void* (*)(const char*, std::size_t, const HosihikariStringView*, std::size_t);
            using CreateArrayTagFn     = void* (*)(const int*, std::size_t);
            using BoolMethodFn         = bool (*)(void*);
            using TextMethodFn         = HosihikariStringView (*)(void*);
            using SizeMethodFn         = std::size_t (*)(void*);
            using DestroyFn            = void (*)(void*);

            const char*          paramText[] = {"alpha", "", "gamma"};
            HosihikariStringView paramViews[3]{};
            for (std::size_t index = 0; index < 3; ++index)
            {
                paramViews[index] = {paramText[index], std::strlen(paramText[index])};
            }

            auto translatable =
                reinterpret_cast<CreateTranslatableFn>(slots[HS_TRANSLATABLE_CREATE_INDEX])("vector", 6, paramViews, 3);
            if (translatable)
            {
                const auto isEmpty  = reinterpret_cast<BoolMethodFn>(slots[HS_TRANSLATABLE_EMPTY_INDEX])(translatable);
                const auto textView = reinterpret_cast<TextMethodFn>(slots[HS_TRANSLATABLE_TEXT_INDEX])(translatable);
                const bool ok       = !isEmpty && std::string(textView.data, textView.size) == "vector";
                out << "translatable.string_vector=" << (ok ? "ok" : "FAIL") << "\n";
                vectorsOk = vectorsOk && ok;
                reinterpret_cast<DestroyFn>(slots[HS_TRANSLATABLE_DESTROY_INDEX])(translatable);
            }
            else
            {
                out << "translatable.string_vector=failed\n";
                vectorsOk = false;
            }

            const int values[] = {4, 5, 6};
            auto      arrayTag = reinterpret_cast<CreateArrayTagFn>(slots[HS_ARRAYTAG_INT_CREATE_INDEX])(values, 3);
            if (arrayTag)
            {
                const bool ok = reinterpret_cast<SizeMethodFn>(slots[HS_ARRAYTAG_INT_SIZE_INDEX])(arrayTag) == 3;
                out << "arraytag.int_vector=" << (ok ? "ok" : "FAIL") << "\n";
                out.flush();
                vectorsOk = vectorsOk && ok;
                reinterpret_cast<DestroyFn>(slots[HS_ARRAYTAG_INT_DESTROY_INDEX])(arrayTag);
            }
            else
            {
                out << "arraytag.int_vector=failed\n";
                vectorsOk = false;
            }

            // CompoundTag methods are declared in one header and defined inline in another;
            // this exercises the members the shim now calls through those inline bodies.
            using CompoundCreateFn   = void* (*)();
            using CompoundContainsFn = bool (*)(void*, const char*, std::size_t);
            bool compoundOk          = false;
            if (auto* compound = reinterpret_cast<CompoundCreateFn>(slots[HS_COMPOUND_CREATE_INDEX])())
            {
                const auto emptyBefore = reinterpret_cast<BoolMethodFn>(slots[HS_COMPOUND_EMPTY_INDEX])(compound);
                const auto hasKey =
                    reinterpret_cast<CompoundContainsFn>(slots[HS_COMPOUND_CONTAINS_INDEX])(compound, "hosihikari", 10);
                reinterpret_cast<void (*)(void*)>(slots[HS_COMPOUND_CLEAR_INDEX])(compound);
                const auto emptyAfter = reinterpret_cast<BoolMethodFn>(slots[HS_COMPOUND_EMPTY_INDEX])(compound);
                compoundOk            = emptyBefore && !hasKey && emptyAfter;
                reinterpret_cast<DestroyFn>(slots[HS_COMPOUND_DESTROY_INDEX])(compound);
            }

            out << "nbt.compound=" << (compoundOk ? "ok" : "FAIL") << "\n";

            out << "sec.plugin_manager\n";
            out.flush();
            using GetPluginManagerFn = void* (*)(void*);
            using GetPluginsFn       = HosihikariArrayView (*)(void*);
            auto pluginManager = reinterpret_cast<GetPluginManagerFn>(slots[HS_SERVER_PLUGIN_MANAGER_INDEX])(handle);
            bool pluginsOk     = false;
            if (pluginManager)
            {
                const auto plugins =
                    reinterpret_cast<GetPluginsFn>(slots[HS_PLUGIN_MANAGER_PLUGINS_INDEX])(pluginManager);
                const auto items = static_cast<void* const*>(const_cast<void*>(plugins.data));
                pluginsOk        = plugins.size >= 1;
                for (std::size_t index = 0; index < plugins.size; ++index)
                {
                    pluginsOk = pluginsOk && items[index] != nullptr;
                }
            }

            out << "plugin_manager.plugin_vector=" << (pluginsOk ? "ok" : "FAIL") << "\n";

            out << "sec.scoreboard\n";
            out.flush();
            using CreateScoreboardFn = HosihikariSharedHandle (*)(void*);
            using ClearSlotFn        = void (*)(void*, std::int32_t);
            using GetObjectivesFn    = HosihikariArrayView (*)(void*);
            auto shared       = reinterpret_cast<CreateScoreboardFn>(slots[HS_SERVER_CREATE_SCOREBOARD_INDEX])(handle);
            bool sharedOk     = shared.holder != nullptr && shared.target != nullptr && shared.release != nullptr;
            bool objectivesOk = false;
            if (sharedOk)
            {
                reinterpret_cast<ClearSlotFn>(slots[HS_SCOREBOARD_CLEAR_SLOT_INDEX])(shared.target, 0);
                const auto objectives =
                    reinterpret_cast<GetObjectivesFn>(slots[HS_SCOREBOARD_OBJECTIVES_INDEX])(shared.target);
                objectivesOk = objectives.size == 0;
                shared.release(shared.holder);
            }

            out << "scoreboard.shared_handle=" << (sharedOk ? "ok" : "FAIL") << "\n";
            out << "scoreboard.owned_array=" << (objectivesOk ? "ok" : "FAIL") << "\n";

            out << "sec.ban_list\n";
            out.flush();
            using GetBanListFn    = void* (*)(void*);
            using GetBanEntriesFn = HosihikariArrayView (*)(void*);
            out << "sec.ban_entry\n";
            out.flush();
            using GetBanEntryFn = HosihikariSharedHandle (*)(void*, const char*, std::size_t);
            using AddBanFn      = HosihikariSharedHandle (*)(void*, const char*, std::size_t, const char*, std::size_t,
                                                        std::int64_t, const char*, std::size_t, bool, bool);
            using RemoveBanFn   = void (*)(void*, const char*, std::size_t);
            using IsBannedFn    = bool (*)(void*, const char*, std::size_t);
            bool containersOk   = false;
            bool banRoundTripOk = false;
            if (auto* banList = reinterpret_cast<GetBanListFn>(slots[HS_SERVER_BAN_LIST_INDEX])(handle))
            {
                const auto entries     = reinterpret_cast<GetBanEntriesFn>(slots[HS_PLAYER_BAN_ENTRIES_INDEX])(banList);
                containersOk           = true;
                const auto sharedItems = static_cast<HosihikariSharedHandle const*>(entries.data);
                for (std::size_t index = 0; index < entries.size; ++index)
                {
                    if (sharedItems[index].release == nullptr)
                    {
                        containersOk = false;
                        continue;
                    }

                    sharedItems[index].release(sharedItems[index].holder);
                }

                auto missing = reinterpret_cast<GetBanEntryFn>(
                    slots[HS_PLAYER_BAN_ENTRY_INDEX])(banList, "hosihikari-missing", 18);
                containersOk = containersOk && missing.holder == nullptr && missing.release == nullptr;
                if (missing.release)
                {
                    missing.release(missing.holder);
                }

                const char*       banName     = "hosihikari-smoke-ban";
                const std::size_t banNameSize = std::strlen(banName);
                const auto        removeBan   = reinterpret_cast<RemoveBanFn>(slots[HS_PLAYER_BAN_REMOVE_INDEX]);
                const auto        isBanned    = reinterpret_cast<IsBannedFn>(slots[HS_PLAYER_BANNED_INDEX]);
                removeBan(banList, banName, banNameSize);
                auto added =
                    reinterpret_cast<AddBanFn>(slots[HS_PLAYER_BAN_ADD_INDEX])(banList, banName, banNameSize, "smoke",
                                                                               5, 60, "hosihikari", 10, true, true);
                banRoundTripOk = added.holder != nullptr && added.target != nullptr;
                if (added.release)
                {
                    added.release(added.holder);
                }

                auto fetched =
                    reinterpret_cast<GetBanEntryFn>(slots[HS_PLAYER_BAN_ENTRY_INDEX])(banList, banName, banNameSize);
                banRoundTripOk = banRoundTripOk && fetched.holder != nullptr;
                if (fetched.release)
                {
                    fetched.release(fetched.holder);
                }

                banRoundTripOk = banRoundTripOk && isBanned(banList, banName, banNameSize);
                removeBan(banList, banName, banNameSize);
                banRoundTripOk = banRoundTripOk && !isBanned(banList, banName, banNameSize);
            }

            out << "ban_list.shared_array=" << (containersOk ? "ok" : "FAIL") << "\n";
            out << "ban_list.add_remove=" << (banRoundTripOk ? "ok" : "FAIL") << "\n";
            out << "sec.item_meta\n";
            out.flush();

            using GetItemFactoryFn = void* (*)(void*);
            using GetItemMetaFn    = void* (*)(void*, void*);
            using AddEnchantFn     = bool (*)(void*, void*, std::int32_t, bool);
            using GetEnchantsFn    = HosihikariArrayView (*)(void*);
            bool itemMetaMapOk     = false;
            if (auto* factory = reinterpret_cast<GetItemFactoryFn>(slots[HS_SERVER_ITEM_FACTORY_INDEX])(handle))
            {
                endstone::ItemTypeId itemType("minecraft:diamond_sword");
                auto* meta = reinterpret_cast<GetItemMetaFn>(slots[HS_ITEM_FACTORY_GET_META_INDEX])(factory, &itemType);
                if (meta)
                {
                    endstone::EnchantmentId enchantment("minecraft:sharpness");
                    const bool              added = reinterpret_cast<AddEnchantFn>(
                        slots[HS_ITEM_META_ADD_ENCHANT_INDEX])(meta, &enchantment, 5, true);
                    const auto enchants = reinterpret_cast<GetEnchantsFn>(slots[HS_ITEM_META_GET_ENCHANTS_INDEX])(meta);
                    const auto* entries = static_cast<HosihikariMapEntry const*>(enchants.data);
                    itemMetaMapOk =
                        added && enchants.size == 1 && entries[0].key != 0 && static_cast<int>(entries[0].value) == 5;
                    reinterpret_cast<DestroyFn>(slots[HS_ITEM_META_DESTROY_INDEX])(meta);
                }
            }

            out << "item_meta.map=" << (itemMetaMapOk ? "ok" : "FAIL") << "\n";

            using ModalAddControlFn       = void* (*)(void*, void*);
            using ModalGetControlsFn      = HosihikariArrayView (*)(void*);
            using VariantCreateDropdownFn = void* (*)(void*);
            using VariantReadIndexFn      = std::int32_t (*)(void*);
            using VariantAsDropdownFn     = void* (*)(void*);
            bool modalControlOk           = false;
            {
                endstone::ModalForm modal;
                endstone::Dropdown  dropdown;
                auto*               control = reinterpret_cast<VariantCreateDropdownFn>(
                    slots[HS_CONTROL_VARIANT_CREATE_DROPDOWN_INDEX])(&dropdown);
                if (control)
                {
                    auto* added =
                        reinterpret_cast<ModalAddControlFn>(slots[HS_MODAL_FORM_ADD_CONTROL_INDEX])(&modal, control);
                    // getControls() returns a vector; the shim hands back its address, so the
                    // slot is a pointer-returning function, not an ArrayView.
                    using GetControlsPtrFn = const void* (*)(void*);
                    const auto* controls   = reinterpret_cast<const std::vector<endstone::ModalForm::Control>*>(
                        reinterpret_cast<GetControlsPtrFn>(slots[HS_MODAL_FORM_GET_CONTROLS_INDEX])(&modal));
                    // Elements are Control (a std::variant) stored inline, so the slot needs the
                    // element address; reading the vector's first word is not the element itself.
                    const void* item0 = controls != nullptr && controls->size() == 1 ? &(*controls)[0] : nullptr;
                    modalControlOk    = added != nullptr && item0 != nullptr &&
                                     reinterpret_cast<VariantReadIndexFn>(slots[HS_CONTROL_VARIANT_INDEX_INDEX])(
                                         const_cast<void*>(item0)) == 0;
                    if (controls != nullptr && controls->size() == 1 && item0 != nullptr)
                    {
                        auto* copy = reinterpret_cast<VariantAsDropdownFn>(slots[HS_CONTROL_VARIANT_AS_DROPDOWN_INDEX])(
                            const_cast<void*>(item0));
                        modalControlOk = modalControlOk && copy != nullptr;
                        if (copy)
                        {
                            reinterpret_cast<DestroyFn>(slots[HS_DROPDOWN_DESTROY_INDEX])(copy);
                        }
                    }
                    if (controls != nullptr)
                    {
                        // Elements are stored inline in the form's own vector, not heap nodes,
                        // so the variant destroy slot (which deletes) must not be applied to them.
                    }
                    reinterpret_cast<DestroyFn>(slots[HS_CONTROL_VARIANT_DESTROY_INDEX])(control);
                }
            }

            out << "sec.modal_form\n";
            out.flush();
            out << "modal_form.controls=" << (modalControlOk ? "ok" : "FAIL") << "\n";

            using PermissionCreateFn =
                void* (*)(const char*, std::size_t, const char*, std::size_t, std::int32_t, HosihikariArrayView);
            using GetChildrenFn  = HosihikariArrayView (*)(void*);
            bool permissionMapOk = false;
            {
                const std::string  permissionName = "hosihikari.smoke.permission";
                const std::string  description    = "smoke";
                const char*        childName      = "child";
                HosihikariMapEntry children[1]{};
                children[0].key     = reinterpret_cast<std::uint64_t>(childName);
                children[0].keySize = std::strlen(childName);
                children[0].value   = 1;
                auto* permission    = reinterpret_cast<PermissionCreateFn>(
                    slots[HS_PERMISSION_CREATE_INDEX])(permissionName.data(), permissionName.size(), description.data(),
                                                       description.size(), 1, HosihikariArrayView{children, 1});
                if (permission)
                {
                    const auto result =
                        reinterpret_cast<GetChildrenFn>(slots[HS_PERMISSION_GET_CHILDREN_INDEX])(permission);
                    const auto* entries = static_cast<HosihikariMapEntry const*>(result.data);
                    permissionMapOk =
                        result.size == 1 && entries[0].keySize == std::strlen(childName) &&
                        std::string(reinterpret_cast<const char*>(entries[0].key), entries[0].keySize) == childName &&
                        entries[0].value != 0;
                    reinterpret_cast<DestroyFn>(slots[HS_PERMISSION_DESTROY_INDEX])(permission);
                }
            }

            out << "sec.permission\n";
            out.flush();
            out << "permission.map=" << (permissionMapOk ? "ok" : "FAIL") << "\n";

            using AddPermissionFn  = void* (*)(void*, void*);
            using PermissionNameFn = HosihikariStringView (*)(void*);
            bool uniquePtrParamOk  = false;
            if (pluginManager)
            {
                const std::string addedName       = "hosihikari.smoke.unique_ptr";
                auto*             addedPermission = reinterpret_cast<PermissionCreateFn>(
                    slots[HS_PERMISSION_CREATE_INDEX])(addedName.data(), addedName.size(), "", 0, 1,
                                                       HosihikariArrayView{nullptr, 0});
                if (addedPermission)
                {
                    auto* registered = reinterpret_cast<AddPermissionFn>(
                        slots[HS_PLUGIN_MANAGER_ADD_PERMISSION_INDEX])(pluginManager, addedPermission);
                    if (registered)
                    {
                        const auto view =
                            reinterpret_cast<PermissionNameFn>(slots[HS_PERMISSION_NAME_INDEX])(registered);
                        uniquePtrParamOk = std::string(view.data, view.size) == addedName;
                    }
                }
            }

            out << "sec.unique_ptr\n";
            out.flush();
            out << "unique_ptr.param=" << (uniquePtrParamOk ? "ok" : "FAIL") << "\n";

            using CommandCreateFn =
                void* (*)(const char*, std::size_t, const char*, std::size_t, const HosihikariStringView*, std::size_t,
                          const HosihikariStringView*, std::size_t, const HosihikariStringView*, std::size_t);
            using CommandAliasesFn = HosihikariArrayView (*)(void*);
            bool multiVectorOk     = false;
            {
                const std::string    commandName        = "hosihikari-smoke";
                const std::string    commandDescription = "multi vector";
                const char*          usageText[]        = {"/hosihikari-smoke"};
                const char*          aliasText[]        = {"smoke-a", "smoke-b"};
                const char*          permissionText[]   = {"hosihikari.smoke"};
                HosihikariStringView usages[1]          = {{usageText[0], std::strlen(usageText[0])}};
                HosihikariStringView aliases[2]         = {
                    {aliasText[0], std::strlen(aliasText[0])},
                    {aliasText[1], std::strlen(aliasText[1])},
                };
                HosihikariStringView permissions[1] = {{permissionText[0], std::strlen(permissionText[0])}};
                auto*                command        = reinterpret_cast<CommandCreateFn>(
                    slots[HS_COMMAND_CREATE_INDEX])(commandName.data(), commandName.size(), commandDescription.data(),
                                                    commandDescription.size(), usages, 1, aliases, 2, permissions, 1);
                if (command)
                {
                    const auto result =
                        reinterpret_cast<CommandAliasesFn>(slots[HS_COMMAND_GET_ALIASES_INDEX])(command);
                    const auto* items = static_cast<HosihikariStringView const*>(result.data);
                    multiVectorOk     = result.size == 2 && std::string(items[0].data, items[0].size) == "smoke-a" &&
                                    std::string(items[1].data, items[1].size) == "smoke-b";
                    reinterpret_cast<DestroyFn>(slots[HS_COMMAND_DESTROY_INDEX])(command);
                }
            }

            out << "sec.multi_vector\n";
            out.flush();
            out << "multi_vector.ctor=" << (multiVectorOk ? "ok" : "FAIL") << "\n";

            using IdentifierCreateFn = void* (*)(const char*, std::size_t);
            using IdentifierStringFn = HosihikariStringView (*)(void*);
            bool borrowedStringOk    = false;
            {
                const std::string itemTypeName = "minecraft:diamond_sword";
                auto*             itemType     = reinterpret_cast<IdentifierCreateFn>(
                    slots[HS_ITEM_TYPE_ID_CREATE_INDEX])(itemTypeName.data(), itemTypeName.size());
                if (itemType)
                {
                    const auto key   = reinterpret_cast<IdentifierStringFn>(slots[HS_ITEM_TYPE_ID_KEY_INDEX])(itemType);
                    borrowedStringOk = std::string(key.data, key.size) == "diamond_sword";
                    if (auto* factory = reinterpret_cast<GetItemFactoryFn>(slots[HS_SERVER_ITEM_FACTORY_INDEX])(handle))
                    {
                        auto* meta =
                            reinterpret_cast<GetItemMetaFn>(slots[HS_ITEM_FACTORY_GET_META_INDEX])(factory, itemType);
                        borrowedStringOk = borrowedStringOk && meta != nullptr;
                        if (meta)
                        {
                            reinterpret_cast<DestroyFn>(slots[HS_ITEM_META_DESTROY_INDEX])(meta);
                        }
                    }
                    reinterpret_cast<DestroyFn>(slots[HS_ITEM_TYPE_ID_DESTROY_INDEX])(itemType);
                }
            }

            out << "sec.borrowed_string\n";
            out.flush();
            out << "borrowed_string.ctor=" << (borrowedStringOk ? "ok" : "FAIL") << "\n";

            using ItemStackCreateFn = void* (*)(void*, int, int);
            using ItemStackIntFn    = int (*)(void*);
            using ItemStackAssignFn = void* (*)(void*, void*);
            bool itemStackAssignOk  = false;
            {
                const std::string itemTypeName = "minecraft:diamond_sword";
                auto*             itemType     = reinterpret_cast<IdentifierCreateFn>(
                    slots[HS_ITEM_TYPE_ID_CREATE_INDEX])(itemTypeName.data(), itemTypeName.size());
                if (itemType)
                {
                    auto* target =
                        reinterpret_cast<ItemStackCreateFn>(slots[HS_ITEM_STACK_CREATE_INDEX])(itemType, 1, 0);
                    auto* source =
                        reinterpret_cast<ItemStackCreateFn>(slots[HS_ITEM_STACK_CREATE_INDEX])(itemType, 7, 3);
                    if (target && source)
                    {
                        reinterpret_cast<ItemStackAssignFn>(slots[HS_ITEM_STACK_ASSIGN_INDEX])(target, source);
                        itemStackAssignOk =
                            reinterpret_cast<ItemStackIntFn>(slots[HS_ITEM_STACK_GET_AMOUNT_INDEX])(target) == 7 &&
                            reinterpret_cast<ItemStackIntFn>(slots[HS_ITEM_STACK_GET_DATA_INDEX])(target) == 3;
                    }
                    if (source)
                    {
                        reinterpret_cast<DestroyFn>(slots[HS_ITEM_STACK_DESTROY_INDEX])(source);
                    }
                    if (target)
                    {
                        reinterpret_cast<DestroyFn>(slots[HS_ITEM_STACK_DESTROY_INDEX])(target);
                    }
                    reinterpret_cast<DestroyFn>(slots[HS_ITEM_TYPE_ID_DESTROY_INDEX])(itemType);
                }
            }

            out << "sec.assignment\n";
            out.flush();
            out << "assignment.operator=" << (itemStackAssignOk ? "ok" : "FAIL") << "\n";

            out << "sec.block_data\n";
            out.flush();
            using CreateBlockDataFn = void* (*)(void*, const char*, std::size_t, HosihikariArrayView);
            using GetBlockStatesFn  = HosihikariArrayView (*)(void*);
            using VariantAsBoolFn   = bool (*)(void*);
            bool blockStateMapOk    = false;
            {
                const std::string                    blockType  = "minecraft:oak_leaves";
                const std::string                    stateKey   = "persistent_bit";
                std::variant<bool, std::string, int> stateValue = true;
                HosihikariMapEntry                   states[1]{};
                states[0].key     = reinterpret_cast<std::uint64_t>(stateKey.data());
                states[0].keySize = stateKey.size();
                states[0].value   = reinterpret_cast<std::uint64_t>(&stateValue);
                auto* blockData   = reinterpret_cast<CreateBlockDataFn>(
                    slots[HS_SERVER_CREATE_BLOCK_DATA_INDEX])(handle, blockType.data(), blockType.size(),
                                                              HosihikariArrayView{states, 1});
                if (blockData)
                {
                    const auto result =
                        reinterpret_cast<GetBlockStatesFn>(slots[HS_BLOCK_DATA_GET_BLOCK_STATES_INDEX])(blockData);
                    const auto* entries = static_cast<HosihikariMapEntry const*>(result.data);
                    for (std::size_t index = 0; index < result.size; ++index)
                    {
                        auto* state = reinterpret_cast<void*>(entries[index].value);
                        if (entries[index].keySize == stateKey.size() &&
                            std::string(reinterpret_cast<const char*>(entries[index].key), entries[index].keySize) ==
                                stateKey)
                        {
                            blockStateMapOk =
                                state != nullptr &&
                                reinterpret_cast<VariantReadIndexFn>(slots[HS_BOOL_VARIANT_INDEX_INDEX])(state) == 0 &&
                                reinterpret_cast<VariantAsBoolFn>(slots[HS_BOOL_VARIANT_AS_BOOL_INDEX])(state);
                        }
                        if (state)
                        {
                            reinterpret_cast<DestroyFn>(slots[HS_BOOL_VARIANT_DESTROY_INDEX])(state);
                        }
                    }
                    reinterpret_cast<DestroyFn>(slots[HS_BLOCK_DATA_DESTROY_INDEX])(blockData);
                }
            }

            out << "block_data.map=" << (blockStateMapOk ? "ok" : "FAIL") << "\n";

            using GetCommandSenderFn    = void* (*)(void*);
            using WrapperCreateFn       = void* (*)(void*, void*, void*, void*, void*, void*, void*);
            using IntMethodFn           = std::int32_t (*)(void*);
            using GetNameFn             = HosihikariStringView (*)(void*);
            using CastFn                = void* (*)(void*);
            bool mutableReferenceCtorOk = false;
            bool inheritanceCastOk      = false;
            bool transitiveCastOk       = false;
            if (auto* sender = reinterpret_cast<GetCommandSenderFn>(slots[HS_SERVER_COMMAND_SENDER_INDEX])(handle))
            {
                auto* wrapper = reinterpret_cast<WrapperCreateFn>(
                    slots[HS_COMMAND_SENDER_WRAPPER_CREATE_INDEX])(sender, reinterpret_cast<void*>(&smokeNoopMessage),
                                                                   nullptr, nullptr,
                                                                   reinterpret_cast<void*>(&smokeNoopMessage), nullptr,
                                                                   nullptr);
                if (wrapper)
                {
                    const auto senderLevel =
                        reinterpret_cast<IntMethodFn>(slots[HS_PERMISSIBLE_PERMISSION_LEVEL_INDEX])(sender);
                    const auto wrapperLevel =
                        reinterpret_cast<IntMethodFn>(slots[HS_COMMAND_SENDER_WRAPPER_PERMISSION_LEVEL_INDEX])(wrapper);
                    const auto senderName = reinterpret_cast<GetNameFn>(slots[HS_COMMAND_SENDER_NAME_INDEX])(sender);
                    const auto wrapperName =
                        reinterpret_cast<GetNameFn>(slots[HS_COMMAND_SENDER_WRAPPER_NAME_INDEX])(wrapper);
                    mutableReferenceCtorOk =
                        senderLevel == wrapperLevel && std::string(senderName.data, senderName.size) ==
                                                           std::string(wrapperName.data, wrapperName.size);

                    auto* upcast =
                        reinterpret_cast<CastFn>(slots[HS_COMMAND_SENDER_WRAPPER_AS_COMMAND_SENDER_INDEX])(wrapper);
                    auto* roundtrip = reinterpret_cast<CastFn>(slots[HS_COMMAND_SENDER_TRY_AS_WRAPPER_INDEX])(upcast);
                    auto* notActor  = reinterpret_cast<CastFn>(slots[HS_COMMAND_SENDER_TRY_AS_ACTOR_INDEX])(sender);
                    const auto upcastName =
                        upcast ? reinterpret_cast<GetNameFn>(slots[HS_COMMAND_SENDER_NAME_INDEX])(upcast)
                               : HosihikariStringView{};
                    inheritanceCastOk =
                        upcast != nullptr && roundtrip == wrapper && notActor == nullptr &&
                        std::string(upcastName.data, upcastName.size) == std::string(senderName.data, senderName.size);

                    auto* permissible = reinterpret_cast<CastFn>(slots[HS_WRAPPER_AS_PERMISSIBLE_INDEX])(wrapper);
                    auto* permissibleRoundtrip =
                        reinterpret_cast<CastFn>(slots[HS_PERMISSIBLE_TRY_AS_WRAPPER_INDEX])(permissible);
                    auto* nativePermissible =
                        static_cast<endstone::Permissible*>(static_cast<endstone::CommandSenderWrapper*>(wrapper));
                    transitiveCastOk =
                        permissible != nullptr && permissible == nativePermissible && permissibleRoundtrip == wrapper;
                    reinterpret_cast<DestroyFn>(slots[HS_COMMAND_SENDER_WRAPPER_DESTROY_INDEX])(wrapper);
                }
            }

            out << "sec.mutable_ref\n";
            out.flush();
            out << "mutable_reference.ctor=" << (mutableReferenceCtorOk ? "ok" : "FAIL") << "\n";
            out << "inheritance.cast=" << (inheritanceCastOk ? "ok" : "FAIL") << "\n";
            out << "inheritance.transitive=" << (transitiveCastOk ? "ok" : "FAIL") << "\n";

            using CreateActionFormFn    = void* (*)();
            using SetContentFn          = void* (*)(void*, void*);
            using GetContentFn          = void* (*)(void*);
            using VariantCreateStringFn = void* (*)(const char*, std::size_t);
            using VariantIndexFn        = std::int32_t (*)(void*);
            using VariantGetStringFn    = HosihikariStringView (*)(void*);
            using DestroyFn             = void (*)(void*);

            auto* actionForm = reinterpret_cast<CreateActionFormFn>(slots[HS_ACTION_FORM_CREATE_INDEX])();
            auto* content = reinterpret_cast<VariantCreateStringFn>(slots[HS_VARIANT_CREATE_STRING_INDEX])("hello", 5);
            bool  variantOk = actionForm != nullptr && content != nullptr;
            if (variantOk)
            {
                reinterpret_cast<SetContentFn>(slots[HS_ACTION_FORM_SET_CONTENT_INDEX])(actionForm, content);
                auto* returned = reinterpret_cast<GetContentFn>(slots[HS_ACTION_FORM_GET_CONTENT_INDEX])(actionForm);
                variantOk      = returned != nullptr &&
                            reinterpret_cast<VariantIndexFn>(slots[HS_VARIANT_INDEX_INDEX])(returned) == 0;
                if (variantOk)
                {
                    const auto text =
                        reinterpret_cast<VariantGetStringFn>(slots[HS_VARIANT_GET_STRING_INDEX])(returned);
                    variantOk = std::string(text.data, text.size) == "hello";
                }

                if (returned)
                {
                    reinterpret_cast<DestroyFn>(slots[HS_VARIANT_DESTROY_INDEX])(returned);
                }
            }

            using SetOnSubmitFn  = void* (*)(void*, void*, void*, void*);
            using GetOnSubmitFn  = void* (*)(void*);
            using InvokeSubmitFn = void (*)(void*, void*, std::int32_t);
            bool callableOk      = false;
            if (actionForm)
            {
                reinterpret_cast<SetOnSubmitFn>(
                    slots[HS_ACTION_FORM_SET_ON_SUBMIT_INDEX])(actionForm, reinterpret_cast<void*>(&smokeSubmit),
                                                               nullptr, reinterpret_cast<void*>(&smokeSubmitRelease));
                auto* submit = reinterpret_cast<GetOnSubmitFn>(slots[HS_ACTION_FORM_GET_ON_SUBMIT_INDEX])(actionForm);
                if (submit)
                {
                    reinterpret_cast<InvokeSubmitFn>(slots[HS_CALLABLE_INVOKE_INDEX])(submit, nullptr, 0);
                    callableOk = g_submitCalls == 1;
                    reinterpret_cast<DestroyFn>(slots[HS_CALLABLE_DESTROY_INDEX])(submit);
                }
            }

            if (content)
            {
                reinterpret_cast<DestroyFn>(slots[HS_VARIANT_DESTROY_INDEX])(content);
            }

            if (actionForm)
            {
                reinterpret_cast<DestroyFn>(slots[HS_ACTION_FORM_DESTROY_INDEX])(actionForm);
            }

            callableOk = callableOk && g_submitReleases == 1;
            out << "sec.action_form\n";
            out.flush();
            out << "action_form.string_variant=" << (variantOk ? "ok" : "FAIL") << "\n";
            out << "callable.round_trip=" << (callableOk ? "ok" : "FAIL") << "\n";

            const bool baseOk = actualName == server.getName() && actualVersion == server.getVersion() && vectorsOk &&
                                compoundOk && pluginsOk && sharedOk && objectivesOk && containersOk && banRoundTripOk &&
                                variantOk && callableOk;
            // No players are online during the smoke and spawn chunks are not loaded during
            // onEnable, so force-load an area around the world spawn with a ticking area and
            // run the block inventory check from the scheduler once chunks exist.
            server.dispatchCommand(server.getCommandSender(), "tickingarea remove smoke_inv");
            server.dispatchCommand(server.getCommandSender(), "tickingarea add -94 64 4 -94 64 4 smoke_inv");
            auto attempts = std::make_shared<int>(0);
            auto body     = std::make_shared<std::function<void()>>();
            *body         = [this, shim, baseOk, attempts, body]() {
                {
                    auto& server = this->getServer();
                    auto* overworld =
                        server.getLevel() != nullptr ? server.getLevel()->getDimension("Overworld") : nullptr;
                    if (overworld != nullptr && overworld->getLoadedChunks().empty() && *attempts < 40)
                    {
                        ++*attempts;
                        server.getScheduler().runTaskLater(*this, *body, 20);
                        return;
                    }
                }
                std::ofstream out("shim-smoke-result.txt", std::ios::app);
                try
                {
                    auto& server = this->getServer();
                    out << "sec.block_inventory\n";
                    out.flush();
                    using BlockInvokeFn = int (*)(const char*, std::size_t, std::int32_t, std::int32_t, std::int32_t,
                                                  const char*, std::size_t, std::int32_t, std::int32_t*);
                    using BlockInvokeErrorFn = const char* (*)();
                    bool blockInventoryOk    = false;
                    bool signBridgeOk        = false;
                    bool entityContainerOk   = false;
                    bool bridgesOk           = false;
                    auto blockAdd            = reinterpret_cast<BlockInvokeFn>(
                        GetProcAddress(shim, "hosihikari_endstone_block_inventory_add"));
                    auto blockRemove = reinterpret_cast<BlockInvokeFn>(
                        GetProcAddress(shim, "hosihikari_endstone_block_inventory_remove"));
                    auto blockError = reinterpret_cast<BlockInvokeErrorFn>(
                        GetProcAddress(shim, "hosihikari_endstone_block_inventory_last_error"));
                    if (blockAdd && blockRemove && blockError && server.getLevel() != nullptr)
                    {
                        auto*        overworld = server.getLevel()->getDimension("Overworld");
                        std::int32_t bx = -94, by = 64, bz = 4;
                        std::string  placeResult = "no_dimension";
                        if (overworld != nullptr)
                        {
                            auto chunks = overworld->getLoadedChunks();
                            out << "block_inventory.chunks=" << chunks.size() << "\n";
                            out.flush();
                            if (!chunks.empty())
                            {
                                bx = chunks[0]->getX() * 16 + 8;
                                bz = chunks[0]->getZ() * 16 + 8;
                            }
                            if (auto chestBlock = overworld->getBlockAt(bx, by, bz))
                            {
                                chestBlock->setType("minecraft:chest");
                                placeResult = overworld->getBlockAt(bx, by, bz)->getType();
                            }
                        }
                        out << "block_inventory.place=" << placeResult << " at " << bx << "," << by << "," << bz
                            << "\n";
                        out.flush();

                        auto call = [&](bool add, const char* world, const char* item, int amount, int* changed) {
                            return (add ? blockAdd : blockRemove)(world, std::strlen(world), bx, by, bz, item,
                                                                  std::strlen(item), amount, changed);
                        };

                        bool        stepsOk = true;
                        const char* world   = "Overworld";
                        const char* dirt    = "minecraft:dirt";
                        const char* sword   = "minecraft:diamond_sword";
                        auto        step = [&](const char* name, bool add, const char* w, const char* item, int amount,
                                        int expectedStatus, int expectedChanged) {
                            int        value  = -1;
                            const int  status = call(add, w, item, amount, &value);
                            const bool ok     = status == expectedStatus && value == expectedChanged;
                            out << "block_inventory." << name << "=" << (ok ? "ok" : "FAIL") << " status=" << status
                                << " changed=" << value << "\n";
                            out.flush();
                            stepsOk = stepsOk && ok;
                        };

                        step("add_10", true, world, dirt, 10, 0, 10);
                        step("add_54", true, world, dirt, 54, 0, 54);
                        step("add_10b", true, world, dirt, 10, 0, 10);
                        step("add_full_fill", true, world, dirt, 2000, 0, 1654);
                        step("add_full", true, world, dirt, 1, 0, 0);
                        step("remove_5", false, world, dirt, 5, 0, 5);
                        step("remove_all", false, world, dirt, 5000, 0, 1723);
                        step("remove_empty", false, world, dirt, 1, 0, 0);
                        step("add_sword_2", true, world, sword, 2, 0, 2);
                        step("remove_sword_1", false, world, sword, 1, 0, 1);
                        step("remove_sword_rest", false, world, sword, 5, 0, 1);
                        step("case_insensitive", true, "overworld", dirt, 1, 0, 1);
                        step("case_insensitive_remove", false, "overworld", dirt, 1, 0, 1);
                        step("zero_amount", true, world, dirt, 0, 0, 0);
                        step("unknown_world", true, "NotAWorld", dirt, 1, 2, 0);
                        step("unknown_item", true, world, "minecraft:not_an_item", 1, 4, 0);
                        step("negative_amount", true, world, dirt, -1, 1, 0);
                        step("air", true, world, "minecraft:air", 1, 1, 0);

                        {
                            int       value = -1;
                            const int status =
                                blockAdd(world, std::strlen(world), bx, by + 1, bz, dirt, std::strlen(dirt), 1, &value);
                            const bool ok = status == 3 && value == 0;
                            out << "block_inventory.not_container=" << (ok ? "ok" : "FAIL") << " status=" << status
                                << "\n";
                            out.flush();
                            stepsOk = stepsOk && ok;
                        }

                        const char* errorText = blockError();
                        out << "block_inventory.error=" << (errorText != nullptr ? errorText : "") << "\n";
                        out.flush();
                        stepsOk = stepsOk && errorText != nullptr && errorText[0] != '\0';

                        if (overworld != nullptr)
                        {
                            if (auto cleanup = overworld->getBlockAt(bx, by, bz))
                            {
                                cleanup->setType("minecraft:air");
                            }
                        }

                        blockInventoryOk = stepsOk && placeResult == "minecraft:chest";

                        out << "sec.sign\n";
                        out.flush();
                        using SignReadFn  = int (*)(const char*, std::size_t, std::int32_t, std::int32_t, std::int32_t,
                                                   char*, std::size_t, std::size_t*);
                        using SignWriteFn = int (*)(const char*, std::size_t, std::int32_t, std::int32_t, std::int32_t,
                                                    const char*, std::size_t);
                        using SignReadDecorationFn = int (*)(const char*, std::size_t, std::int32_t, std::int32_t,
                                                             std::int32_t, NativeSignDecoration*);
                        using SignWriteDecorationFn =
                            int (*)(const char*, std::size_t, std::int32_t, std::int32_t, std::int32_t,
                                    const NativeSignDecoration*, const char*, std::size_t);
                        using SignErrorFn  = const char* (*)();
                        using ActorStateFn = int (*)(const void*, int*);
                        auto signRead =
                            reinterpret_cast<SignReadFn>(GetProcAddress(shim, "hosihikari_endstone_sign_read"));
                        auto signWrite =
                            reinterpret_cast<SignWriteFn>(GetProcAddress(shim, "hosihikari_endstone_sign_write"));
                        auto signReadDecoration = reinterpret_cast<SignReadDecorationFn>(
                            GetProcAddress(shim, "hosihikari_endstone_sign_read_decoration"));
                        auto signWriteDecoration = reinterpret_cast<SignWriteDecorationFn>(
                            GetProcAddress(shim, "hosihikari_endstone_sign_write_decoration"));
                        auto signError =
                            reinterpret_cast<SignErrorFn>(GetProcAddress(shim, "hosihikari_endstone_sign_last_error"));
                        auto actorState =
                            reinterpret_cast<ActorStateFn>(GetProcAddress(shim, "hosihikari_endstone_actor_state"));
                        auto actorStateError = reinterpret_cast<SignErrorFn>(
                            GetProcAddress(shim, "hosihikari_endstone_actor_state_last_error"));
                        bool signApiOk = signRead && signWrite && signReadDecoration && signWriteDecoration &&
                                         signError && actorState && actorStateError && overworld != nullptr;
                        out << "sign.exports=" << (signApiOk ? "ok" : "FAIL") << "\n";
                        out.flush();
                        bool readOk       = false;
                        bool signWriteOk  = false;
                        bool defaultDecOk = false;
                        bool decorationOk = false;
                        bool actorOk      = false;
                        if (signApiOk)
                        {
                            const char* world = "Overworld";
                            if (auto signBlock = overworld->getBlockAt(bx, by, bz))
                            {
                                signBlock->setType("minecraft:standing_sign");
                            }
                            std::string signType = overworld->getBlockAt(bx, by, bz)->getType();
                            out << "sign.place=" << signType << "\n";
                            out.flush();

                            std::size_t need    = 0;
                            const int   querySt = signRead(world, std::strlen(world), bx, by, bz, nullptr, 0, &need);
                            std::vector<char> buffer(need ? need : 1, 'x');
                            std::size_t       filled = 0;
                            const int         readSt =
                                signRead(world, std::strlen(world), bx, by, bz, buffer.data(), buffer.size(), &filled);
                            bool allZero = filled == 8;
                            for (std::size_t index = 0; index < filled; ++index)
                            {
                                allZero = allZero && buffer[index] == '\0';
                            }
                            char        small[4]{};
                            std::size_t smallLen = 0;
                            const int   smallSt  = signRead(world, std::strlen(world), bx, by, bz, small, 4, &smallLen);
                            std::size_t nonLen   = 0;
                            const int nonSt = signRead(world, std::strlen(world), bx, by + 1, bz, nullptr, 0, &nonLen);
                            std::size_t worldLen  = 0;
                            const int   worldSt   = signRead("NotAWorld", 9, bx, by, bz, nullptr, 0, &worldLen);
                            const char* errorText = signError();
                            readOk = querySt == 0 && need == 8 && readSt == 0 && allZero && smallSt == 1 &&
                                     smallLen == 8 && nonSt == 3 && worldSt == 2 && errorText != nullptr &&
                                     errorText[0] != '\0';
                            out << "sign_read.query_status=" << querySt << " need=" << need << " read_status=" << readSt
                                << " filled=" << filled << " small_status=" << smallSt << " small_len=" << smallLen
                                << " non_sign=" << nonSt << " world=" << worldSt << "\n";
                            out << "sign_read=" << (readOk ? "ok" : "FAIL") << "\n";
                            out.flush();

                            NativeSignDecoration defaultDeco{0xFFFFFFFFu, 0xFFFFFFFFu, 7, 7, 7, 7};
                            const int            defDecSt =
                                signReadDecoration(world, std::strlen(world), bx, by, bz, &defaultDeco);
                            defaultDecOk = defDecSt == 0 && defaultDeco.front_color == 0 &&
                                           defaultDeco.back_color == 0 && defaultDeco.front_glowing == 0 &&
                                           defaultDeco.back_glowing == 0 && defaultDeco.waxed == 0 &&
                                           defaultDeco.reserved == 0;
                            out << "sign_decoration.default=" << (defaultDecOk ? "ok" : "FAIL")
                                << " status=" << defDecSt << " front=" << defaultDeco.front_color
                                << " back=" << defaultDeco.back_color
                                << " glow=" << static_cast<int>(defaultDeco.front_glowing) << ","
                                << static_cast<int>(defaultDeco.back_glowing)
                                << " waxed=" << static_cast<int>(defaultDeco.waxed)
                                << " reserved=" << static_cast<int>(defaultDeco.reserved) << "\n";
                            out.flush();

                            std::string const writePayload =
                                buildSignWritePayload({"Front A", "", "\xE6\xAD\xA3\xE9\x9D\xA2\xE4\xB8\x89",
                                                       "Front D"},
                                                              {"Back 1", "\xE6\x88\xBB\xE3\x82\x8B\xE4\xBA\x8C", "", "Back 4"});
                            const int   writeSt = signWrite(world, std::strlen(world), bx, by, bz, writePayload.data(),
                                                                    writePayload.size());
                            std::size_t wiNeed  = 0;
                            const int wiQuerySt = signRead(world, std::strlen(world), bx, by, bz, nullptr, 0, &wiNeed);
                            std::vector<char> wiBuffer(wiNeed ? wiNeed : 1);
                            std::size_t       wiFilled = 0;
                            const int  wiReadSt = signRead(world, std::strlen(world), bx, by, bz, wiBuffer.data(),
                                                                   wiBuffer.size(), &wiFilled);
                            const auto wiParsed = splitNulLines(wiBuffer.data(), wiFilled, 8);
                            const std::vector<std::string> expected =
                                {"Front A", "",       "\xE6\xAD\xA3\xE9\x9D\xA2\xE4\xB8\x89",
                                 "Front D", "Back 1", "\xE6\x88\xBB\xE3\x82\x8B\xE4\xBA\x8C",
                                 "",        "Back 4"};
                            const bool roundTrip =
                                writeSt == 0 && wiQuerySt == 0 && wiReadSt == 0 && wiParsed == expected;

                            std::string const clearPayload(8, '\0');
                            const int   clearSt = signWrite(world, std::strlen(world), bx, by, bz, clearPayload.data(),
                                                                    clearPayload.size());
                            std::size_t clearNeed = 0;
                            const int   clearQuerySt =
                                signRead(world, std::strlen(world), bx, by, bz, nullptr, 0, &clearNeed);
                            std::vector<char> clearBuffer(clearNeed ? clearNeed : 1);
                            std::size_t       clearFilled = 0;
                            const int clearReadSt = signRead(world, std::strlen(world), bx, by, bz, clearBuffer.data(),
                                                                     clearBuffer.size(), &clearFilled);
                            bool      clearEmpty  = clearFilled == 8;
                            for (std::size_t index = 0; index < clearFilled; ++index)
                            {
                                clearEmpty = clearEmpty && clearBuffer[index] == '\0';
                            }
                            const bool clearOk =
                                clearSt == 0 && clearQuerySt == 0 && clearReadSt == 0 && clearNeed == 8 && clearEmpty;

                            std::string const shortPayload(writePayload.data(), 7);
                            const int shortSt = signWrite(world, std::strlen(world), bx, by, bz, shortPayload.data(),
                                                                  shortPayload.size());
                            std::string const missingNul = writePayload.substr(0, writePayload.size() - 1);
                            const int         missingNulSt =
                                signWrite(world, std::strlen(world), bx, by, bz, missingNul.data(), missingNul.size());
                            std::string trailingPayload = writePayload;
                            trailingPayload.push_back('x');
                            const int   trailingSt = signWrite(world, std::strlen(world), bx, by, bz,
                                                                       trailingPayload.data(), trailingPayload.size());
                            const int   nullSt     = signWrite(world, std::strlen(world), bx, by, bz, nullptr, 0);
                            std::string hugePayload(65536, 'A');
                            hugePayload.append(8, '\0');
                            const int hugeSt     = signWrite(world, std::strlen(world), bx, by, bz, hugePayload.data(),
                                                                     hugePayload.size());
                            const int writeNonSt = signWrite(world, std::strlen(world), bx, by + 1, bz,
                                                                     writePayload.data(), writePayload.size());
                            const int writeWorldSt =
                                signWrite("NotAWorld", 9, bx, by, bz, writePayload.data(), writePayload.size());
                            int         writeThreadSt = -1;
                            std::thread writeWorker([&] {
                                writeThreadSt = signWrite(world, std::strlen(world), bx, by, bz, writePayload.data(),
                                                                  writePayload.size());
                            });
                            writeWorker.join();
                            const char* writeError = signError();
                            signWriteOk            = roundTrip && clearOk && shortSt == 1 && missingNulSt == 1 &&
                                          trailingSt == 1 && nullSt == 1 && hugeSt == 1 && writeNonSt == 3 &&
                                          writeWorldSt == 2 && writeThreadSt == 5 && writeError != nullptr &&
                                          writeError[0] != '\0';
                            out << "sign_write.roundtrip=" << (roundTrip ? "ok" : "FAIL")
                                << " clear=" << (clearOk ? "ok" : "FAIL") << " statuses=" << writeSt << "," << clearSt
                                << "," << shortSt << "," << missingNulSt << "," << trailingSt << "," << nullSt << ","
                                << hugeSt << "," << writeNonSt << "," << writeWorldSt << "," << writeThreadSt << "\n";
                            out << "sign_write=" << (signWriteOk ? "ok" : "FAIL") << "\n";
                            out.flush();

                            auto readSignLines = [&](std::vector<std::string>& lines) -> bool {
                                std::size_t needNow = 0;
                                if (signRead(world, std::strlen(world), bx, by, bz, nullptr, 0, &needNow) != 0)
                                {
                                    return false;
                                }
                                std::vector<char> linesBuffer(needNow ? needNow : 1);
                                std::size_t       linesFilled = 0;
                                if (signRead(world, std::strlen(world), bx, by, bz, linesBuffer.data(),
                                                     linesBuffer.size(), &linesFilled) != 0)
                                {
                                    return false;
                                }
                                lines = splitNulLines(linesBuffer.data(), linesFilled, 8);
                                return lines.size() == 8;
                            };

                            NativeSignDecoration deco{};
                            deco.front_color   = 0x123456u;
                            deco.back_color    = 0xABCDEFu;
                            deco.front_glowing = 1;
                            deco.back_glowing  = 0;
                            deco.waxed         = 1;
                            std::string const decoPayload =
                                buildSignWritePayload({"Deco F1", "", "", "\xE8\x89\xB2\xE5\xBD\xA9"},
                                                              {"Deco B1", "", "", "Deco B4"});
                            const int decoWriteSt = signWriteDecoration(world, std::strlen(world), bx, by, bz, &deco,
                                                                                decoPayload.data(), decoPayload.size());
                            NativeSignDecoration decoRead{0xFFFFFFFFu, 0xFFFFFFFFu, 7, 7, 7, 7};
                            const int decoReadSt = signReadDecoration(world, std::strlen(world), bx, by, bz, &decoRead);
                            std::vector<std::string> decoLines;
                            const bool               decoTextOk =
                                readSignLines(decoLines) &&
                                decoLines == std::vector<std::string>{"Deco F1", "", "", "\xE8\x89\xB2\xE5\xBD\xA9",
                                                                      "Deco B1", "", "", "Deco B4"};
                            const bool decoRoundTrip = decoWriteSt == 0 && decoReadSt == 0 &&
                                                       decoRead.front_color == 0x123456u &&
                                                       decoRead.back_color == 0xABCDEFu &&
                                                       decoRead.front_glowing == 1 && decoRead.back_glowing == 0 &&
                                                       decoRead.waxed == 1 && decoRead.reserved == 0 && decoTextOk;

                            std::string const textOnlyPayload =
                                buildSignWritePayload({"Text only", "", "", ""}, {"Back only", "", "", ""});
                            const int            textOnlySt = signWrite(world, std::strlen(world), bx, by, bz,
                                                                                textOnlyPayload.data(), textOnlyPayload.size());
                            NativeSignDecoration afterTextOnly{};
                            const int            afterTextOnlySt =
                                signReadDecoration(world, std::strlen(world), bx, by, bz, &afterTextOnly);
                            std::vector<std::string> textOnlyLines;
                            const bool               preserveOk = textOnlySt == 0 && afterTextOnlySt == 0 &&
                                                    afterTextOnly.front_color == deco.front_color &&
                                                    afterTextOnly.back_color == deco.back_color &&
                                                    afterTextOnly.front_glowing == deco.front_glowing &&
                                                    afterTextOnly.back_glowing == deco.back_glowing &&
                                                    afterTextOnly.waxed == deco.waxed && afterTextOnly.reserved == 0 &&
                                                    readSignLines(textOnlyLines) &&
                                                    textOnlyLines == std::vector<std::string>{"Text only", "", "", "",
                                                                                              "Back only", "", "", ""};

                            NativeSignDecoration deco2{};
                            deco2.front_color   = 0x0000FFu;
                            deco2.back_color    = 0x336699u;
                            deco2.front_glowing = 0;
                            deco2.back_glowing  = 1;
                            deco2.waxed         = 0;
                            std::string const clearDecoPayload(8, '\0');
                            const int         deco2WriteSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &deco2,
                                                            clearDecoPayload.data(), clearDecoPayload.size());
                            NativeSignDecoration deco2Read{};
                            const int            deco2ReadSt =
                                signReadDecoration(world, std::strlen(world), bx, by, bz, &deco2Read);
                            std::vector<std::string> deco2Lines;
                            const bool               deco2Ok = deco2WriteSt == 0 && deco2ReadSt == 0 &&
                                                 deco2Read.front_color == 0x0000FFu &&
                                                 deco2Read.back_color == 0x336699u && deco2Read.front_glowing == 0 &&
                                                 deco2Read.back_glowing == 1 && deco2Read.waxed == 0 &&
                                                 deco2Read.reserved == 0 && readSignLines(deco2Lines) &&
                                                 deco2Lines == std::vector<std::string>{"", "", "", "", "", "", "", ""};

                            NativeSignDecoration zeroDeco{};
                            const int            zeroWriteSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &zeroDeco,
                                                            clearDecoPayload.data(), clearDecoPayload.size());
                            NativeSignDecoration zeroRead{};
                            const int zeroReadSt = signReadDecoration(world, std::strlen(world), bx, by, bz, &zeroRead);
                            const bool zeroOk    = zeroWriteSt == 0 && zeroReadSt == 0 && zeroRead.front_color == 0 &&
                                                zeroRead.back_color == 0 && zeroRead.front_glowing == 0 &&
                                                zeroRead.back_glowing == 0 && zeroRead.waxed == 0 &&
                                                zeroRead.reserved == 0;

                            const int decoNullSt = signWriteDecoration(world, std::strlen(world), bx, by, bz, nullptr,
                                                                               decoPayload.data(), decoPayload.size());
                            NativeSignDecoration badColor{};
                            badColor.front_color = 0x01000000u;
                            const int badColorSt = signWriteDecoration(world, std::strlen(world), bx, by, bz, &badColor,
                                                                               decoPayload.data(), decoPayload.size());
                            NativeSignDecoration badColorBack{};
                            badColorBack.back_color = 0x01000000u;
                            const int badColorBackSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &badColorBack,
                                                            decoPayload.data(), decoPayload.size());
                            NativeSignDecoration badGlowFront{};
                            badGlowFront.front_glowing = 2;
                            const int badGlowFrontSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &badGlowFront,
                                                            decoPayload.data(), decoPayload.size());
                            NativeSignDecoration badGlowBack{};
                            badGlowBack.back_glowing = 2;
                            const int badGlowBackSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &badGlowBack,
                                                            decoPayload.data(), decoPayload.size());
                            NativeSignDecoration badWaxed{};
                            badWaxed.waxed       = 2;
                            const int badWaxedSt = signWriteDecoration(world, std::strlen(world), bx, by, bz, &badWaxed,
                                                                               decoPayload.data(), decoPayload.size());
                            std::string const badDecoText(decoPayload.data(), 7);
                            const int         badDecoTextSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &zeroDeco,
                                                            badDecoText.data(), badDecoText.size());
                            const int decoNullTextSt =
                                signWriteDecoration(world, std::strlen(world), bx, by, bz, &zeroDeco, nullptr, 0);
                            const int decoNonSt =
                                signWriteDecoration(world, std::strlen(world), bx, by + 1, bz, &zeroDeco,
                                                            decoPayload.data(), decoPayload.size());
                            const int   decoWorldSt  = signWriteDecoration("NotAWorld", 9, bx, by, bz, &zeroDeco,
                                                                                   decoPayload.data(), decoPayload.size());
                            int         decoThreadSt = -1;
                            std::thread decoWorker([&] {
                                decoThreadSt = signWriteDecoration(world, std::strlen(world), bx, by, bz, &zeroDeco,
                                                                           decoPayload.data(), decoPayload.size());
                            });
                            decoWorker.join();

                            const int readNullSt = signReadDecoration(world, std::strlen(world), bx, by, bz, nullptr);
                            NativeSignDecoration readPoison{0xFFFFFFFFu, 0xFFFFFFFFu, 7, 7, 7, 7};
                            const int            readNonSt =
                                signReadDecoration(world, std::strlen(world), bx, by + 1, bz, &readPoison);
                            const bool readNonZero = readPoison.front_color == 0 && readPoison.back_color == 0 &&
                                                     readPoison.front_glowing == 0 && readPoison.back_glowing == 0 &&
                                                     readPoison.waxed == 0 && readPoison.reserved == 0;
                            const int   readWorldSt      = signReadDecoration("NotAWorld", 9, bx, by, bz, &readPoison);
                            const int   readEmptyWorldSt = signReadDecoration("", 0, bx, by, bz, &readPoison);
                            int         readThreadSt     = -1;
                            std::thread readDecoWorker([&] {
                                NativeSignDecoration tmp{};
                                readThreadSt = signReadDecoration(world, std::strlen(world), bx, by, bz, &tmp);
                            });
                            readDecoWorker.join();

                            const char* decoError = signError();
                            const bool  validationOk =
                                decoNullSt == 1 && badColorSt == 1 && badColorBackSt == 1 && badGlowFrontSt == 1 &&
                                badGlowBackSt == 1 && badWaxedSt == 1 && badDecoTextSt == 1 && decoNullTextSt == 1 &&
                                decoNonSt == 3 && decoWorldSt == 2 && decoThreadSt == 5 && readNullSt == 1 &&
                                readNonSt == 3 && readNonZero && readWorldSt == 2 && readEmptyWorldSt == 2 &&
                                readThreadSt == 5 && decoError != nullptr && decoError[0] != '\0';
                            decorationOk =
                                defaultDecOk && decoRoundTrip && preserveOk && deco2Ok && zeroOk && validationOk;
                            out << "sign_decoration.roundtrip=" << (decoRoundTrip ? "ok" : "FAIL")
                                << " preserve=" << (preserveOk ? "ok" : "FAIL")
                                << " second=" << (deco2Ok ? "ok" : "FAIL") << " zero=" << (zeroOk ? "ok" : "FAIL")
                                << " statuses=" << decoWriteSt << "," << decoReadSt << "," << textOnlySt << ","
                                << afterTextOnlySt << "," << deco2WriteSt << "," << deco2ReadSt << "," << zeroWriteSt
                                << "," << zeroReadSt << "," << decoNullSt << "," << badColorSt << "," << badColorBackSt
                                << "," << badGlowFrontSt << "," << badGlowBackSt << "," << badWaxedSt << ","
                                << badDecoTextSt << "," << decoNullTextSt << "," << decoNonSt << "," << decoWorldSt
                                << "," << decoThreadSt << "," << readNullSt << "," << readNonSt << "," << readWorldSt
                                << "," << readEmptyWorldSt << "," << readThreadSt << "\n";
                            out << "sign_decoration=" << (decorationOk ? "ok" : "FAIL") << "\n";
                            out.flush();

                            int   flag      = -1;
                            bool  nullOk    = actorState(nullptr, &flag) == 1 && flag == 0;
                            int   state     = -1;
                            int   spawnedSt = -1;
                            int   threadSt  = -1;
                            auto* sheep =
                                overworld->spawnActor(endstone::Location(*overworld, bx + 1.5f, by + 1.0f, bz + 1.5f),
                                                              "minecraft:sheep");
                            if (sheep)
                            {
                                spawnedSt = actorState(sheep, &state);
                                std::thread worker([&] {
                                    int tmp  = -1;
                                    threadSt = actorState(sheep, &tmp);
                                });
                                worker.join();
                                sheep->remove();
                            }
                            const char* actorError = actorStateError();
                            actorOk                = nullOk && spawnedSt == 0 && state == 0 && threadSt == 5;
                            out << "actor_state.null_ok=" << nullOk << " status=" << spawnedSt << " state=" << state
                                << " wrong_thread=" << threadSt
                                << " error=" << (actorError != nullptr ? actorError : "") << "\n";
                            out << "actor_state=" << (actorOk ? "ok" : "FAIL") << "\n";
                            out.flush();

                            if (auto cleanup = overworld->getBlockAt(bx, by, bz))
                            {
                                cleanup->setType("minecraft:air");
                            }
                            signBridgeOk = readOk && signWriteOk && decorationOk && actorOk;
                        }

                        out << "sec.entity_container\n";
                        out.flush();
                        using ItemFrameReadFn = int (*)(const char*, std::size_t, std::int32_t, std::int32_t,
                                                        std::int32_t, char*, std::size_t, std::size_t*, std::int32_t*);
                        using EquipmentReadFn =
                            int (*)(const void*, std::int32_t, char*, std::size_t, std::size_t*, std::int32_t*);
                        using EntityContainerWriteFn =
                            int (*)(const char*, std::size_t, std::int32_t, std::int32_t, std::int32_t, const char*,
                                    std::size_t, std::int32_t, const char*, std::size_t, std::int32_t, std::int32_t*);
                        using EntityErrorFn = const char* (*)();
                        auto itemFrameRead  = reinterpret_cast<ItemFrameReadFn>(
                            GetProcAddress(shim, "hosihikari_endstone_item_frame_read"));
                        auto equipmentRead = reinterpret_cast<EquipmentReadFn>(
                            GetProcAddress(shim, "hosihikari_endstone_actor_equipment_read"));
                        auto containerAdd = reinterpret_cast<EntityContainerWriteFn>(
                            GetProcAddress(shim, "hosihikari_endstone_entity_container_add"));
                        auto containerRemove = reinterpret_cast<EntityContainerWriteFn>(
                            GetProcAddress(shim, "hosihikari_endstone_entity_container_remove"));
                        auto entityError = reinterpret_cast<EntityErrorFn>(
                            GetProcAddress(shim, "hosihikari_endstone_entity_container_last_error"));
                        bool entityApiOk = itemFrameRead && equipmentRead && containerAdd && containerRemove &&
                                           entityError && overworld != nullptr;
                        out << "entity_container.exports=" << (entityApiOk ? "ok" : "FAIL") << "\n";
                        out.flush();
                        bool frameOk      = false;
                        bool equipOk      = false;
                        bool frameWriteOk = false;
                        bool armorWriteOk = false;
                        bool writeOk      = false;
                        if (entityApiOk)
                        {
                            const char* world = "Overworld";
                            if (auto frameBlock = overworld->getBlockAt(bx, by, bz))
                            {
                                frameBlock->setType("minecraft:frame");
                            }
                            std::string  frameType = overworld->getBlockAt(bx, by, bz)->getType();
                            std::size_t  need      = 0;
                            std::int32_t frameAmt  = -1;
                            int const    querySt =
                                itemFrameRead(world, std::strlen(world), bx, by, bz, nullptr, 0, &need, &frameAmt);
                            char         frameBuf[64]{};
                            std::size_t  filled  = 0;
                            std::int32_t readAmt = -1;
                            int const    readSt  = itemFrameRead(world, std::strlen(world), bx, by, bz, frameBuf,
                                                                         sizeof(frameBuf), &filled, &readAmt);
                            char         small[1]{};
                            std::size_t  smallLen = 0;
                            std::int32_t smallAmt = -1;
                            int const    smallSt =
                                itemFrameRead(world, std::strlen(world), bx, by, bz, small, 0, &smallLen, &smallAmt);
                            std::size_t  nonLen = 0;
                            std::int32_t nonAmt = -1;
                            int const    nonSt =
                                itemFrameRead(world, std::strlen(world), bx, by + 1, bz, nullptr, 0, &nonLen, &nonAmt);
                            std::size_t  worldLen = 0;
                            std::int32_t worldAmt = -1;
                            int const    worldSt =
                                itemFrameRead("NotAWorld", 9, bx, by, bz, nullptr, 0, &worldLen, &worldAmt);
                            int         frameThread = -1;
                            std::thread frameWorker([&] {
                                std::size_t  threadLen = 0;
                                std::int32_t threadAmt = 0;
                                frameThread = itemFrameRead(world, std::strlen(world), bx, by, bz, nullptr, 0,
                                                                    &threadLen, &threadAmt);
                            });
                            frameWorker.join();
                            const bool emptyFrameOk = querySt == 0 && need == 1 && frameAmt == 0 && readSt == 0 &&
                                                      filled == 1 && readAmt == 0 && frameBuf[0] == '\0' &&
                                                      smallSt == 1 && smallLen == 1 && smallAmt == 0 && nonSt == 3 &&
                                                      worldSt == 2 && frameThread == 5;

                            auto         frameBlock    = overworld->getBlockAt(bx, by, bz);
                            bool const   filledFixture = setItemFrameItem(frameBlock.get(), "minecraft:dirt");
                            std::size_t  filledNeed    = 0;
                            std::int32_t filledAmount  = 0;
                            int const    filledQuery = itemFrameRead(world, std::strlen(world), bx, by, bz, nullptr, 0,
                                                                             &filledNeed, &filledAmount);
                            char         filledBuf[64]{};
                            std::size_t  filledWritten    = 0;
                            std::int32_t filledReadAmount = 0;
                            int const    filledRead    = itemFrameRead(world, std::strlen(world), bx, by, bz, filledBuf,
                                                                               sizeof(filledBuf), &filledWritten, &filledReadAmount);
                            bool const   filledFrameOk = filledFixture && filledQuery == 0 && filledRead == 0 &&
                                                       filledAmount == 1 && filledReadAmount == 1 &&
                                                       std::string(filledBuf) == "minecraft:dirt" &&
                                                       filledWritten == std::strlen("minecraft:dirt") + 1;

                            if (auto glowBlock = overworld->getBlockAt(bx, by, bz))
                            {
                                glowBlock->setType("minecraft:glow_frame");
                            }
                            std::size_t  glowNeed = 0;
                            std::int32_t glowAmt  = -1;
                            int const    glowQuerySt =
                                itemFrameRead(world, std::strlen(world), bx, by, bz, nullptr, 0, &glowNeed, &glowAmt);
                            char         glowBuf[8]{};
                            std::size_t  glowFilled  = 0;
                            std::int32_t glowReadAmt = -1;
                            int const    glowReadSt  = itemFrameRead(world, std::strlen(world), bx, by, bz, glowBuf,
                                                                             sizeof(glowBuf), &glowFilled, &glowReadAmt);
                            bool const glowOk = glowQuerySt == 0 && glowNeed == 1 && glowAmt == 0 && glowReadSt == 0 &&
                                                glowFilled == 1 && glowReadAmt == 0 && glowBuf[0] == '\0';
                            if (auto cleanup = overworld->getBlockAt(bx, by, bz))
                            {
                                cleanup->setType("minecraft:air");
                            }
                            frameOk = frameType == "minecraft:frame" && emptyFrameOk && glowOk && filledFrameOk;
                            out << "entity_container.frame=" << (frameOk ? "ok" : "FAIL") << " type=" << frameType
                                << " query=" << querySt << " need=" << need << " read=" << readSt
                                << " filled=" << filled << " small=" << smallSt << " non=" << nonSt
                                << " world=" << worldSt << " thread=" << frameThread
                                << " fill=" << (filledFrameOk ? "ok" : "FAIL") << " fixture=" << filledFixture
                                << " fillQuery=" << filledQuery << " fillRead=" << filledRead
                                << " fillNeed=" << filledNeed << " fillAmount=" << filledAmount
                                << " fillType=" << filledBuf << "\n";
                            out.flush();

                            {
                                const char* frameContainer = "minecraft:item_frame";
                                const char* glowContainer  = "minecraft:glow_item_frame";
                                const char* dirt           = "minecraft:dirt";
                                const char* stone          = "minecraft:stone";
                                auto        freshFrame     = [&](const char* type) {
                                    if (auto block = overworld->getBlockAt(bx, by, bz))
                                    {
                                        block->setType(type);
                                    }
                                };
                                auto readFrameNow = [&](std::string& typeOut, int& amountOut) -> int {
                                    char         buf[64]{};
                                    std::size_t  len = 0;
                                    std::int32_t amt = 0;
                                    int const    st  = itemFrameRead(world, std::strlen(world), bx, by, bz, buf,
                                                                             sizeof(buf), &len, &amt);
                                    if (st == 0)
                                    {
                                        typeOut   = buf;
                                        amountOut = amt;
                                    }
                                    return st;
                                };
                                auto callFrame = [&](bool add, const char* worldName, int x, int y, int z,
                                                     const char* ctype, int slot, const char* item, int amount,
                                                     int* changed) {
                                    return (add ? containerAdd : containerRemove)(worldName, std::strlen(worldName), x,
                                                                                  y, z, ctype, std::strlen(ctype), slot,
                                                                                  item, std::strlen(item), amount,
                                                                                  changed);
                                };
                                bool        frameWrites = true;
                                std::string type;
                                int         amount  = 0;
                                int         changed = -1;
                                int         status  = 0;
                                freshFrame("minecraft:frame");
                                status      = callFrame(true, world, bx, by, bz, frameContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 1;
                                status      = readFrameNow(type, amount);
                                frameWrites = frameWrites && status == 0 && type == dirt && amount == 1;
                                changed     = -1;
                                status      = callFrame(true, world, bx, by, bz, frameContainer, 0, dirt, 5, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 0;
                                changed     = -1;
                                status = callFrame(false, world, bx, by, bz, frameContainer, 0, stone, 1, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 0;
                                changed     = -1;
                                status      = callFrame(false, world, bx, by, bz, frameContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 1;
                                status      = readFrameNow(type, amount);
                                frameWrites = frameWrites && status == 0 && type.empty() && amount == 0;
                                changed     = -1;
                                status      = callFrame(false, world, bx, by, bz, frameContainer, 0, dirt, 0, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 0;

                                freshFrame("minecraft:glow_frame");
                                changed     = -1;
                                status      = callFrame(true, world, bx, by, bz, frameContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 3 && changed == 0;
                                changed     = -1;
                                status      = callFrame(true, world, bx, by, bz, glowContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 1;
                                status      = readFrameNow(type, amount);
                                frameWrites = frameWrites && status == 0 && type == dirt && amount == 1;
                                changed     = -1;
                                status      = callFrame(false, world, bx, by, bz, glowContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 0 && changed == 1;
                                status      = readFrameNow(type, amount);
                                frameWrites = frameWrites && status == 0 && type.empty() && amount == 0;

                                freshFrame("minecraft:frame");
                                changed = -1;
                                status  = callFrame(true, world, bx, by, bz, "minecraft:chest", 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 1 && changed == 0;
                                changed     = -1;
                                status      = callFrame(true, world, bx, by, bz, frameContainer, 1, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 1 && changed == 0;
                                changed     = -1;
                                status =
                                    callFrame(true, world, bx, by, bz, frameContainer, 0, "minecraft:air", 1, &changed);
                                frameWrites = frameWrites && status == 1 && changed == 0;
                                changed     = -1;
                                status = callFrame(true, world, bx, by, bz, frameContainer, 0, "minecraft:not_an_item",
                                                           1, &changed);
                                frameWrites = frameWrites && status == 4 && changed == 0;
                                changed     = -1;
                                status      = callFrame(true, world, bx, by, bz, frameContainer, 0, dirt, -1, &changed);
                                frameWrites = frameWrites && status == 1 && changed == 0;
                                changed     = -1;
                                status = callFrame(true, "NotAWorld", bx, by, bz, frameContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 2 && changed == 0;
                                changed     = -1;
                                status = callFrame(true, world, bx, by + 1, bz, frameContainer, 0, dirt, 1, &changed);
                                frameWrites = frameWrites && status == 3 && changed == 0;
                                status =
                                    containerAdd(world, std::strlen(world), bx, by, bz, frameContainer,
                                                         std::strlen(frameContainer), 0, dirt, std::strlen(dirt), 1, nullptr);
                                frameWrites               = frameWrites && status == 1;
                                int         threadStatus  = -1;
                                int         threadChanged = -1;
                                std::thread frameWriteWorker([&] {
                                    threadStatus =
                                        callFrame(true, world, bx, by, bz, frameContainer, 0, dirt, 1, &threadChanged);
                                });
                                frameWriteWorker.join();
                                frameWrites = frameWrites && threadStatus == 5 && threadChanged == 0;
                                freshFrame("minecraft:air");

                                frameWriteOk = frameWrites;
                                out << "entity_container.frame_write=" << (frameWriteOk ? "ok" : "FAIL")
                                    << " status=" << status << " changed=" << changed << "\n";
                                out.flush();
                            }

                            auto* armorStand =
                                overworld->spawnActor(endstone::Location(*overworld, bx + 1.5f, by + 1.0f, bz + 1.5f),
                                                              "minecraft:armor_stand");
                            bool allEmpty    = false;
                            bool emptyArgsOk = false;
                            bool equippedOk  = false;
                            if (armorStand)
                            {
                                allEmpty = true;
                                for (int slot = 0; slot < 6; ++slot)
                                {
                                    std::size_t  len = 0;
                                    std::int32_t amt = -1;
                                    int const    st  = equipmentRead(armorStand, slot, nullptr, 0, &len, &amt);
                                    allEmpty         = allEmpty && st == 0 && len == 1 && amt == 0;
                                }
                                std::size_t  argLen      = 0;
                                std::int32_t argAmt      = 0;
                                int const    nullSt      = equipmentRead(nullptr, 0, nullptr, 0, &argLen, &argAmt);
                                int const    negSt       = equipmentRead(armorStand, -1, nullptr, 0, &argLen, &argAmt);
                                int const    highSt      = equipmentRead(armorStand, 6, nullptr, 0, &argLen, &argAmt);
                                int          equipThread = -1;
                                std::thread  equipWorker([&] {
                                    std::size_t  threadLen = 0;
                                    std::int32_t threadAmt = 0;
                                    equipThread = equipmentRead(armorStand, 3, nullptr, 0, &threadLen, &threadAmt);
                                });
                                equipWorker.join();
                                emptyArgsOk = nullSt == 1 && negSt == 1 && highSt == 1 && equipThread == 5;

                                {
                                    auto const  location       = armorStand->getLocation();
                                    int const   ax             = location.getBlockX();
                                    int const   ay             = location.getBlockY();
                                    int const   az             = location.getBlockZ();
                                    const char* armorContainer = "minecraft:armor_stand";
                                    const char* dirt           = "minecraft:dirt";
                                    const char* stone          = "minecraft:stone";
                                    auto callArmor = [&](bool add, const char* worldName, int x, int y, int z, int slot,
                                                         const char* item, int amount, int* changed) {
                                        return (add ? containerAdd
                                                            : containerRemove)(worldName, std::strlen(worldName), x, y, z,
                                                                       armorContainer, std::strlen(armorContainer),
                                                                       slot, item, std::strlen(item), amount, changed);
                                    };
                                    auto readArmor = [&](int slot, std::string& typeOut, int& amountOut) -> int {
                                        std::size_t  len   = 0;
                                        std::int32_t amt   = 0;
                                        int const    query = equipmentRead(armorStand, slot, nullptr, 0, &len, &amt);
                                        if (query != 0)
                                        {
                                            return query;
                                        }
                                        if (len <= 1)
                                        {
                                            typeOut.clear();
                                            amountOut = amt;
                                            return 0;
                                        }
                                        std::vector<char> buffer(len);
                                        std::size_t       written = 0;
                                        std::int32_t      readAmt = 0;
                                        int const read = equipmentRead(armorStand, slot, buffer.data(), buffer.size(),
                                                                               &written, &readAmt);
                                        if (read == 0)
                                        {
                                            typeOut   = buffer.data();
                                            amountOut = readAmt;
                                        }
                                        return read;
                                    };
                                    bool        armorWrites = true;
                                    std::string type;
                                    int         amount  = 0;
                                    int         changed = -1;
                                    int         status  = 0;
                                    status              = callArmor(true, world, ax, ay, az, 0, dirt, 40, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 40;
                                    status              = readArmor(0, type, amount);
                                    armorWrites         = armorWrites && status == 0 && type == dirt && amount == 40;
                                    changed             = -1;
                                    status              = callArmor(true, world, ax, ay, az, 0, dirt, 30, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 24;
                                    status              = readArmor(0, type, amount);
                                    armorWrites         = armorWrites && status == 0 && amount == 64;
                                    changed             = -1;
                                    status              = callArmor(true, world, ax, ay, az, 0, dirt, 1, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 0;
                                    changed             = -1;
                                    status              = callArmor(true, world, ax, ay, az, 0, stone, 5, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 0;
                                    changed             = -1;
                                    status              = callArmor(false, world, ax, ay, az, 0, stone, 1, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 0;
                                    changed             = -1;
                                    status              = callArmor(false, world, ax, ay, az, 0, dirt, 10, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 10;
                                    status              = readArmor(0, type, amount);
                                    armorWrites         = armorWrites && status == 0 && amount == 54;
                                    changed             = -1;
                                    status              = callArmor(false, world, ax, ay, az, 0, dirt, 100, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 54;
                                    status              = readArmor(0, type, amount);
                                    armorWrites         = armorWrites && status == 0 && type.empty() && amount == 0;
                                    changed             = -1;
                                    status              = callArmor(false, world, ax, ay, az, 0, dirt, 1, &changed);
                                    armorWrites         = armorWrites && status == 0 && changed == 0;

                                    for (int slot = 0; slot < 6; ++slot)
                                    {
                                        changed     = -1;
                                        status      = callArmor(true, world, ax, ay, az, slot, dirt, 1, &changed);
                                        armorWrites = armorWrites && status == 0 && changed == 1;
                                        status      = readArmor(slot, type, amount);
                                        armorWrites = armorWrites && status == 0 && type == dirt && amount == 1;
                                        changed     = -1;
                                        status      = callArmor(false, world, ax, ay, az, slot, dirt, 1, &changed);
                                        armorWrites = armorWrites && status == 0 && changed == 1;
                                        status      = readArmor(slot, type, amount);
                                        armorWrites = armorWrites && status == 0 && type.empty() && amount == 0;
                                    }

                                    changed = -1;
                                    status =
                                        callArmor(true, world, ax, ay, az, 0, "minecraft:not_an_item", 1, &changed);
                                    armorWrites = armorWrites && status == 4 && changed == 0;
                                    changed     = -1;
                                    status      = callArmor(true, world, ax, ay, az, 0, "minecraft:air", 1, &changed);
                                    armorWrites = armorWrites && status == 1 && changed == 0;
                                    changed     = -1;
                                    status      = callArmor(true, world, ax + 20, ay, az, 0, dirt, 1, &changed);
                                    armorWrites = armorWrites && status == 3 && changed == 0;
                                    changed     = -1;
                                    status      = callArmor(true, "NotAWorld", ax, ay, az, 0, dirt, 1, &changed);
                                    armorWrites = armorWrites && status == 2 && changed == 0;
                                    changed     = -1;
                                    status      = callArmor(true, world, ax, ay, az, 6, dirt, 1, &changed);
                                    armorWrites = armorWrites && status == 1 && changed == 0;
                                    changed     = -1;
                                    status      = callArmor(true, world, ax, ay, az, 0, dirt, -2, &changed);
                                    armorWrites = armorWrites && status == 1 && changed == 0;
                                    int         threadStatus  = -1;
                                    int         threadChanged = -1;
                                    std::thread armorWriteWorker([&] {
                                        threadStatus = callArmor(true, world, ax, ay, az, 0, dirt, 1, &threadChanged);
                                    });
                                    armorWriteWorker.join();
                                    armorWrites = armorWrites && threadStatus == 5 && threadChanged == 0;

                                    armorWriteOk = armorWrites;
                                    out << "entity_container.armor_write=" << (armorWriteOk ? "ok" : "FAIL")
                                        << " at=" << ax << "," << ay << "," << az << " status=" << status
                                        << " changed=" << changed << "\n";
                                    out.flush();
                                }

                                struct EquipmentCase
                                {
                                    const char* commandSlot;
                                    const char* commandItem;
                                    int         slot;
                                    const char* expectedType;
                                };
                                const EquipmentCase cases[] = {
                                    {"slot.armor.feet", "minecraft:diamond_boots", 0, "minecraft:diamond_boots"},
                                    {"slot.armor.legs", "minecraft:diamond_leggings", 1, "minecraft:diamond_leggings"},
                                    {"slot.armor.chest", "minecraft:diamond_chestplate", 2,
                                     "minecraft:diamond_chestplate"},
                                    {"slot.armor.head", "minecraft:diamond_helmet", 3, "minecraft:diamond_helmet"},
                                    {"slot.weapon.mainhand", "minecraft:diamond_sword", 4, "minecraft:diamond_sword"},
                                    {"slot.weapon.offhand", "minecraft:shield", 5, "minecraft:shield"},
                                };
                                bool dispatched = true;
                                for (auto const& item : cases)
                                {
                                    std::string command = std::string("replaceitem entity @e[type=armor_stand,c=1] ") +
                                                          item.commandSlot + " 0 " + item.commandItem + " 1 0";
                                    dispatched =
                                        server.dispatchCommand(server.getCommandSender(), command) && dispatched;
                                }
                                equippedOk      = dispatched;
                                bool anySmallOk = false;
                                for (auto const& item : cases)
                                {
                                    std::size_t  len = 0;
                                    std::int32_t amt = 0;
                                    int const    qSt = equipmentRead(armorStand, item.slot, nullptr, 0, &len, &amt);
                                    std::size_t const expectedLen = std::strlen(item.expectedType) + 1;
                                    bool              caseOk      = qSt == 0 && len == expectedLen && amt == 1;
                                    if (caseOk)
                                    {
                                        std::vector<char> typeBuf(len);
                                        std::size_t       written = 0;
                                        std::int32_t      readAmt = 0;
                                        int const         rSt     = equipmentRead(armorStand, item.slot, typeBuf.data(),
                                                                                          typeBuf.size(), &written, &readAmt);
                                        std::string const typeText(typeBuf.data());
                                        caseOk = rSt == 0 && written == expectedLen && readAmt == 1 &&
                                                 typeText == item.expectedType;
                                        if (caseOk)
                                        {
                                            std::size_t  smallLen = 0;
                                            std::int32_t smallAmt = 0;
                                            int const    sSt =
                                                equipmentRead(armorStand, item.slot, nullptr, 0, &smallLen, &smallAmt);
                                            caseOk = sSt == 0 && smallLen == expectedLen && smallAmt == 1;
                                        }
                                        if (caseOk && !anySmallOk)
                                        {
                                            std::size_t       smallLen = 0;
                                            std::int32_t      smallAmt = 0;
                                            std::vector<char> tiny(expectedLen - 1);
                                            int const         sSt = equipmentRead(armorStand, item.slot, tiny.data(),
                                                                                          tiny.size(), &smallLen, &smallAmt);
                                            anySmallOk = sSt == 1 && smallLen == expectedLen && smallAmt == 1;
                                            caseOk     = caseOk && anySmallOk;
                                        }
                                    }
                                    equippedOk = equippedOk && caseOk;
                                }
                                armorStand->remove();
                            }
                            equipOk               = armorStand != nullptr && allEmpty && emptyArgsOk && equippedOk;
                            std::size_t  errorLen = 0;
                            std::int32_t errorAmt = 0;
                            (void)equipmentRead(nullptr, 0, nullptr, 0, &errorLen, &errorAmt);
                            const char* entityErrorText = entityError();
                            equipOk = equipOk && entityErrorText != nullptr && entityErrorText[0] != '\0';
                            out << "entity_container.armor=" << (equipOk ? "ok" : "FAIL") << " empty=" << allEmpty
                                << " args=" << emptyArgsOk << " equipped=" << equippedOk
                                << " error=" << (entityErrorText != nullptr ? entityErrorText : "") << "\n";
                            writeOk = frameWriteOk && armorWriteOk;
                            out << "entity_container.write=" << (writeOk ? "ok" : "FAIL")
                                << " frame=" << (frameWriteOk ? "ok" : "FAIL")
                                << " armor=" << (armorWriteOk ? "ok" : "FAIL") << "\n";
                            out << "entity_container=" << ((frameOk && equipOk && writeOk) ? "ok" : "FAIL") << "\n";
                            out.flush();
                            entityContainerOk = frameOk && equipOk && writeOk;
                        }
                    }

                    out << "block_inventory=" << (blockInventoryOk ? "ok" : "FAIL") << "\n";
                    out.flush();

                    out << "sec.sign_packet\n";
                    out.flush();
                    {
                        using OpenPacketFn = int (*)(const void*, int*, int*, int*, int*);
                        struct NativeSignEditInfo
                        {
                            int x;
                            int y;
                            int z;
                            int is_front;
                        };
                        using EditPacketFn =
                            int (*)(const void*, NativeSignEditInfo*, char*, std::size_t, std::size_t*);
                        auto openPacket = reinterpret_cast<OpenPacketFn>(
                            GetProcAddress(shim, "hosihikari_endstone_sign_open_packet"));
                        auto editPacket = reinterpret_cast<EditPacketFn>(
                            GetProcAddress(shim, "hosihikari_endstone_sign_edit_packet"));
                        bool               packetOk   = openPacket && editPacket;
                        bool               frontOk    = false;
                        bool               backOk     = false;
                        int                ignored    = -1;
                        int                malformed  = -1;
                        bool               openOk     = false;
                        bool               openBackOk = false;
                        int                openOther  = -1;
                        int                openBad    = -1;
                        const std::int32_t px = -94, py = 70, pz = 4;
                        if (packetOk)
                        {
                            auto payload = buildSignBlockActorData(px, py, pz, "Front A\nFront B\n\nFront D", true,
                                                                           "Back 1\nBack 2\nBack 3\nBack 4", true);
                            endstone::PacketReceiveEvent event{nullptr, 56,
                                                               std::string_view(reinterpret_cast<const char*>(
                                                                                    payload.data()),
                                                                                        payload.size()),
                                                               endstone::SocketAddress{}, 0};
                            NativeSignEditInfo           info{};
                            std::size_t                  need    = 0;
                            const int                    querySt = editPacket(&event, &info, nullptr, 0, &need);
                            std::vector<char>            lines(need ? need : 1);
                            std::size_t                  written = 0;
                            const int   editSt = editPacket(&event, &info, lines.data(), lines.size(), &written);
                            const auto  parsed = splitNulLines(lines.data(), written, 4);
                            char        small[4]{};
                            std::size_t smallLen = 0;
                            const int   smallSt  = editPacket(&event, &info, small, 4, &smallLen);
                            frontOk = querySt == 0 && need == written && editSt == 0 && info.x == px && info.y == py &&
                                      info.z == pz && info.is_front == 1 && smallSt == 1 && smallLen == need &&
                                      parsed == std::vector<std::string>{"Front A", "Front B", "", "Front D"};
                            out << "sign_packet.front=" << (frontOk ? "ok" : "FAIL") << " query=" << querySt
                                << " status=" << editSt << " need=" << need << " written=" << written
                                << " face=" << info.is_front << " small=" << smallSt << "\n";
                            out.flush();

                            auto backPayload = buildSignBlockActorData(px, py, pz, "", false, "Back 1\nBack 2\n", true);
                            endstone::PacketReceiveEvent backEvent{nullptr, 56,
                                                                   std::string_view(reinterpret_cast<const char*>(
                                                                                        backPayload.data()),
                                                                                            backPayload.size()),
                                                                   endstone::SocketAddress{}, 0};
                            NativeSignEditInfo           backInfo{};
                            std::size_t                  backNeed = 0;
                            const int         backQuerySt = editPacket(&backEvent, &backInfo, nullptr, 0, &backNeed);
                            std::vector<char> backLines(backNeed ? backNeed : 1);
                            std::size_t       backWritten = 0;
                            const int         backSt =
                                editPacket(&backEvent, &backInfo, backLines.data(), backLines.size(), &backWritten);
                            const auto backParsed = splitNulLines(backLines.data(), backWritten, 4);
                            backOk                = backQuerySt == 0 && backNeed == backWritten && backSt == 0 &&
                                     backInfo.is_front == 0 &&
                                     backParsed == std::vector<std::string>{"Back 1", "Back 2", "", ""};
                            out << "sign_packet.back=" << (backOk ? "ok" : "FAIL") << " query=" << backQuerySt
                                << " status=" << backSt << " need=" << backNeed << " written=" << backWritten
                                << " face=" << backInfo.is_front << "\n";
                            out.flush();

                            endstone::PacketReceiveEvent other{nullptr, 1, std::string_view(),
                                                               endstone::SocketAddress{}, 0};
                            std::size_t                  infoNeed = 0;
                            ignored                               = editPacket(&other, &info, nullptr, 0, &infoNeed);
                            std::string                  badBytes("\x01\x02", 2);
                            endstone::PacketReceiveEvent bad{nullptr, 56, std::string_view(badBytes),
                                                             endstone::SocketAddress{}, 0};
                            malformed = editPacket(&bad, &info, nullptr, 0, &infoNeed);

                            auto                      openPayload = buildOpenSign(px, py, pz, true);
                            endstone::PacketSendEvent openEvent{nullptr, 303,
                                                                std::string_view(reinterpret_cast<const char*>(
                                                                                     openPayload.data()),
                                                                                         openPayload.size()),
                                                                endstone::SocketAddress{}, 0};
                            int                       ox = 0, oy = 0, oz = 0, of = -1;
                            const int                 openSt = openPacket(&openEvent, &ox, &oy, &oz, &of);
                            openOk = openSt == 0 && ox == px && oy == py && oz == pz && of == 1;

                            auto                      openBackPayload = buildOpenSign(px, py, pz, false);
                            endstone::PacketSendEvent openBackEvent{nullptr, 303,
                                                                    std::string_view(reinterpret_cast<const char*>(
                                                                                         openBackPayload.data()),
                                                                                             openBackPayload.size()),
                                                                    endstone::SocketAddress{}, 0};
                            int                       bx2 = 0, by2 = 0, bz2 = 0, bf = -1;
                            const int                 openBackSt = openPacket(&openBackEvent, &bx2, &by2, &bz2, &bf);
                            openBackOk = openBackSt == 0 && bx2 == px && by2 == py && bz2 == pz && bf == 0;

                            endstone::PacketSendEvent openOtherEvent{nullptr, 1, std::string_view(),
                                                                     endstone::SocketAddress{}, 0};
                            openOther = openPacket(&openOtherEvent, nullptr, nullptr, nullptr, nullptr);
                            std::string               badOpenBytes("\x01", 1);
                            endstone::PacketSendEvent openBadEvent{nullptr, 303, std::string_view(badOpenBytes),
                                                                   endstone::SocketAddress{}, 0};
                            openBad = openPacket(&openBadEvent, nullptr, nullptr, nullptr, nullptr);

                            packetOk = frontOk && backOk && ignored == 2 && malformed == 6 && openOk && openBackOk &&
                                       openOther == 2 && openBad == 6;
                        }
                        out << "sign_packet.ignored=" << ignored << " malformed=" << malformed
                            << " open=" << (openOk ? "ok" : "FAIL") << " open_back=" << (openBackOk ? "ok" : "FAIL")
                            << " open_other=" << openOther << " open_bad=" << openBad << "\n";
                        out << "sign_packet=" << (packetOk ? "ok" : "FAIL") << "\n";
                        out.flush();
                        signBridgeOk = signBridgeOk && packetOk;
                    }

                    out << "sec.bridges\n";
                    out.flush();
                    {
                        using BridgeAttachFn           = int (*)(void*, void*);
                        using BridgeDetachFn           = void (*)();
                        using BridgeErrorFn            = const char* (*)();
                        void (*callback)(void*, void*) = [](void*, void*) {};
                        auto checkBridge = [&](const char* name, const char* attachName, const char* detachName,
                                               const char* errorName) -> bool {
                            auto        attach    = reinterpret_cast<BridgeAttachFn>(GetProcAddress(shim, attachName));
                            auto        detach    = reinterpret_cast<BridgeDetachFn>(GetProcAddress(shim, detachName));
                            auto        lastError = reinterpret_cast<BridgeErrorFn>(GetProcAddress(shim, errorName));
                            bool const  exportsOk = attach != nullptr && detach != nullptr && lastError != nullptr;
                            bool        first     = false;
                            bool        repeat    = false;
                            bool        conflict  = false;
                            bool        redattach = false;
                            const char* errorText = nullptr;
                            if (exportsOk)
                            {
                                int markerA = 0;
                                int markerB = 0;
                                first       = attach(reinterpret_cast<void*>(callback), &markerA) == 0;
                                repeat      = attach(reinterpret_cast<void*>(callback), &markerA) == 0;
                                conflict    = attach(reinterpret_cast<void*>(callback), &markerB) != 0;
                                detach();
                                redattach = attach(reinterpret_cast<void*>(callback), &markerA) == 0;
                                detach();
                                detach();
                                errorText = lastError();
                            }
                            bool const ok = exportsOk && first && repeat && conflict && redattach;
                            out << "bridges." << name << ".exports=" << (exportsOk ? "ok" : "FAIL")
                                << " first=" << first << " repeat=" << repeat << " conflict=" << conflict
                                << " redattach=" << redattach << " error=" << (errorText != nullptr ? errorText : "")
                                << "\n";
                            out.flush();
                            return ok;
                        };
                        bool const containerOk = checkBridge("container", "hosihikari_endstone_container_attach",
                                                                     "hosihikari_endstone_container_detach",
                                                                     "hosihikari_endstone_container_last_error");
                        bool const inventoryOk = checkBridge("inventory", "hosihikari_endstone_inventory_attach",
                                                                     "hosihikari_endstone_inventory_detach",
                                                                     "hosihikari_endstone_inventory_last_error");
                        bridgesOk              = containerOk && inventoryOk;
                        out << "bridges=" << (bridgesOk ? "ok" : "FAIL") << "\n";
                        out.flush();
                    }

                    out << "sec.end\n";
                    out.flush();
                    out << "result="
                        << (baseOk && blockInventoryOk && signBridgeOk && entityContainerOk && bridgesOk ? "OK"
                                                                                                                 : "FAIL")
                        << "\n";
                    out.flush();
                    out.close();
                    FreeLibrary(shim);
                    server.shutdown();
                }
                catch (std::exception const& exception)
                {
                    out << "exception=" << exception.what() << "\n";
                    out << "result=FAIL\n";
                    out.close();
                    this->getServer().shutdown();
                }
            };
            auto task = server.getScheduler().runTaskLater(*this, *body, 20);
            out << "schedule.task=" << (task != nullptr) << "\n";
            if (!task)
            {
                out << "result=FAIL\n";
                out.flush();
                out.close();
                server.shutdown();
                return;
            }
            out.flush();
            return;
        }
        catch (std::exception const& exception)
        {
            out << "exception=" << exception.what() << "\n";
            out << "result=FAIL\n";
        }

        out << "bottom.shutdown\n";
        out.flush();
        out.close();
        server.shutdown();
    }
};

ENDSTONE_PLUGIN("shim_smoke", "1.0.0", ShimSmokePlugin)
{
    description = "Hosihikari BindingShim smoke test";
}
