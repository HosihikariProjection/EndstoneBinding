# Endstone BindingShim

The native side of the Endstone binding: it includes the Endstone public headers, plus the core server header for the command map, and projects eligible declarations into the C ABI described in PJ-0015.

## Target

- Windows x64 with clang-cl, C++20, the MSVC STL, and `/MD`; Linux x64 with g++/clang++ and C++20.
- The Endstone public API is reached through host-provided virtual interfaces and the `endstone::detail::getServer()` bootstrap; the shim does not link `endstone_core`.
- The command surface also includes `endstone/core/server.h` (parsed with `#define private public`) to read the server's private `command_map_`. That pulls a set of header-only dependencies the public API never names, which `frontend/fetch-endstone-deps.sh` pins in the generator checkout. Four of the core header's namespace-scope globals are declared by headers but defined (not exported) in the runtime, so the shim defines the constructors itself to close the link.
- The C ABI is a versioned function table returned by `hosihikari_get_binding_table_v1()`. Failures are reported through `hosihikari_get_last_error()`.
- `hosihikari_endstone_get_server()` exposes the host `Server&` as a `void*` handle for the managed bootstrap.
- `hosihikari_endstone_get_command_map()` exposes the host `CommandMap`; `hosihikari_endstone_command_executor_create()` builds a `CommandExecutor` over a managed trampoline; `hosihikari_endstone_plugin_command_adopt()` takes an owned `PluginCommand` over as a shared `Command`.
- `block_inventory_bridge.{h,cpp}` adds the block container inventory exports: `hosihikari_endstone_block_inventory_add()`, `hosihikari_endstone_block_inventory_remove()` and `hosihikari_endstone_block_inventory_last_error()`. Each takes a UTF-8 world name and item identifier, block coordinates, and an amount, writes the actual changed count, and returns a status (`0` ok, `1` invalid argument or air, `2` unknown world, `3` not a container, `4` unknown item, `5` wrong thread, `6` internal error). The dimension is resolved through Endstone's `Level::getDimension` (case-insensitive `Overworld`/`Nether`/`TheEnd`), the block entity through `BlockSource::getBlockEntity`, and the container through `VanillaBlockActor`'s main component using the 26.60.14 header supplement (`DataDrivenBlockActor` and blocks without a container report `3`). Item identifiers are resolved through the Endstone item registry and matched by canonical type; add tops up matching plain stacks then fills empty slots up to the smaller of the item and container max stack sizes, and remove takes from matching stacks and clears a slot when emptied. Stacks are built in a zeroed 152-byte `ItemStack` buffer carrying a live container stack's vtable and initialized by virtual `reinit(string_view, count, aux)`; changes go through `Container::setItemWithForceBalance` (with `removeItem` first on removal) followed by `setContainerChanged`. Mutations must run on the server thread, do not raise player container transaction events, and set `last_error` on failure.
- The fixed hook bridge exports live beside the generated table: `hosihikari_endstone_hook_prepare()`, `hosihikari_endstone_hook_commit()`, `hosihikari_endstone_hook_unhook()`, `hosihikari_endstone_hook_last_error()` and `hosihikari_endstone_module_base()`. They expose a raw-address x86-64 detour engine (instruction decoding, prologue relocation, a 12-byte absolute entry patch, priority-ordered chains with atomic slot stubs, prepare-then-commit, and restore when the chain empties). Windows suspends other threads while patching (re-reading RIP until outside the patch window); Linux writes unsuspended. Targets are raw addresses resolved against the carrier build; the shim does not resolve BDS symbols or offsets and does not coordinate with Endstone's own internal funchook detours.
- `entity_container_bridge.{h,cpp}` adds entity container reads: `hosihikari_endstone_item_frame_read()`, `hosihikari_endstone_actor_equipment_read()` and `hosihikari_endstone_entity_container_last_error()` (status `0` ok, `1` invalid argument, out-of-range slot or small buffer, `2` unknown world, `3` not an item frame or actor/equipment missing, `5` wrong thread, `6` internal error). Both must run on the server thread and borrow their inputs and returned strings. `item_frame_read` resolves the world through `Level::getDimension`, the block source through `EndstoneBlock`, and the block entity through `BlockSource::getBlockEntity`; only `BlockActorType::ItemFrame` (17) and `GlowItemFrame` (47) are accepted. It reads `ItemFrameBlockActor::mItem` through the 26.60.14 header supplement prefix: `sizeof(VanillaBlockActor) == 248`, `ClockSpriteCalculator` 12 bytes, padding to the 8-byte `CompassSpriteCalculator` boundary (`+264`), two `CompassSpriteCalculator` fields (64 bytes), the bool, then alignment to 8 = offset 336 (Windows static assertions); the item is read as `ItemStackBase` (`valid_deprecated_`, `count_`, `item_`, `block_`) and named like the container bridge. `actor_equipment_read` takes an Endstone public `endstone::Actor*` (the same argument as `hosihikari_endstone_actor_state`), resolves the actor handle to `EntityContext`, and reads `ActorEquipmentComponent`'s armor/hand `SimpleContainer`s after a `getContainerSize()` bound check. Slots use the CoreProtect armor-stand order: 0 feet, 1 legs, 2 chest, 3 head (`ArmorSlot` Feet/Legs/Torso/Head = 3/2/1/0), 4 mainhand, 5 offhand (`HandSlot` 0/1). A missing equipment component is `3`; a null sub-container, out-of-range container slot or empty stack is the empty item. Both outputs write a NUL-terminated UTF-8 item identifier to `out_type` and total bytes including the NUL to `*length` (1 for an empty item), with the stack count in `*out_amount` (0 for empty); `out_type == null && capacity == 0` queries without writing and still fills both outputs. Item frames are block actors, not entities; actor equipment changes must be read on the server thread after the inventory transaction or command applies. The shim README records the fixed layout checks; runtime smoke covers empty item/glow frames and all six armor-stand slots.
- `container_bridge.{h,cpp}` adds the container transaction source: `hosihikari_endstone_container_attach()`, `hosihikari_endstone_container_detach()` and `hosihikari_endstone_container_last_error()` over a single detour on `InventoryTransaction::executeFull` (RVA 77385376 win / 211691360 linux from Endstone 0.11.16's symbol table). Endstone already funchook-hooks that function; the detour engine unwraps the foreign jump and chains in front of Endstone's replacement, so the shim's callback runs after the original transaction completed with `NoError`. The callback receives one event per net stack change on a container-side source (`HosihikariContainerEvent`, version 2, 120 bytes): player pointer and borrowed UTF-8 name/xuid/world views, container id and legacy container type, changed item type/count, direction (added = 0, removed = 1), the source action's slot (`-1` when unknown) and the container block coordinates when readable. Coordinates and container type come from the player's open `ContainerManagerModel` (`ContainerScreenContext` owner position), read through the 26.60.14 header supplement layout and only trusted after the manager's player back-pointer and screen-context player pointer both match the transaction's player; otherwise the event fires with `has_block = 0` and 0,0,0. BDS 1.26.65 places 16 bytes (a vtable pointer among them) before `InventoryTransaction`'s action map, so the bridge reads the map at `+0x10` instead of the offset in Endstone's header. Setting `HOSIHIKARI_CONTAINER_TRACE=1` appends per-transaction diagnostics to `container_trace.log` in the working directory. Single owner and drain-on-detach match the Bedrock bridge.

## Layout

```
generated/
  win-x64-server/endstone/binding_table.h    versioned table declaration
  win-x64-server/endstone/binding_table.cpp  extern "C" implementations
inline_hook.h/.cpp                           prologue decoder, trampoline and code patching
hook_bridge.h/.cpp                           priority chains and the fixed hook exports
container_bridge.h/.cpp                      container transaction detour and fixed exports
block_inventory_bridge.h/.cpp                block container inventory fixed exports
sign_bridge.h/.cpp                           actor state, sign text and packet fixed exports
entity_container_bridge.h/.cpp               item frame and actor equipment fixed exports
hook_tests.cpp                               standalone native harness for the hook engine
build.ps1                                    clang-cl build against the Endstone headers
build.sh                                     g++/clang++ build for Linux
```

`build.ps1 -TestHookBridge` builds and runs `hook_tests.exe` (no Endstone headers or server needed). `build.sh` compiles the same hook sources into the Linux shim and checks all fixed exports.

The committed `generated/win-x64-server/endstone` sources are produced by `HosihikariProjection/BindingGenerator` with `--virtual-dispatch`; `scripts/regenerate.ps1` and `scripts/verify_generated.py` maintain that integration. The `linux-x64-server` configuration is generated from the Endstone headers on Linux at CI time and is not committed.

## Linux build

The CI `linux-shim` job builds the libTooling frontend, generates `linux-x64-server` IR from Endstone `v0.11.16`, emits the Interop and shim from that IR, compares the emitted Interop with the committed Windows-IR output, and compiles the shim.

`build.sh` compiles a generated `binding_table.cpp` against an Endstone checkout, the pinned core-header dependency tree, and the expected-lite/nlohmann_json headers. It generates `artifacts/endstone-generated/include/endstone/version.h` from the Endstone `include/CMakeLists.txt`, links a position-independent shared library, and checks the exported entry points.

```shell
Binding.Generator/frontend/fetch-endstone-deps.sh artifacts/endstone-deps

./native/BindingShim/build.sh \
  --endstone-root /path/to/endstone \
  --endstone-deps-root artifacts/endstone-deps \
  --expected-lite-include /path/to/expected-lite/include \
  --nlohmann-include /path/to/json/include \
  --generated-include /path/to/endstone-generated/include \
  --shim-source /path/to/emitted-linux/shim/linux-x64-server/endstone/binding_table.cpp
```

`--shim-source` and `--generated-include` default to the committed Windows configuration. The Windows and Linux shims expose the same versioned table and identical Interop surface.

## Status

The committed table has 2,441 functions. Inline members, virtual interfaces, eligible template instances, inline/constexpr static fields, assignment operators on non-template classes, base/derived cast helpers, director factories for eligible callback interfaces, optional parameters/results, vector parameters/results, shared-pointer results, expected results, variant values, and unordered_map parameters/results are projected; non-virtual out-of-line members and unsupported types remain Interop stubs with reasoned messages. The shim builds against the Endstone headers and is loaded by a CLR host in the server process. The command-map accessor, executor factory and plugin-command adoption are fixed exports outside the versioned table.
