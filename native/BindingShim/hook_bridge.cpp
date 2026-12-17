#include "hook_bridge.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include "inline_hook.h"

using hosihikari::abi::lastError;
using hosihikari::abi::setLastError;

namespace {

struct hs_target;

// One prepared or installed detour. `stub` is its callable "original": a slot stub that jumps to
// the next chain entry (or the trampoline). Node memory dies on removal; the stub it points at
// is executable allocation that lives for the process.
struct hs_node {
    hs_target* owner;
    void*      detour;
    std::uint8_t* stub;
    int        priority;
    bool       suspend;
    bool       active;
};

struct hs_target {
    void*                                 target;  // resolved (unwrapped)
    hosihikari::inline_hook::installation state;
    std::uint8_t*                         head;  // stub to the first node, or the trampoline
    std::vector<std::unique_ptr<hs_node>> chain;
    bool                                  patched;
};

std::mutex g_gate;
std::unordered_map<void*, std::unique_ptr<hs_target>> g_targets;

std::uint8_t* make_stub(void* destination)
{
    constexpr std::size_t stub_size = 16;
    auto* stub = static_cast<std::uint8_t*>(hosihikari::inline_hook::allocate_executable(stub_size));
    if (stub == nullptr) {
        return nullptr;
    }
    // FF 25 02 00 00 00   jmp qword ptr [rip+2]
    // 90 90               padding, so the slot sits 8-aligned
    // <qword slot>
    std::memset(stub, 0x90, stub_size);
    stub[0] = 0xFF;
    stub[1] = 0x25;
    stub[2] = 0x02;
    stub[3] = 0x00;
    stub[4] = 0x00;
    stub[5] = 0x00;
    new (stub + 8) std::atomic<void*>(destination);
    if (!hosihikari::inline_hook::protect_executable_writable(stub, stub_size)) {
        return nullptr;
    }
    return stub;
}

void* load_slot(std::uint8_t* stub)
{
    return reinterpret_cast<std::atomic<void*>*>(stub + 8)->load(std::memory_order_acquire);
}

void store_slot(std::uint8_t* stub, void* value)
{
    reinterpret_cast<std::atomic<void*>*>(stub + 8)->store(value, std::memory_order_release);
}

std::size_t index_of(hs_target const& entry, hs_node const* node)
{
    for (std::size_t index = 0; index < entry.chain.size(); ++index) {
        if (entry.chain[index].get() == node) {
            return index;
        }
    }
    return entry.chain.size();
}

// The thing that currently jumps to `node`: the head stub for the first node, else the previous
// node's stub.
std::uint8_t* predecessor_of(hs_target const& entry, std::size_t index)
{
    return index == 0 ? entry.head : entry.chain[index - 1]->stub;
}

}  // namespace

extern "C" {

int hosihikari_endstone_hook_prepare(
    void*  target,
    void*  detour,
    int    priority,
    int    suspend_threads,
    void** handle,
    void** original
) noexcept
{
    if (target == nullptr || detour == nullptr || handle == nullptr || original == nullptr) {
        setLastError("a hook argument is null");
        return -1;
    }
    try {
        std::lock_guard const lock(g_gate);
        auto const found = g_targets.find(target);
        hs_target* entry = nullptr;
        std::unique_ptr<hs_target> fresh;
        if (found == g_targets.end()) {
            fresh = std::make_unique<hs_target>();
            std::string error;
            if (!hosihikari::inline_hook::prepare_installation(
                    target,
                    detour,
                    fresh->state,
                    "hook target",
                    error
                )) {
                setLastError(error.c_str());
                return -2;
            }
            fresh->target = fresh->state.target;
            fresh->head = make_stub(fresh->state.trampoline);
            if (fresh->head == nullptr) {
                setLastError("stub allocation failed");
                return -3;
            }
            fresh->patched = false;
            entry = fresh.get();
        } else {
            entry = found->second.get();
        }

        auto const position = static_cast<std::size_t>(std::lower_bound(
            entry->chain.begin(),
            entry->chain.end(),
            priority,
            [](std::unique_ptr<hs_node> const& node, int value) {
                return node->priority < value;
            }
        ) - entry->chain.begin());
        void* const successor =
            position < entry->chain.size() ? entry->chain[position]->detour
                                           : entry->state.trampoline;

        auto node = std::make_unique<hs_node>();
        node->owner = entry;
        node->detour = detour;
        node->priority = priority;
        node->suspend = suspend_threads != 0;
        node->active = false;
        node->stub = make_stub(successor);
        if (node->stub == nullptr) {
            setLastError("stub allocation failed");
            return -3;
        }

        auto* const raw = node.get();
        entry->chain.insert(entry->chain.begin() + position, std::move(node));
        if (fresh != nullptr) {
            g_targets.emplace(target, std::move(fresh));
        }
        *handle = raw;
        *original = raw->stub;
        return 0;
    } catch (...) {
        setLastError("unknown native exception");
        return -1;
    }
}

int hosihikari_endstone_hook_commit(void* handle) noexcept
{
    if (handle == nullptr) {
        setLastError("hook handle is null");
        return -1;
    }
    try {
        std::lock_guard const lock(g_gate);
        auto* const node = static_cast<hs_node*>(handle);
        if (node->active) {
            return 0;
        }
        auto* const entry = node->owner;
        auto const index = index_of(*entry, node);
        if (index == entry->chain.size()) {
            setLastError("hook handle is unknown");
            return -2;
        }

        auto* const predecessor = predecessor_of(*entry, index);
        store_slot(predecessor, node->detour);
        if (index == 0 && !entry->patched) {
            if (!hosihikari::inline_hook::commit_patch(entry->state, node->suspend)) {
                setLastError("patch write failed");
                store_slot(predecessor, entry->state.trampoline);
                return -3;
            }
            entry->patched = true;
        }
        node->active = true;
        return 0;
    } catch (...) {
        setLastError("unknown native exception");
        return -1;
    }
}

int hosihikari_endstone_hook_unhook(void* handle, int suspend_threads) noexcept
{
    if (handle == nullptr) {
        setLastError("hook handle is null");
        return -1;
    }
    try {
        std::lock_guard const lock(g_gate);
        auto* const node = static_cast<hs_node*>(handle);
        auto* const entry = node->owner;
        auto const index = index_of(*entry, node);
        if (index == entry->chain.size()) {
            setLastError("hook handle is unknown");
            return -2;
        }

        if (node->active) {
            auto* const predecessor = predecessor_of(*entry, index);
            store_slot(predecessor, node->stub);
            if (index == 0 && entry->chain.size() == 1) {
                if (!hosihikari::inline_hook::write_code(
                        entry->state.target,
                        entry->state.saved,
                        entry->state.covered,
                        suspend_threads != 0
                    )) {
                    setLastError("patch restore failed");
                    return -3;
                }
                entry->patched = false;
                store_slot(entry->head, entry->state.trampoline);
            }
        }

        entry->chain.erase(entry->chain.begin() + index);
        return 0;
    } catch (...) {
        setLastError("unknown native exception");
        return -1;
    }
}

const char* hosihikari_endstone_hook_last_error() noexcept { return lastError(); }

void* hosihikari_endstone_module_base() noexcept
{
    return reinterpret_cast<void*>(hosihikari::inline_hook::module_base());
}

}  // extern "C"
