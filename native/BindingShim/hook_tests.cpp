// Native harness for the inline patcher and the Endstone hook bridge. Runs standalone (no game
// module): every target is a function in this executable.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "hook_bridge.h"
#include "hosihikari_abi.h"
#include "inline_hook.h"

namespace {

int failures = 0;

void check(bool condition, char const* name)
{
    if (!condition) {
        ++failures;
        std::printf("FAIL %s\n", name);
    } else {
        std::printf("ok %s\n", name);
    }
}

char order[64];
std::size_t orderLength = 0;

void note(char mark)
{
    if (orderLength < sizeof(order) - 1) {
        order[orderLength++] = mark;
    }
}

extern "C" __declspec(noinline) int target_add(int left, int right) { return left + right; }

volatile int rip_table[4] = {10, 20, 30, 40};

extern "C" __declspec(noinline) int target_rip(int index) { return rip_table[index & 3]; }

int (*volatile call_target)(int, int) = &target_add;

int calls = 0;

extern "C" int detour_a(int left, int right);
extern "C" int detour_b(int left, int right);
extern "C" int detour_c(int left, int right);

using Fn = int (*)(int, int);

#define HS_DETOUR(name, mark)                                                       \
    extern "C" __declspec(noinline) int name(int left, int right)                   \
    {                                                                               \
        ++calls;                                                                    \
        note(mark);                                                                 \
        return reinterpret_cast<Fn>(original_for_##name)(left, right);              \
    }

void* original_for_detour_a = nullptr;
void* original_for_detour_b = nullptr;
void* original_for_detour_c = nullptr;

HS_DETOUR(detour_a, 'a')
HS_DETOUR(detour_b, 'b')
HS_DETOUR(detour_c, 'c')

void reset()
{
    orderLength = 0;
    calls = 0;
}

std::string last_error()
{
    auto const* message = hosihikari_endstone_hook_last_error();
    return message == nullptr ? std::string() : std::string(message);
}

}  // namespace

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // Decoder shapes.
    {
        hosihikari::inline_hook::decoded_instruction instruction;
        std::uint8_t const endbr[] = {0xF3, 0x0F, 0x1E, 0xFA, 0xC3};
        check(
            hosihikari::inline_hook::decode_instruction(endbr, instruction) == 4
                && !instruction.terminal,
            "endbr64 decodes to 4 bytes"
        );
        std::uint8_t const short_jcc[] = {0x74, 0x05, 0xC3};
        check(
            hosihikari::inline_hook::decode_instruction(short_jcc, instruction) == 2
                && instruction.rel8 && !instruction.terminal,
            "short Jcc decodes with a rel8 branch"
        );
        std::uint8_t const jump_register[] = {0xFF, 0xE0, 0xC3};
        check(
            hosihikari::inline_hook::decode_instruction(jump_register, instruction) == 2
                && instruction.terminal,
            "jmp rax is terminal"
        );
    }

    // Non-executable and null targets are refused.
    {
        void* handle = nullptr;
        void* original = nullptr;
        check(
            hosihikari_endstone_hook_prepare(
                reinterpret_cast<void*>(&failures),
                reinterpret_cast<void*>(&detour_a),
                200,
                0,
                &handle,
                &original
            )
                != 0,
            "a data address is refused"
        );
        check(
            hosihikari_endstone_hook_prepare(nullptr, reinterpret_cast<void*>(&detour_a), 200, 0, &handle, &original)
                != 0,
            "a null target is refused"
        );
        check(!last_error().empty(), "the refusal carries a message");
    }

    // Prepare alone does not activate; commit does, and the chain runs by priority.
    void* handle_a = nullptr;
    void* handle_b = nullptr;
    void* handle_c = nullptr;
    {
        reset();
        void* original_a = nullptr;
        check(
            hosihikari_endstone_hook_prepare(
                reinterpret_cast<void*>(&target_add),
                reinterpret_cast<void*>(&detour_a),
                100,
                0,
                &handle_a,
                &original_a
            )
                == 0,
            "prepare succeeds"
        );
        check(original_a != nullptr && original_a != reinterpret_cast<void*>(&target_add),
            "prepare returns an original stub");
        check(call_target(1, 2) == 3 && calls == 0, "the target is untouched before commit");
        check(hosihikari_endstone_hook_commit(handle_a) == 0, "commit succeeds");
        original_for_detour_a = original_a;
        check(call_target(2, 3) == 5 && calls == 1 && orderLength == 1 && order[0] == 'a',
            "the first hook runs in place of the target");

        void* original_b = nullptr;
        check(
            hosihikari_endstone_hook_prepare(
                reinterpret_cast<void*>(&target_add),
                reinterpret_cast<void*>(&detour_b),
                300,
                0,
                &handle_b,
                &original_b
            )
                == 0
                && hosihikari_endstone_hook_commit(handle_b) == 0,
            "a lower-priority hook is appended"
        );
        original_for_detour_b = original_b;
        reset();
        check(call_target(4, 5) == 9, "the chained call still reaches the original");
        check(
            orderLength == 2 && order[0] == 'a' && order[1] == 'b',
            "hooks run in priority order"
        );

        void* original_c = nullptr;
        check(
            hosihikari_endstone_hook_prepare(
                reinterpret_cast<void*>(&target_add),
                reinterpret_cast<void*>(&detour_c),
                400,
                0,
                &handle_c,
                &original_c
            )
                == 0
                && hosihikari_endstone_hook_commit(handle_c) == 0,
            "a tail hook joins after commit"
        );
        original_for_detour_c = original_c;
        reset();
        check(call_target(5, 5) == 10 && orderLength == 3 && order[2] == 'c',
            "the tail-inserted hook is reachable");

        // Removing the middle entry keeps both remainders linked.
        check(hosihikari_endstone_hook_unhook(handle_b, 0) == 0, "the middle hook unhooks");
        reset();
        check(call_target(6, 7) == 13 && orderLength == 2 && order[1] == 'c',
            "the chain skips the removed hook");
        check(hosihikari_endstone_hook_unhook(handle_b, 0) != 0, "a second unhook is refused");
    }

    // Suspend flag and full restore.
    {
        check(hosihikari_endstone_hook_unhook(handle_a, 1) == 0, "suspend unhook succeeds");
        check(
            hosihikari_endstone_hook_unhook(handle_c, 1) == 0,
            "the last hook unhooks under suspension"
        );
        reset();
        check(call_target(7, 8) == 15 && calls == 0, "the target runs untouched after restore");

        void* handle = nullptr;
        void* original = nullptr;
        check(
            hosihikari_endstone_hook_prepare(
                reinterpret_cast<void*>(&target_add),
                reinterpret_cast<void*>(&detour_a),
                200,
                0,
                &handle,
                &original
            )
                == 0
                && hosihikari_endstone_hook_commit(handle) == 0,
            "the target re-hooks after restore"
        );
        original_for_detour_a = original;
        reset();
        check(call_target(1, 1) == 2 && calls == 1, "the re-hook works");
        check(hosihikari_endstone_hook_unhook(handle, 0) == 0, "cleanup unhook works");
    }

    // A foreign jump thunk is unwrapped before patching. (FF 25: VirtualAlloc blocks land too
    // far from the image for a rel32 E9.)
    {
        void* thunk = hosihikari::inline_hook::allocate_executable(16);
        auto* code = static_cast<std::uint8_t*>(thunk);
        code[0] = 0xFF;
        code[1] = 0x25;
        code[2] = 0;
        code[3] = 0;
        code[4] = 0;
        code[5] = 0;
        auto const destination = reinterpret_cast<std::uintptr_t>(&target_add);
        std::memcpy(code + 6, &destination, sizeof(destination));
        hosihikari::inline_hook::protect_executable(thunk, 16);

        void* handle = nullptr;
        void* original = nullptr;
        check(
            hosihikari_endstone_hook_prepare(thunk, reinterpret_cast<void*>(&detour_a), 200, 0, &handle, &original)
                == 0,
            "a jump thunk is accepted"
        );
        original_for_detour_a = original;
        check(hosihikari_endstone_hook_commit(handle) == 0, "the thunk commits");
        reset();
        check(reinterpret_cast<Fn>(thunk)(3, 4) == 7 && calls == 1, "the thunk hook runs");
        check(hosihikari_endstone_hook_unhook(handle, 0) == 0, "the thunk unhooks");
        reset();
        check(reinterpret_cast<Fn>(thunk)(3, 4) == 7 && calls == 0, "the thunk runs untouched");
    }

    // A chained thunk (rel32 jump to a FF 25 transit stub, as funchook emits when the hook is
    // out of rel32 reach) must unwrap past the transit: patching the transit would clobber the
    // pointer slot its own relocated instruction reads.
    {
        void* thunk = hosihikari::inline_hook::allocate_executable(64);
        auto* code = static_cast<std::uint8_t*>(thunk);
        std::memset(code, 0xCC, 64);
        code[0] = 0xE9;
        std::int32_t const rel = 16 - 5;
        std::memcpy(code + 1, &rel, sizeof(rel));
        code[16] = 0xFF;
        code[17] = 0x25;
        code[18] = 0;
        code[19] = 0;
        code[20] = 0;
        code[21] = 0;
        auto const destination = reinterpret_cast<std::uintptr_t>(&target_add);
        std::memcpy(code + 22, &destination, sizeof(destination));
        hosihikari::inline_hook::protect_executable(thunk, 64);

        void* handle = nullptr;
        void* original = nullptr;
        check(
            hosihikari_endstone_hook_prepare(thunk, reinterpret_cast<void*>(&detour_a), 200, 0, &handle, &original)
                == 0,
            "a chained jump thunk is accepted"
        );
        original_for_detour_a = original;
        check(hosihikari_endstone_hook_commit(handle) == 0, "the chained thunk commits");
        reset();
        check(reinterpret_cast<Fn>(thunk)(3, 4) == 7 && calls == 1, "the chained thunk hook runs");
        void* const resolved = hosihikari::inline_hook::unwrap_jump(thunk);
        check(resolved == reinterpret_cast<void*>(&target_add), "unwrap_jump skips the transit stub");
        check(hosihikari_endstone_hook_unhook(handle, 0) == 0, "the chained thunk unhooks");
        reset();
        check(reinterpret_cast<Fn>(thunk)(3, 4) == 7 && calls == 0, "the chained thunk runs untouched");
    }

    // A target whose prologue uses a RIP-relative access needs a stub allocated near it.
    {
        hosihikari::inline_hook::installation state{};
        std::string error;
        check(
            hosihikari::inline_hook::prepare_installation(
                reinterpret_cast<void*>(&target_rip),
                reinterpret_cast<void*>(&detour_a),
                state,
                "rip target",
                error
            ),
            "a rip-relative prologue relocates within range"
        );
    }

    std::printf(failures == 0 ? "PASS hook bridge\n" : "FAILED %d\n", failures);
    return failures == 0 ? 0 : 1;
}
