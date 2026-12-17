// General hook bridge over the Endstone shim: priority-ordered detour chains. The entry patch
// always targets a head stub; chain links are 8-byte slots so a later hook is reachable and
// removal never rewrites the target while the chain is non-empty.
#pragma once

#include <cstdint>

#include "hosihikari_abi.h"

extern "C" {

HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_hook_prepare(
    void*  target,
    void*  detour,
    int    priority,
    int    suspend_threads,
    void** handle,
    void** original
) noexcept;

HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_hook_commit(void* handle) noexcept;

HOSIHIKARI_SHIM_EXPORT int hosihikari_endstone_hook_unhook(void* handle, int suspend_threads) noexcept;

HOSIHIKARI_SHIM_EXPORT const char* hosihikari_endstone_hook_last_error() noexcept;

HOSIHIKARI_SHIM_EXPORT void* hosihikari_endstone_module_base() noexcept;

}  // extern "C"
