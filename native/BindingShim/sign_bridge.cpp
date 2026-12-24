// Actor state and sign bridge for the Endstone surface.
//
// Reads actor SHEARED/LEASHED flags through the Bedrock entity context and reads or writes
// sign text through the block actor behind a dimension's BlockSource. The packet helpers decode
// Bedrock BlockActorData (56) and OpenSign (303) payloads from Endstone event objects.

#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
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
#include "bedrock/entity/gamerefs_entity/entity_context.h"
#include "bedrock/entity/gamerefs_entity/entity_registry.h"
#include "bedrock/entity/gamerefs_entity/weak_storage_entity.h"
#include "bedrock/entity/weak_entity_ref.h"
#include "bedrock/gamerefs/stack_ref_result.h"
#include "bedrock/gamerefs/weak_ref.h"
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
#include "endstone/event/event.h"
#include "endstone/event/server/packet_receive_event.h"
#include "endstone/event/server/packet_send_event.h"
#include "endstone/level/dimension.h"
#include "endstone/level/level.h"
#include "endstone/player.h"
#include "endstone/server.h"

#include "sign_bridge.h"

using hosihikari::abi::clearLastError;
using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace
{

// EndstoneActorBase stores server_ then WeakEntityRef handle_ after its interface base.
// The public interfaces are polymorphic and hold no data; Player adds the OfflinePlayer
// secondary vtable, so its base subobject is 16 bytes rather than 8.
static_assert(sizeof(endstone::Actor) == 8, "endstone::Actor layout changed");
static_assert(sizeof(endstone::Mob) == 8, "endstone::Mob layout changed");
static_assert(sizeof(endstone::Item) == 8, "endstone::Item layout changed");
static_assert(sizeof(endstone::Player) == 16, "endstone::Player layout changed");
static_assert(sizeof(::WeakEntityRef) == 24, "WeakEntityRef layout changed");

constexpr std::size_t hs_actorHandleOffset  = sizeof(endstone::Actor) + sizeof(void*);
constexpr std::size_t hs_playerHandleOffset = sizeof(endstone::Player) + sizeof(void*);

#ifdef _WIN32
static_assert(sizeof(::BlockActor) == 56, "BlockActor layout changed");
static_assert(sizeof(::VanillaBlockActor) == 248, "VanillaBlockActor layout changed");
#endif

constexpr std::int32_t hs_packetBlockActorData = 56;
constexpr std::int32_t hs_packetOpenSign       = 303;
constexpr std::size_t  hs_maxSignMessageBytes  = 64 * 1024;
constexpr std::size_t  hs_signMaxDepth         = 64;

static_assert(sizeof(HosihikariSignDecoration) == 12, "HosihikariSignDecoration layout changed");
constexpr std::size_t hs_signFrontOffset        = sizeof(::VanillaBlockActor);
constexpr std::size_t hs_signBackOffset         = hs_signFrontOffset + sizeof(void*);
constexpr std::size_t hs_signWaxedOffset        = hs_signBackOffset + sizeof(void*);
constexpr std::size_t hs_signTextMessageOffset  = 0;
constexpr std::size_t hs_signTextFilteredOffset = hs_signTextMessageOffset + 32;
constexpr std::size_t hs_signTextObjectOffset   = hs_signTextFilteredOffset + 32;
constexpr std::size_t hs_signTextCachedOffset   = hs_signTextObjectOffset + 32;
constexpr std::size_t hs_signTextColorOffset    = hs_signTextCachedOffset + 224;
constexpr std::size_t hs_signTextGlowingOffset  = hs_signTextColorOffset + 16;
#ifdef _WIN32
static_assert(sizeof(std::string) == 32, "std::string layout changed");
static_assert(hs_signTextColorOffset == 320, "SignBlockActor::Text color layout changed");
static_assert(hs_signTextGlowingOffset == 336, "SignBlockActor::Text glowing layout changed");
#endif

using HsLines = std::array<std::string, 4>;

int hs_actorFail(std::int32_t status, std::string const& message)
{
    setLastError(message.c_str());
    return status;
}

int hs_signFail(std::int32_t status, std::string const& message)
{
    setLastError(message.c_str());
    return status;
}

// ---------------------------------------------------------------- actor state

int hs_actorState(void const* actor_pointer, std::int32_t* out_state)
{
    if (out_state != nullptr)
    {
        *out_state = 0;
    }
    if (actor_pointer == nullptr || out_state == nullptr)
    {
        return hs_actorFail(hs_actor_state_invalid_argument, "actor and state output must not be null");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_actorFail(hs_actor_state_wrong_thread, "actor state read must run on the server thread");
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
        return hs_actorFail(hs_actor_state_internal_error, "the actor entity handle is no longer valid");
    }

    ::EntityContext context(registry.value(), weak.entity_);
    auto*           flags = context.tryGetComponent<::ActorDataFlagComponent>();
    if (flags == nullptr)
    {
        return hs_actorFail(hs_actor_state_internal_error, "the actor has no actor data flag component");
    }

    std::int32_t state = 0;
    if (flags->getStatusFlag(::ActorFlags::SHEARED))
    {
        state |= 1;
    }
    if (flags->getStatusFlag(::ActorFlags::LEASHED))
    {
        state |= 2;
    }
    *out_state = state;
    return hs_actor_state_ok;
}

// ---------------------------------------------------------------- sign text

HsLines hs_splitLines(std::string const& message)
{
    HsLines     lines{};
    std::size_t start = 0;
    std::size_t line  = 0;
    for (std::size_t index = 0; index <= message.size() && line < lines.size(); ++index)
    {
        if (index == message.size() || message[index] == '\n')
        {
            lines[line].assign(message, start, index - start);
            ++line;
            start = index + 1;
        }
    }
    return lines;
}

std::string hs_encodeLines(HsLines const& lines)
{
    std::string encoded;
    for (auto const& line : lines)
    {
        encoded.append(line);
        encoded.push_back('\0');
    }
    return encoded;
}

enum class HsSignLayout
{
    Ok,
    NotSign,
    InvalidLayout,
};

HsSignLayout hs_signMessagePointers(::BlockActor const* actor, std::string*& front, std::string*& back)
{
    front = nullptr;
    back  = nullptr;
    if (actor == nullptr)
    {
        return HsSignLayout::NotSign;
    }
    auto const type = actor->getType();
    if (type != ::BlockActorType::Sign && type != ::BlockActorType::HangingSign)
    {
        return HsSignLayout::NotSign;
    }

    auto const* bytes = reinterpret_cast<unsigned char const*>(actor);
    if (bytes[hs_signWaxedOffset] > 1)
    {
        // A non-boolean byte here means the block actor layout no longer matches.
        return HsSignLayout::InvalidLayout;
    }

    void* front_raw = nullptr;
    void* back_raw  = nullptr;
    std::memcpy(&front_raw, bytes + hs_signFrontOffset, sizeof(front_raw));
    std::memcpy(&back_raw, bytes + hs_signBackOffset, sizeof(back_raw));
    for (void* raw : {front_raw, back_raw})
    {
        if (raw != nullptr && reinterpret_cast<std::uintptr_t>(raw) < 0x10000)
        {
            return HsSignLayout::InvalidLayout;
        }
    }

    front = static_cast<std::string*>(front_raw);
    back  = static_cast<std::string*>(back_raw);
    return HsSignLayout::Ok;
}

bool hs_readSignMessages(::BlockActor const* actor, std::string& front, std::string& back)
{
    std::string* front_ptr = nullptr;
    std::string* back_ptr  = nullptr;
    if (hs_signMessagePointers(actor, front_ptr, back_ptr) != HsSignLayout::Ok)
    {
        return false;
    }

    auto read_side = [&](std::string const* message, std::string& out) -> bool {
        if (message == nullptr)
        {
            out.clear();
            return true;
        }
        if (message->size() > hs_maxSignMessageBytes)
        {
            return false;
        }
        out = *message;
        return true;
    };
    return read_side(front_ptr, front) && read_side(back_ptr, back);
}

bool hs_parseWritePayload(char const* text, std::size_t text_len, std::string& front, std::string& back)
{
    if (text == nullptr || text_len == 0)
    {
        return false;
    }
    std::size_t pos = 0;
    for (int side = 0; side < 2; ++side)
    {
        std::string joined;
        for (int line = 0; line < 4; ++line)
        {
            if (pos >= text_len)
            {
                return false;
            }
            char const* begin = text + pos;
            char const* end   = static_cast<char const*>(std::memchr(begin, '\0', text_len - pos));
            if (end == nullptr)
            {
                return false;
            }
            std::size_t const line_length = static_cast<std::size_t>(end - begin);
            if (line_length > hs_maxSignMessageBytes)
            {
                return false;
            }
            if (line > 0)
            {
                joined.push_back('\n');
            }
            joined.append(begin, line_length);
            if (joined.size() > hs_maxSignMessageBytes)
            {
                return false;
            }
            pos += line_length + 1;
        }
        if (side == 0)
        {
            front = std::move(joined);
        }
        else
        {
            back = std::move(joined);
        }
    }
    return pos == text_len;
}

bool hs_readSignAtDimension(endstone::Dimension& dimension,
                            std::int32_t         x,
                            std::int32_t         y,
                            std::int32_t         z,
                            std::string&         front,
                            std::string&         back)
{
    auto block = dimension.getBlockAt(x, y, z);
    if (!block)
    {
        return false;
    }
    auto const*      core_block = static_cast<endstone::core::EndstoneBlock const*>(block.get());
    ::BlockSource&   source     = core_block->block_source_.get();
    ::BlockPos const pos        = core_block->block_pos_;
    if (pos.x != x || pos.y != y || pos.z != z)
    {
        return false;
    }
    ::BlockActor const* actor = source.getBlockEntity(pos);
    std::string         from_front;
    std::string         from_back;
    if (!hs_readSignMessages(actor, from_front, from_back))
    {
        return false;
    }
    front = std::move(from_front);
    back  = std::move(from_back);
    return true;
}

// ---------------------------------------------------------------- packet readers

struct HsByteReader
{
    std::uint8_t const* data = nullptr;
    std::size_t         size = 0;
    std::size_t         pos  = 0;
    bool                ok   = true;

    bool readByte(std::uint8_t& value)
    {
        if (!ok || pos >= size)
        {
            ok = false;
            return false;
        }
        value = data[pos++];
        return true;
    }

    bool skip(std::size_t count)
    {
        if (!ok || count > size - pos)
        {
            ok = false;
            return false;
        }
        pos += count;
        return true;
    }

    bool readVarUInt32(std::uint32_t& value)
    {
        value = 0;
        for (int shift = 0; shift < 35; shift += 7)
        {
            std::uint8_t byte = 0;
            if (!readByte(byte))
            {
                return false;
            }
            value |= static_cast<std::uint32_t>(byte & 0x7F) << shift;
            if ((byte & 0x80) == 0)
            {
                return true;
            }
        }
        ok = false;
        return false;
    }

    bool readVarUInt64(std::uint64_t& value)
    {
        value = 0;
        for (int shift = 0; shift < 70; shift += 7)
        {
            std::uint8_t byte = 0;
            if (!readByte(byte))
            {
                return false;
            }
            value |= static_cast<std::uint64_t>(byte & 0x7F) << shift;
            if ((byte & 0x80) == 0)
            {
                return true;
            }
        }
        ok = false;
        return false;
    }

    bool readZigZag32(std::int32_t& value)
    {
        std::uint32_t raw = 0;
        if (!readVarUInt32(raw))
        {
            return false;
        }
        value = static_cast<std::int32_t>((raw >> 1) ^ (~(raw & 1U) + 1U));
        return true;
    }

    bool readZigZag64(std::int64_t& value)
    {
        std::uint64_t raw = 0;
        if (!readVarUInt64(raw))
        {
            return false;
        }
        value = static_cast<std::int64_t>((raw >> 1) ^ (~(raw & 1ULL) + 1ULL));
        return true;
    }

    bool readString(std::string& value)
    {
        std::uint32_t length = 0;
        if (!readVarUInt32(length) || length > size - pos)
        {
            ok = false;
            return false;
        }
        value.assign(reinterpret_cast<char const*>(data + pos), length);
        pos += length;
        return true;
    }

    bool skipValue(std::uint8_t type, std::size_t depth)
    {
        if (!ok || depth > hs_signMaxDepth)
        {
            ok = false;
            return false;
        }
        switch (type)
        {
            case 0:
                return true;
            case 1:
                return skip(1);
            case 2:
                return skip(2); // little-endian short
            case 3:
            {
                std::int32_t ignored = 0;
                return readZigZag32(ignored);
            }
            case 4:
            {
                std::int64_t ignored = 0;
                return readZigZag64(ignored);
            }
            case 5:
                return skip(4); // little-endian float
            case 6:
                return skip(8); // little-endian double
            case 7:
            {
                std::int32_t count = 0;
                if (!readZigZag32(count) || count < 0)
                {
                    ok = false;
                    return false;
                }
                return skip(static_cast<std::size_t>(count));
            }
            case 8:
            {
                std::string ignored;
                return readString(ignored);
            }
            case 9:
            {
                std::uint8_t element_type = 0;
                std::int32_t count        = 0;
                if (!readByte(element_type) || !readZigZag32(count) || count < 0)
                {
                    ok = false;
                    return false;
                }
                for (std::int32_t index = 0; index < count; ++index)
                {
                    if (!skipValue(element_type, depth + 1))
                    {
                        return false;
                    }
                }
                return true;
            }
            case 10:
            {
                while (true)
                {
                    std::uint8_t child_type = 0;
                    if (!readByte(child_type))
                    {
                        return false;
                    }
                    if (child_type == 0)
                    {
                        return true;
                    }
                    std::string name;
                    if (!readString(name) || !skipValue(child_type, depth + 1))
                    {
                        return false;
                    }
                }
            }
            case 11:
            {
                std::int32_t count = 0;
                if (!readZigZag32(count) || count < 0)
                {
                    ok = false;
                    return false;
                }
                return skip(static_cast<std::size_t>(count) * 4);
            }
            case 12:
            {
                std::int32_t count = 0;
                if (!readZigZag32(count) || count < 0)
                {
                    ok = false;
                    return false;
                }
                return skip(static_cast<std::size_t>(count) * 8);
            }
            default:
                ok = false;
                return false;
        }
    }

    bool parseSignSide(std::string& text, bool& has_text)
    {
        while (true)
        {
            std::uint8_t type = 0;
            if (!readByte(type))
            {
                return false;
            }
            if (type == 0)
            {
                return ok;
            }
            if (type > 12)
            {
                ok = false;
                return false;
            }
            std::string name;
            if (!readString(name))
            {
                return false;
            }
            if (type == 8 && name == "Text")
            {
                if (!readString(text))
                {
                    return false;
                }
                has_text = true;
            }
            else if (!skipValue(type, 2))
            {
                return false;
            }
        }
    }

    bool parseSignRoot(std::string& front, std::string& back, bool& has_front, bool& has_back)
    {
        std::uint8_t root_type = 0;
        if (!readByte(root_type) || root_type != 10)
        {
            ok = false;
            return false;
        }
        std::string root_name;
        if (!readString(root_name))
        {
            return false;
        }
        while (true)
        {
            std::uint8_t type = 0;
            if (!readByte(type))
            {
                return false;
            }
            if (type == 0)
            {
                return ok;
            }
            if (type > 12)
            {
                ok = false;
                return false;
            }
            std::string name;
            if (!readString(name))
            {
                return false;
            }
            if (type == 10 && (name == "FrontText" || name == "BackText"))
            {
                std::string text;
                bool        has_text = false;
                if (!parseSignSide(text, has_text))
                {
                    return false;
                }
                if (name == "FrontText")
                {
                    has_front = true;
                    front     = std::move(text);
                }
                else
                {
                    has_back = true;
                    back     = std::move(text);
                }
            }
            else if (!skipValue(type, 1))
            {
                return false;
            }
        }
    }
};

struct HsOpenSignRecord
{
    std::int32_t x        = 0;
    std::int32_t y        = 0;
    std::int32_t z        = 0;
    bool         is_front = true;
};

std::mutex                                        g_openSignMutex;
std::unordered_map<void const*, HsOpenSignRecord> g_openSigns;

void hs_recordOpenSign(void const* player, HsOpenSignRecord const& record)
{
    if (player == nullptr)
    {
        return;
    }
    std::lock_guard lock(g_openSignMutex);
    if (g_openSigns.size() > 512 && !g_openSigns.contains(player))
    {
        g_openSigns.clear();
    }
    g_openSigns[player] = record;
}

bool hs_takeOpenSign(void const* player, std::int32_t x, std::int32_t y, std::int32_t z, bool& is_front)
{
    if (player == nullptr)
    {
        return false;
    }
    std::lock_guard lock(g_openSignMutex);
    auto const      found = g_openSigns.find(player);
    if (found == g_openSigns.end())
    {
        return false;
    }
    if (found->second.x != x || found->second.y != y || found->second.z != z)
    {
        return false;
    }
    is_front = found->second.is_front;
    g_openSigns.erase(found);
    return true;
}

template <typename EventType>
EventType const* hs_packetEvent(void const* pointer)
{
    auto const* base = static_cast<endstone::Event const*>(pointer);
    return static_cast<EventType const*>(base);
}

bool hs_readSignPosition(HsByteReader& reader, std::int32_t& x, std::int32_t& y, std::int32_t& z)
{
    return reader.readZigZag32(x) && reader.readZigZag32(y) && reader.readZigZag32(z);
}

int hs_signOpenPacket(void const*   event_pointer,
                      std::int32_t* out_x,
                      std::int32_t* out_y,
                      std::int32_t* out_z,
                      std::int32_t* out_is_front)
{
    if (event_pointer == nullptr)
    {
        return hs_signFail(hs_sign_packet_invalid_argument, "packet event must not be null");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_signFail(hs_sign_packet_wrong_thread, "packet decode must run on the server thread");
    }
    auto const& event = *hs_packetEvent<endstone::PacketSendEvent>(event_pointer);
    if (event.getPacketId() != hs_packetOpenSign)
    {
        return hs_sign_packet_ignored;
    }
    std::string_view const payload = event.getPayload();
    HsByteReader           reader{reinterpret_cast<std::uint8_t const*>(payload.data()), payload.size()};
    std::int32_t           x = 0;
    std::int32_t           y = 0;
    std::int32_t           z = 0;
    if (!hs_readSignPosition(reader, x, y, z))
    {
        return hs_signFail(hs_sign_packet_internal_error, "malformed OpenSign packet position");
    }
    std::uint8_t front_byte = 0;
    if (!reader.readByte(front_byte))
    {
        return hs_signFail(hs_sign_packet_internal_error, "malformed OpenSign packet front flag");
    }
    bool const is_front = front_byte != 0;
    if (out_x != nullptr)
    {
        *out_x = x;
    }
    if (out_y != nullptr)
    {
        *out_y = y;
    }
    if (out_z != nullptr)
    {
        *out_z = z;
    }
    if (out_is_front != nullptr)
    {
        *out_is_front = is_front ? 1 : 0;
    }
    hs_recordOpenSign(event.getPlayer(), HsOpenSignRecord{x, y, z, is_front});
    return hs_sign_packet_ok;
}

int hs_signEditPacket(void const*             event_pointer,
                      HosihikariSignEditInfo* out_info,
                      char*                   out_lines,
                      std::size_t             capacity,
                      std::size_t*            length)
{
    if (length != nullptr)
    {
        *length = 0;
    }
    if (out_info != nullptr)
    {
        out_info->x        = 0;
        out_info->y        = 0;
        out_info->z        = 0;
        out_info->is_front = 1;
    }
    if (event_pointer == nullptr || out_info == nullptr || length == nullptr || (out_lines == nullptr && capacity != 0))
    {
        return hs_signFail(hs_sign_packet_invalid_argument, "packet event, output info and length must not be null");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_signFail(hs_sign_packet_wrong_thread, "packet decode must run on the server thread");
    }
    auto const& event = *hs_packetEvent<endstone::PacketReceiveEvent>(event_pointer);
    if (event.getPacketId() != hs_packetBlockActorData)
    {
        return hs_sign_packet_ignored;
    }
    std::string_view const payload = event.getPayload();
    HsByteReader           reader{reinterpret_cast<std::uint8_t const*>(payload.data()), payload.size()};
    std::int32_t           x = 0;
    std::int32_t           y = 0;
    std::int32_t           z = 0;
    if (!hs_readSignPosition(reader, x, y, z))
    {
        return hs_signFail(hs_sign_packet_internal_error, "malformed BlockActorData packet position");
    }
    std::string front;
    std::string back;
    bool        has_front = false;
    bool        has_back  = false;
    if (!reader.parseSignRoot(front, back, has_front, has_back))
    {
        return hs_signFail(hs_sign_packet_internal_error, "malformed BlockActorData sign NBT");
    }
    if (!has_front && !has_back)
    {
        return hs_sign_packet_ignored;
    }

    bool is_front = true;
    bool resolved = false;
    if (has_front && !has_back)
    {
        is_front = true;
        resolved = true;
    }
    else if (!has_front && has_back)
    {
        is_front = false;
        resolved = true;
    }
    auto const* player = event.getPlayer();
    if (player != nullptr)
    {
        // The packet event runs before Bedrock applies the update, so the world still
        // holds the previous sign text.
        auto const* actor = static_cast<endstone::Actor const*>(player);
        std::string old_front;
        std::string old_back;
        if (!resolved && hs_readSignAtDimension(actor->getDimension(), x, y, z, old_front, old_back))
        {
            bool const front_changed = has_front && front != old_front;
            bool const back_changed  = has_back && back != old_back;
            if (front_changed && !back_changed)
            {
                is_front = true;
                resolved = true;
            }
            else if (back_changed && !front_changed)
            {
                is_front = false;
                resolved = true;
            }
        }
    }
    bool open_side = true;
    if (hs_takeOpenSign(player, x, y, z, open_side) && !resolved)
    {
        is_front = open_side;
        resolved = true;
    }
    (void)resolved;

    out_info->x        = x;
    out_info->y        = y;
    out_info->z        = z;
    out_info->is_front = is_front ? 1 : 0;

    std::string chosen =
        is_front ? (has_front ? std::move(front) : std::string{}) : (has_back ? std::move(back) : std::string{});
    std::string encoded = hs_encodeLines(hs_splitLines(chosen));
    *length             = encoded.size();
    if (out_lines == nullptr && capacity == 0)
    {
        return hs_sign_packet_ok;
    }
    if (out_lines == nullptr || capacity < encoded.size())
    {
        return hs_signFail(hs_sign_packet_invalid_argument, "sign edit output buffer is too small");
    }
    std::memcpy(out_lines, encoded.data(), encoded.size());
    return hs_sign_packet_ok;
}

int hs_signRead(char const*  world,
                std::size_t  world_len,
                std::int32_t x,
                std::int32_t y,
                std::int32_t z,
                char*        out,
                std::size_t  capacity,
                std::size_t* length)
{
    if (length != nullptr)
    {
        *length = 0;
    }
    if (world == nullptr && world_len != 0)
    {
        return hs_signFail(hs_sign_invalid_argument, "world pointer is null");
    }
    if (length == nullptr || (out == nullptr && capacity != 0))
    {
        return hs_signFail(hs_sign_invalid_argument,
                           "length must not be null and output pointer is required with capacity");
    }
    std::string_view const world_view(world != nullptr ? world : "", world_len);
    if (world_view.empty())
    {
        return hs_signFail(hs_sign_unknown_world, "world name is empty");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_signFail(hs_sign_wrong_thread, "sign read must run on the server thread");
    }
    auto* level = server.getLevel();
    if (level == nullptr)
    {
        return hs_signFail(hs_sign_unknown_world, "the server level is not available");
    }
    auto* dimension = level->getDimension(std::string(world_view));
    if (dimension == nullptr)
    {
        return hs_signFail(hs_sign_unknown_world, std::format("world '{}' was not found", world_view));
    }
    auto block = dimension->getBlockAt(x, y, z);
    if (!block)
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' is not available", x, y, z, world_view));
    }
    auto const*      core_block = static_cast<endstone::core::EndstoneBlock const*>(block.get());
    ::BlockSource&   source     = core_block->block_source_.get();
    ::BlockPos const pos        = core_block->block_pos_;
    if (pos.x != x || pos.y != y || pos.z != z)
    {
        return hs_signFail(hs_sign_internal_error, std::format("block at {}, {}, {} in '{}' resolved to {}, {}, {}", x,
                                                               y, z, world_view, pos.x, pos.y, pos.z));
    }
    ::BlockActor const* actor = source.getBlockEntity(pos);
    if (actor == nullptr)
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' has no block entity", x, y, z, world_view));
    }
    std::string front;
    std::string back;
    if (!hs_readSignMessages(actor, front, back))
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' is not a sign", x, y, z, world_view));
    }
    std::string encoded;
    encoded.reserve(256);
    auto const        front_lines   = hs_splitLines(front);
    auto const        back_lines    = hs_splitLines(back);
    std::string const front_payload = hs_encodeLines(front_lines);
    std::string const back_payload  = hs_encodeLines(back_lines);
    encoded.append(front_payload);
    encoded.append(back_payload);
    *length = encoded.size();
    if (out == nullptr && capacity == 0)
    {
        return hs_sign_ok;
    }
    if (out == nullptr || capacity < encoded.size())
    {
        return hs_signFail(hs_sign_invalid_argument, "sign output buffer is too small");
    }
    std::memcpy(out, encoded.data(), encoded.size());
    return hs_sign_ok;
}

struct HsSignTarget
{
    ::BlockSource*      source = nullptr;
    ::BlockActor const* actor  = nullptr;
};

int hs_locateSignTarget(char const*   world,
                        std::size_t   world_len,
                        std::int32_t  x,
                        std::int32_t  y,
                        std::int32_t  z,
                        char const*   operation,
                        HsSignTarget& out)
{
    out = {};
    std::string_view const world_view(world != nullptr ? world : "", world_len);
    if (world_view.empty())
    {
        return hs_signFail(hs_sign_unknown_world, "world name is empty");
    }
    auto const& server = endstone::detail::getServer();
    if (!server.isPrimaryThread())
    {
        return hs_signFail(hs_sign_wrong_thread, std::format("{} must run on the server thread", operation));
    }
    auto* level = server.getLevel();
    if (level == nullptr)
    {
        return hs_signFail(hs_sign_unknown_world, "the server level is not available");
    }
    auto* dimension = level->getDimension(std::string(world_view));
    if (dimension == nullptr)
    {
        return hs_signFail(hs_sign_unknown_world, std::format("world '{}' was not found", world_view));
    }
    auto block = dimension->getBlockAt(x, y, z);
    if (!block)
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' is not available", x, y, z, world_view));
    }
    auto const*      core_block = static_cast<endstone::core::EndstoneBlock const*>(block.get());
    ::BlockSource&   source     = core_block->block_source_.get();
    ::BlockPos const pos        = core_block->block_pos_;
    if (pos.x != x || pos.y != y || pos.z != z)
    {
        return hs_signFail(hs_sign_internal_error, std::format("block at {}, {}, {} in '{}' resolved to {}, {}, {}", x,
                                                               y, z, world_view, pos.x, pos.y, pos.z));
    }
    ::BlockActor const* actor = source.getBlockEntity(pos);
    if (actor == nullptr)
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' has no block entity", x, y, z, world_view));
    }
    out.source = &source;
    out.actor  = actor;
    return hs_sign_ok;
}

std::uint32_t hs_channelToByte(float value)
{
    if (!(value > 0.0f))
    {
        return 0;
    }
    float const clamped = value < 1.0f ? value : 1.0f;
    return static_cast<std::uint32_t>(std::lround(clamped * 255.0f));
}

std::uint32_t hs_colorToRgb(float const* channels)
{
    return (hs_channelToByte(channels[0]) << 16) | (hs_channelToByte(channels[1]) << 8) | hs_channelToByte(channels[2]);
}

bool hs_decodeSideDecoration(std::string const* text, bool front, HosihikariSignDecoration& out)
{
    auto const* bytes = reinterpret_cast<unsigned char const*>(text);
    float       channels[4]{};
    std::memcpy(channels, bytes + hs_signTextColorOffset, sizeof(channels));
    std::uint8_t const glowing = bytes[hs_signTextGlowingOffset];
    if (glowing > 1)
    {
        return false;
    }
    std::uint32_t const color = hs_colorToRgb(channels);
    if (front)
    {
        out.front_color   = color;
        out.front_glowing = glowing;
    }
    else
    {
        out.back_color   = color;
        out.back_glowing = glowing;
    }
    return true;
}

void hs_encodeSideDecoration(std::string* text, std::uint32_t color, std::uint8_t glowing)
{
    auto* bytes       = reinterpret_cast<unsigned char*>(text);
    float channels[4] = {
        static_cast<float>((color >> 16) & 0xFFu) / 255.0f,
        static_cast<float>((color >> 8) & 0xFFu) / 255.0f,
        static_cast<float>(color & 0xFFu) / 255.0f,
        1.0f,
    };
    std::memcpy(bytes + hs_signTextColorOffset, channels, sizeof(channels));
    bytes[hs_signTextGlowingOffset] = glowing;
}

int hs_applySignWrite(char const*                     world,
                      std::size_t                     world_len,
                      std::int32_t                    x,
                      std::int32_t                    y,
                      std::int32_t                    z,
                      std::string                     front_message,
                      std::string                     back_message,
                      HosihikariSignDecoration const* decoration,
                      char const*                     operation)
{
    HsSignTarget target;
    int const    located = hs_locateSignTarget(world, world_len, x, y, z, operation, target);
    if (located != hs_sign_ok)
    {
        return located;
    }
    std::string*           front_ptr = nullptr;
    std::string*           back_ptr  = nullptr;
    auto const             layout    = hs_signMessagePointers(target.actor, front_ptr, back_ptr);
    std::string_view const world_view(world != nullptr ? world : "", world_len);
    if (layout == HsSignLayout::NotSign)
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' is not a sign", x, y, z, world_view));
    }
    if (layout != HsSignLayout::Ok || front_ptr == nullptr || back_ptr == nullptr)
    {
        return hs_signFail(hs_sign_internal_error,
                           std::format("sign text layout at {}, {}, {} in '{}' is unavailable", x, y, z, world_view));
    }
    if (decoration != nullptr)
    {
        auto* actor_bytes = const_cast<unsigned char*>(reinterpret_cast<unsigned char const*>(target.actor));
        actor_bytes[hs_signWaxedOffset] = decoration->waxed;
        hs_encodeSideDecoration(front_ptr, decoration->front_color, decoration->front_glowing);
        hs_encodeSideDecoration(back_ptr, decoration->back_color, decoration->back_glowing);
    }
    *front_ptr           = std::move(front_message);
    *back_ptr            = std::move(back_message);
    auto* vanilla        = const_cast<::VanillaBlockActor*>(static_cast<::VanillaBlockActor const*>(target.actor));
    auto* main_component = static_cast<::IVanillaMainBlockActorComponent*>(vanilla);
    main_component->setChanged();
    main_component->onChanged(*target.source);
    target.source->fireBlockEntityChanged(*const_cast<::BlockActor*>(target.actor));
    return hs_sign_ok;
}

int hs_signWrite(char const*  world,
                 std::size_t  world_len,
                 std::int32_t x,
                 std::int32_t y,
                 std::int32_t z,
                 char const*  text,
                 std::size_t  text_len)
{
    if (world == nullptr && world_len != 0)
    {
        return hs_signFail(hs_sign_invalid_argument, "world pointer is null");
    }
    if (text == nullptr)
    {
        return hs_signFail(hs_sign_invalid_argument, "sign text pointer is null");
    }
    std::string front_message;
    std::string back_message;
    if (!hs_parseWritePayload(text, text_len, front_message, back_message))
    {
        return hs_signFail(hs_sign_invalid_argument,
                           "sign text must be exactly 8 NUL-terminated lines within 64 KiB per face");
    }
    return hs_applySignWrite(world, world_len, x, y, z, std::move(front_message), std::move(back_message), nullptr,
                             "sign write");
}

int hs_signReadDecoration(char const*               world,
                          std::size_t               world_len,
                          std::int32_t              x,
                          std::int32_t              y,
                          std::int32_t              z,
                          HosihikariSignDecoration* out_decoration)
{
    if (out_decoration != nullptr)
    {
        *out_decoration = {};
    }
    if (world == nullptr && world_len != 0)
    {
        return hs_signFail(hs_sign_invalid_argument, "world pointer is null");
    }
    if (out_decoration == nullptr)
    {
        return hs_signFail(hs_sign_invalid_argument, "sign decoration output must not be null");
    }
    HsSignTarget target;
    int const    located = hs_locateSignTarget(world, world_len, x, y, z, "sign decoration read", target);
    if (located != hs_sign_ok)
    {
        return located;
    }
    std::string*           front_ptr = nullptr;
    std::string*           back_ptr  = nullptr;
    auto const             layout    = hs_signMessagePointers(target.actor, front_ptr, back_ptr);
    std::string_view const world_view(world != nullptr ? world : "", world_len);
    if (layout == HsSignLayout::NotSign)
    {
        return hs_signFail(hs_sign_not_sign,
                           std::format("block at {}, {}, {} in '{}' is not a sign", x, y, z, world_view));
    }
    if (layout != HsSignLayout::Ok || front_ptr == nullptr || back_ptr == nullptr)
    {
        return hs_signFail(hs_sign_internal_error,
                           std::format("sign decoration layout at {}, {}, {} in '{}' is unavailable", x, y, z,
                                       world_view));
    }
    HosihikariSignDecoration result{};
    auto const*              actor_bytes = reinterpret_cast<unsigned char const*>(target.actor);
    result.waxed                         = actor_bytes[hs_signWaxedOffset];
    if (!hs_decodeSideDecoration(front_ptr, true, result) || !hs_decodeSideDecoration(back_ptr, false, result))
    {
        return hs_signFail(hs_sign_internal_error,
                           std::format("sign decoration layout at {}, {}, {} in '{}' is unavailable", x, y, z,
                                       world_view));
    }
    *out_decoration = result;
    return hs_sign_ok;
}

int hs_signWriteDecoration(char const*                     world,
                           std::size_t                     world_len,
                           std::int32_t                    x,
                           std::int32_t                    y,
                           std::int32_t                    z,
                           HosihikariSignDecoration const* decoration,
                           char const*                     text,
                           std::size_t                     text_len)
{
    if (world == nullptr && world_len != 0)
    {
        return hs_signFail(hs_sign_invalid_argument, "world pointer is null");
    }
    if (decoration == nullptr)
    {
        return hs_signFail(hs_sign_invalid_argument, "sign decoration must not be null");
    }
    if (decoration->front_color > 0x00FFFFFFu || decoration->back_color > 0x00FFFFFFu)
    {
        return hs_signFail(hs_sign_invalid_argument, "sign decoration colors must be 0x00RRGGBB");
    }
    if (decoration->front_glowing > 1 || decoration->back_glowing > 1 || decoration->waxed > 1)
    {
        return hs_signFail(hs_sign_invalid_argument, "sign decoration flags must be 0 or 1");
    }
    if (text == nullptr)
    {
        return hs_signFail(hs_sign_invalid_argument, "sign text pointer is null");
    }
    std::string front_message;
    std::string back_message;
    if (!hs_parseWritePayload(text, text_len, front_message, back_message))
    {
        return hs_signFail(hs_sign_invalid_argument,
                           "sign text must be exactly 8 NUL-terminated lines within 64 KiB per face");
    }
    return hs_applySignWrite(world, world_len, x, y, z, std::move(front_message), std::move(back_message), decoration,
                             "sign decoration write");
}

} // namespace

extern "C"
{

int hosihikari_endstone_actor_state(const void* actor, std::int32_t* out_state) noexcept
{
    try
    {
        clearLastError();
        return hs_actorState(actor, out_state);
    }
    catch (std::exception const& error)
    {
        return hs_actorFail(hs_actor_state_internal_error, std::format("actor state read failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_actorFail(hs_actor_state_internal_error, "actor state read failed: unknown exception");
    }
}

const char* hosihikari_endstone_actor_state_last_error() noexcept
{
    return lastError();
}

int hosihikari_endstone_sign_read(const char*  world,
                                  std::size_t  world_len,
                                  std::int32_t x,
                                  std::int32_t y,
                                  std::int32_t z,
                                  char*        out,
                                  std::size_t  capacity,
                                  std::size_t* length) noexcept
{
    try
    {
        clearLastError();
        return hs_signRead(world, world_len, x, y, z, out, capacity, length);
    }
    catch (std::exception const& error)
    {
        return hs_signFail(hs_sign_internal_error, std::format("sign read failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_signFail(hs_sign_internal_error, "sign read failed: unknown exception");
    }
}

int hosihikari_endstone_sign_write(const char*  world,
                                   std::size_t  world_len,
                                   std::int32_t x,
                                   std::int32_t y,
                                   std::int32_t z,
                                   const char*  text,
                                   std::size_t  text_len) noexcept
{
    try
    {
        clearLastError();
        return hs_signWrite(world, world_len, x, y, z, text, text_len);
    }
    catch (std::exception const& error)
    {
        return hs_signFail(hs_sign_internal_error, std::format("sign write failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_signFail(hs_sign_internal_error, "sign write failed: unknown exception");
    }
}

const char* hosihikari_endstone_sign_last_error() noexcept
{
    return lastError();
}

int hosihikari_endstone_sign_read_decoration(const char*               world,
                                             std::size_t               world_len,
                                             std::int32_t              x,
                                             std::int32_t              y,
                                             std::int32_t              z,
                                             HosihikariSignDecoration* out_decoration) noexcept
{
    try
    {
        clearLastError();
        return hs_signReadDecoration(world, world_len, x, y, z, out_decoration);
    }
    catch (std::exception const& error)
    {
        return hs_signFail(hs_sign_internal_error, std::format("sign decoration read failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_signFail(hs_sign_internal_error, "sign decoration read failed: unknown exception");
    }
}

int hosihikari_endstone_sign_write_decoration(const char*                     world,
                                              std::size_t                     world_len,
                                              std::int32_t                    x,
                                              std::int32_t                    y,
                                              std::int32_t                    z,
                                              const HosihikariSignDecoration* decoration,
                                              const char*                     text,
                                              std::size_t                     text_len) noexcept
{
    try
    {
        clearLastError();
        return hs_signWriteDecoration(world, world_len, x, y, z, decoration, text, text_len);
    }
    catch (std::exception const& error)
    {
        return hs_signFail(hs_sign_internal_error, std::format("sign decoration write failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_signFail(hs_sign_internal_error, "sign decoration write failed: unknown exception");
    }
}

int hosihikari_endstone_sign_open_packet(const void*   packet_send_event,
                                         std::int32_t* out_x,
                                         std::int32_t* out_y,
                                         std::int32_t* out_z,
                                         std::int32_t* out_is_front) noexcept
{
    try
    {
        clearLastError();
        return hs_signOpenPacket(packet_send_event, out_x, out_y, out_z, out_is_front);
    }
    catch (std::exception const& error)
    {
        return hs_signFail(hs_sign_packet_internal_error, std::format("OpenSign decode failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_signFail(hs_sign_packet_internal_error, "OpenSign decode failed: unknown exception");
    }
}

int hosihikari_endstone_sign_edit_packet(const void*             packet_receive_event,
                                         HosihikariSignEditInfo* out_info,
                                         char*                   out_lines,
                                         std::size_t             capacity,
                                         std::size_t*            length) noexcept
{
    try
    {
        clearLastError();
        return hs_signEditPacket(packet_receive_event, out_info, out_lines, capacity, length);
    }
    catch (std::exception const& error)
    {
        return hs_signFail(hs_sign_packet_internal_error, std::format("sign edit decode failed: {}", error.what()));
    }
    catch (...)
    {
        return hs_signFail(hs_sign_packet_internal_error, "sign edit decode failed: unknown exception");
    }
}

} // extern "C"
