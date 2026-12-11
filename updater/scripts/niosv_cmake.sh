#!/usr/bin/env bash
# The Nios V application generator exposes defines and includes but no compiler
# or linker flags. Add size optimisation and section garbage collection without
# editing its generated CMakeLists.txt.
set -euo pipefail

args=()
for arg in "$@"; do
    case "$arg" in
        -DCMAKE_C_FLAGS=*)
            args+=("${arg} -Os -ffunction-sections -fdata-sections")
            ;;
        *)
            args+=("$arg")
            ;;
    esac
done
args+=("-DCMAKE_EXE_LINKER_FLAGS=-Wl,--gc-sections")
exec cmake "${args[@]}"
