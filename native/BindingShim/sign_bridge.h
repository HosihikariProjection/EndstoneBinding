// Actor state and sign bridge for the Endstone surface.
//
// Endstone 0.11.16 exposes no sheared/leashed flags, sign text snapshot, or sign write helper.
// The shim reads actor flags through the entity data component and reads or writes sign text
// through the block entity behind a dimension's BlockSource. The packet helpers decode the
// Bedrock BlockActorData (56) and OpenSign (303) payloads from Endstone packet events.
#pragma once

#include <cstddef>
#include <cstdint>

#include "hosihikari_abi.h"

extern "C"
{

enum HosihikariActorStateStatus : std::int32_t
{
    hs_actor_state_ok               = 0,
    hs_actor_state_invalid_argument = 1, // null actor or output pointer
    hs_actor_state_wrong_thread     = 5, // called off the server thread
    hs_actor_state_internal_error   = 6, // native exception or unavailable entity data
};

// Reads the status flags of an Endstone actor wrapper (the public endstone::Actor pointer).
// `out_state` receives bit0 = SHEARED, bit1 = LEASHED. The actor must still be valid; an
// expired handle or missing flag component reports hs_actor_state_internal_error.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_actor_state(const void* actor, std::int32_t* out_state) noexcept;

HOSIHIKARI_SHIM_EXPORT const char* hosihikari_endstone_actor_state_last_error() noexcept;

enum HosihikariSignStatus : std::int32_t
{
    hs_sign_ok               = 0,
    hs_sign_invalid_argument = 1, // null/empty argument, or output buffer too small
    hs_sign_unknown_world    = 2, // no dimension with that name
    hs_sign_not_sign         = 3, // no block entity, or block entity is not a sign
    hs_sign_wrong_thread     = 5, // called off the server thread
    hs_sign_internal_error   = 6, // native exception or layout failure
};

// Reads both sides of the sign at (x, y, z) in the named dimension.
// The output payload is 8 NUL-terminated UTF-8 lines: 4 front lines then 4 back lines.
// `length` receives the total byte count including the 8 terminators. Passing out = null
// with capacity = 0 queries the required length and returns hs_sign_ok.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_sign_read(const char*  world,
                                                         std::size_t  world_len,
                                                         std::int32_t x,
                                                         std::int32_t y,
                                                         std::int32_t z,
                                                         char*        out,
                                                         std::size_t  capacity,
                                                         std::size_t* length) noexcept;

// Replaces both sides of the sign at (x, y, z) in the named dimension.
// `text` is the same 8 NUL-terminated UTF-8 lines as hosihikari_endstone_sign_read produces:
// 4 front lines then 4 back lines, and must consume exactly text_len bytes. Each side's four
// lines are joined with '\n' and stored in the sign's Text::mMessage; four empty lines clear
// that side. Returns hs_sign_invalid_argument for a null, empty or malformed payload, trailing
// bytes after the eighth line, or a side message over 64 KiB. The block actor is marked
// changed and announced after both sides are written. Must run on the server thread.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_sign_write(const char*  world,
                                                          std::size_t  world_len,
                                                          std::int32_t x,
                                                          std::int32_t y,
                                                          std::int32_t z,
                                                          const char*  text,
                                                          std::size_t  text_len) noexcept;

struct HosihikariSignDecoration
{
    std::uint32_t front_color;   // 0x00RRGGBB
    std::uint32_t back_color;    // 0x00RRGGBB
    std::uint8_t  front_glowing; // 0/1
    std::uint8_t  back_glowing;  // 0/1
    std::uint8_t  waxed;         // 0/1
    std::uint8_t  reserved;      // 0
};

// Reads the color, glowing and waxed decoration of both sign sides.
// Colors are reported as 0x00RRGGBB from the sign's normalized RGB color channels, ignoring
// alpha; glowing and waxed are 0 or 1. The output is zeroed on entry and returns
// hs_sign_ok only when the sign layout is readable. Must run on the server thread.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_sign_read_decoration(const char*               world,
                                                                    std::size_t               world_len,
                                                                    std::int32_t              x,
                                                                    std::int32_t              y,
                                                                    std::int32_t              z,
                                                                    HosihikariSignDecoration* out_decoration) noexcept;

// Replaces both text faces and their decoration in one call.
// `decoration` carries 0x00RRGGBB colors and 0/1 flags; colors above 0x00FFFFFF and flags
// other than 0/1 are rejected. `text` follows the same 8 NUL-terminated line payload rules
// as hosihikari_endstone_sign_write. The text, per-side color/glowing fields, and waxed bit
// are written before the block actor is marked changed and announced. Must run on the
// server thread.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_sign_write_decoration(const char*                     world,
                                                                     std::size_t                     world_len,
                                                                     std::int32_t                    x,
                                                                     std::int32_t                    y,
                                                                     std::int32_t                    z,
                                                                     const HosihikariSignDecoration* decoration,
                                                                     const char*                     text,
                                                                     std::size_t                     text_len) noexcept;

HOSIHIKARI_SHIM_EXPORT const char* hosihikari_endstone_sign_last_error() noexcept;

enum HosihikariSignPacketStatus : std::int32_t
{
    hs_sign_packet_ok               = 0,
    hs_sign_packet_invalid_argument = 1, // null/empty argument, or output buffer too small
    hs_sign_packet_ignored          = 2, // event is not the packet this helper decodes
    hs_sign_packet_wrong_thread     = 5, // called off the server thread
    hs_sign_packet_internal_error   = 6, // malformed payload or native exception
};

struct HosihikariSignEditInfo
{
    std::int32_t x;
    std::int32_t y;
    std::int32_t z;
    std::int32_t is_front; // 1 = front, 0 = back
};

// Decodes an Endstone PacketSendEvent carrying an OpenSign packet (id 303). `event` is the
// Endstone Event pointer delivered to a managed handler. The call also remembers the opened
// side for this player/position so a later sign edit with unchanged text still resolves its
// face. Output pointers may be null. Returns hs_sign_packet_ignored for other packets.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_sign_open_packet(const void*   packet_send_event,
                                                                std::int32_t* out_x,
                                                                std::int32_t* out_y,
                                                                std::int32_t* out_z,
                                                                std::int32_t* out_is_front) noexcept;

// Decodes an Endstone PacketReceiveEvent carrying a sign BlockActorData packet (id 56).
// `out_lines` receives 4 NUL-terminated UTF-8 lines for the edited side; `length` receives
// their total byte count including terminators. Passing out_lines = null with capacity = 0
// queries the required length. The edited face is resolved by comparing the packet's two
// sides against the current sign before Bedrock applies it; when the text is unchanged the
// remembered OpenSign side is used, and front is the final fallback. Returns
// hs_sign_packet_ignored for other packets and BlockActorData that carries no sign text.
HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_sign_edit_packet(const void*             packet_receive_event,
                                                                HosihikariSignEditInfo* out_info,
                                                                char*                   out_lines,
                                                                std::size_t             capacity,
                                                                std::size_t*            length) noexcept;

} // extern "C"
