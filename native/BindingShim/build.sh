#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: build.sh --endstone-root <dir> --endstone-deps-root <dir> --expected-lite-include <dir> --nlohmann-include <dir> [options]

Options:
  --endstone-root <dir>           Endstone checkout containing include/endstone and src (required).
  --endstone-deps-root <dir>      Output directory of frontend/fetch-endstone-deps.sh (required).
  --expected-lite-include <dir>   Directory containing nonstd/expected.hpp (required).
  --nlohmann-include <dir>        Directory containing nlohmann/json.hpp (required).
  --output <file>                 Output shared library.
                                  Default: artifacts/native/libHosihikari.Binding.Endstone.Shim.so
  --shim-source <file>            Generated binding_table.cpp to compile.
                                  Default: generated/win-x64-server/endstone/binding_table.cpp
  --generated-include <dir>       Directory holding the generated endstone/version.h.
                                  Default: artifacts/endstone-generated/include
  --cxx <compiler>                C++ compiler. Default: g++, or the CXX environment variable.
                                  clang++ adds -stdlib=libc++ (the carrier headers need that
                                  toolchain; plain libstdc++ is missing pieces they rely on).
EOF
}

script_root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_root/../.." && pwd)"
endstone_root=""
expected_lite_include=""
nlohmann_include=""
endstone_deps_root=""
output="$repo_root/artifacts/native/libHosihikari.Binding.Endstone.Shim.so"
shim_source=""
generated_include=""
cxx="${CXX:-g++}"

while [ "$#" -gt 0 ]; do
    case "$1" in
        --endstone-root)
            endstone_root="${2:-}"
            shift 2
            ;;
        --endstone-deps-root)
            endstone_deps_root="${2:-}"
            shift 2
            ;;
        --expected-lite-include)
            expected_lite_include="${2:-}"
            shift 2
            ;;
        --nlohmann-include)
            nlohmann_include="${2:-}"
            shift 2
            ;;
        --output)
            output="${2:-}"
            shift 2
            ;;
        --shim-source)
            shim_source="${2:-}"
            shift 2
            ;;
        --generated-include)
            generated_include="${2:-}"
            shift 2
            ;;
        --cxx)
            cxx="${2:-}"
            shift 2
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ -z "$endstone_root" ] || [ -z "$endstone_deps_root" ] || [ -z "$expected_lite_include" ] || [ -z "$nlohmann_include" ]; then
    usage >&2
    exit 2
fi

# The carrier headers are written for clang with libc++, which the carrier build itself requires:
# libstdc++ lacks the global nullptr_t they use and is stricter about the hash containers.
cxx_stdlib=()
case "$(basename "$cxx")" in
    clang++*)
        cxx_stdlib=(-stdlib=libc++)
        ;;
esac

endstone_root="$(cd "$endstone_root" && pwd)"
endstone_deps_root="$(cd "$endstone_deps_root" && pwd)"
expected_lite_include="$(cd "$expected_lite_include" && pwd)"
nlohmann_include="$(cd "$nlohmann_include" && pwd)"

shim_dir="$script_root/generated/win-x64-server/endstone"
if [ -z "$shim_source" ]; then
    shim_source="$shim_dir/binding_table.cpp"
fi
source_file="$(cd "$(dirname "$shim_source")" && pwd)/$(basename "$shim_source")"
source_dir="$(dirname "$source_file")"
if [ ! -f "$source_file" ]; then
    echo "Generated BindingShim sources are missing: $source_file" >&2
    exit 1
fi

if [ ! -f "$endstone_root/include/endstone/endstone.hpp" ]; then
    echo "Endstone headers were not found under $endstone_root/include." >&2
    exit 1
fi

# The command-map access needs the core tree and its header-only dependencies.
if [ ! -f "$endstone_root/src/endstone/core/server.h" ]; then
    echo "Endstone core sources were not found under $endstone_root/src." >&2
    exit 1
fi
deps_boost="$endstone_deps_root/boost/boost_1_91_0"
deps_glm="$endstone_deps_root/glm/glm-1.0.3"
deps_gsl="$endstone_deps_root/gsl/GSL-4.2.2/include"
deps_entt="$endstone_deps_root/entt/entt-3.16.0/src"
deps_cpptrace="$endstone_deps_root/cpptrace/cpptrace-1.0.4/include"
deps_concurrentqueue="$endstone_deps_root/concurrentqueue/concurrentqueue-1.0.4"
deps_raknet="$endstone_deps_root/raknet/RakNet-1a169895a900c9fc4841c556e16514182b75faf8/Source"
for dep in "$deps_boost" "$deps_glm" "$deps_gsl" "$deps_entt" "$deps_cpptrace" "$deps_concurrentqueue" "$deps_raknet"; do
    if [ ! -d "$dep" ]; then
        echo "Endstone dependency tree is incomplete: $dep (run fetch-endstone-deps.sh)." >&2
        exit 1
    fi
done

if [ ! -f "$expected_lite_include/nonstd/expected.hpp" ]; then
    echo "expected-lite headers were not found under $expected_lite_include." >&2
    exit 1
fi

version="$(sed -n 's/.*project[[:space:]]*([[:space:]]*endstone[[:space:]]*VERSION[[:space:]]*\([0-9][0-9.]*\).*/\1/p' \
    "$endstone_root/include/CMakeLists.txt" | head -n 1)"
version="${version:-0.11.15}"
IFS='.' read -r major minor patch <<EOF
$version
EOF
major="${major:-0}"
minor="${minor:-0}"
patch="${patch:-0}"

if [ -n "$generated_include" ]; then
    generated_root="$(mkdir -p "$generated_include" && cd "$generated_include" && pwd)"
else
    generated_root="$repo_root/artifacts/endstone-generated/include"
fi
mkdir -p "$generated_root/endstone" "$(dirname "$output")"
cat > "$generated_root/endstone/version.h" <<EOF
#pragma once
#define ENDSTONE_VERSION_MAJOR $major
#define ENDSTONE_VERSION_MINOR $minor
#define ENDSTONE_VERSION_PATCH $patch
#define ENDSTONE_API_VERSION "$major.$minor"
#ifndef ENDSTONE_VERSION
#define ENDSTONE_VERSION "$version"
#endif
EOF

"$cxx" \
    -std=c++20 \
    "${cxx_stdlib[@]}" \
    -shared \
    -fPIC \
    -O2 \
    -pthread \
    -include "$script_root/linux-compat.h" \
    -I "$endstone_root/include" \
    -I "$endstone_root/include/endstone" \
    -I "$endstone_root/src" \
    -I "$generated_root" \
    -I "$source_dir" \
    -I "$expected_lite_include" \
    -I "$nlohmann_include" \
    -I "$deps_boost" \
    -I "$deps_glm" \
    -I "$deps_gsl" \
    -I "$deps_entt" \
    -I "$deps_cpptrace" \
    -I "$deps_concurrentqueue" \
    -I "$deps_raknet" \
    -DENTT_SPARSE_PAGE=2048 -DENTT_NO_MIXIN \
    "$source_file" \
    "$script_root/inline_hook.cpp" \
    "$script_root/hook_bridge.cpp" \
    "$script_root/item_meta.cpp" \
    "$script_root/container_bridge.cpp" \
    "$script_root/inventory_bridge.cpp" \
    "$script_root/block_inventory_bridge.cpp" \
    "$script_root/sign_bridge.cpp" \
    "$script_root/entity_container_bridge.cpp" \
    -o "$output" \
    -ldl

if command -v nm >/dev/null 2>&1; then
    exports="$(nm -D --defined-only "$output")"
    if ! printf '%s\n' "$exports" | grep -q 'hosihikari_get_binding_table_v1'; then
        echo "The built shim does not export hosihikari_get_binding_table_v1." >&2
        exit 1
    fi
    for symbol in hosihikari_endstone_get_server hosihikari_endstone_get_command_map hosihikari_endstone_command_executor_create hosihikari_endstone_plugin_command_adopt hosihikari_endstone_hook_prepare hosihikari_endstone_hook_commit hosihikari_endstone_hook_unhook hosihikari_endstone_hook_last_error hosihikari_endstone_module_base hosihikari_endstone_container_attach hosihikari_endstone_container_detach hosihikari_endstone_container_last_error hosihikari_endstone_inventory_attach hosihikari_endstone_inventory_detach hosihikari_endstone_inventory_last_error hosihikari_endstone_block_inventory_add hosihikari_endstone_block_inventory_remove hosihikari_endstone_block_inventory_last_error hosihikari_endstone_actor_state hosihikari_endstone_actor_state_last_error hosihikari_endstone_sign_read hosihikari_endstone_sign_write hosihikari_endstone_sign_read_decoration hosihikari_endstone_sign_write_decoration hosihikari_endstone_sign_last_error hosihikari_endstone_sign_open_packet hosihikari_endstone_sign_edit_packet hosihikari_endstone_item_frame_read hosihikari_endstone_actor_equipment_read hosihikari_endstone_entity_container_add hosihikari_endstone_entity_container_remove hosihikari_endstone_entity_container_last_error; do
        if ! printf '%s\n' "$exports" | grep -q "$symbol"; then
            echo "The built shim does not export $symbol." >&2
            exit 1
        fi
    done
fi

echo "Built $output"
