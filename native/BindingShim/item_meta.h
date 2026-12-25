// Item stack readers shared by the Endstone shim bridges. The fields are read straight from
// the Bedrock stack layout; the shim does not call out-of-line game accessors.
#pragma once

#include <cstdint>
#include <string>

class ItemStackBase;

namespace hosihikari::shim
{

bool stackPresent(ItemStackBase const& stack) noexcept;

int itemCount(ItemStackBase const& stack) noexcept;

std::int32_t itemData(ItemStackBase const& stack) noexcept;

std::string itemTypeName(ItemStackBase const& stack);

struct ItemMeta
{
    std::int32_t data;
    std::string  displayName;
    std::string  loreJson;
};

ItemMeta readItemMeta(ItemStackBase const& stack);

} // namespace hosihikari::shim
