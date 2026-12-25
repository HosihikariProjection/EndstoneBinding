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
#include "bedrock/nbt/compound_tag.h"
#include "bedrock/nbt/compound_tag_variant.h"
#include "bedrock/nbt/list_tag.h"
#include "bedrock/nbt/string_tag.h"
#include "bedrock/world/item/item.h"
#include "bedrock/world/item/item_stack_base.h"
#undef protected
#undef private

#include "item_meta.h"

namespace hosihikari::shim
{
namespace
{

std::string jsonEscape(std::string_view input)
{
    std::string output;
    output.reserve(input.size() + 2);
    for (char const ch : input)
    {
        auto const code = static_cast<unsigned char>(ch);
        switch (code)
        {
            case '"':
                output += "\\\"";
                break;
            case '\\':
                output += "\\\\";
                break;
            case '\b':
                output += "\\b";
                break;
            case '\f':
                output += "\\f";
                break;
            case '\n':
                output += "\\n";
                break;
            case '\r':
                output += "\\r";
                break;
            case '\t':
                output += "\\t";
                break;
            default:
                if (code < 0x20)
                {
                    char buffer[7]{};
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(code));
                    output += buffer;
                }
                else
                {
                    output += static_cast<char>(code);
                }
                break;
        }
    }
    return output;
}

std::string jsonStringArray(std::vector<std::string> const& items)
{
    std::string output = "[";
    bool        first  = true;
    for (auto const& item : items)
    {
        if (!first)
        {
            output += ',';
        }
        first = false;
        output += '"';
        output += jsonEscape(item);
        output += '"';
    }
    output += ']';
    return output;
}

} // namespace

bool stackPresent(ItemStackBase const& stack) noexcept
{
    return stack.valid_deprecated_ && stack.count_ > 0 && (stack.item_.get() != nullptr || stack.block_ != nullptr);
}

int itemCount(ItemStackBase const& stack) noexcept
{
    return stackPresent(stack) ? static_cast<int>(stack.count_) : 0;
}

std::int32_t itemData(ItemStackBase const& stack) noexcept
{
    return static_cast<std::int32_t>(stack.aux_value_);
}

std::string itemTypeName(ItemStackBase const& stack)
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

ItemMeta readItemMeta(ItemStackBase const& stack)
{
    ItemMeta meta{};
    meta.data        = itemData(stack);
    auto const* data = stack.user_data_.get();
    if (data == nullptr)
    {
        return meta;
    }
    auto const displayIt = data->tags_.find(std::string{"display"});
    if (displayIt == data->tags_.end())
    {
        return meta;
    }
    auto const* display = std::get_if<::CompoundTag>(&displayIt->second.tag_storage);
    if (display == nullptr)
    {
        return meta;
    }
    auto const nameIt = display->tags_.find(std::string{"Name"});
    if (nameIt != display->tags_.end())
    {
        if (auto const* name = std::get_if<::StringTag>(&nameIt->second.tag_storage))
        {
            meta.displayName = name->data;
        }
    }
    auto const loreIt = display->tags_.find(std::string{"Lore"});
    if (loreIt != display->tags_.end())
    {
        if (auto const* list = std::get_if<::ListTag>(&loreIt->second.tag_storage))
        {
            std::vector<std::string> lines;
            for (auto const& entry : list->list_)
            {
                if (!entry || entry->getId() != ::Tag::Type::String)
                {
                    continue;
                }
                lines.push_back(static_cast<::StringTag const*>(entry.get())->data);
            }
            meta.loreJson = jsonStringArray(lines);
        }
    }
    return meta;
}

} // namespace hosihikari::shim
