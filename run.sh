#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")" && pwd)
build="$root/build/run"
compiler="$root/high-level-compiler"
bin="$build/vm/bin"

usage() {
    echo "Usage: $0 [--gm1 | --gm2] [source.txt ...]"
    echo "  --gm1   Build one source file as GM1"
    echo "  --gm2   Compile and link one or more sources as GM2 (default)"
    echo "Default source: high-level-compiler/examples/factorial.txt"
}

mode=
sources=()
for arg in "$@"; do
    case "$arg" in
        -h|--help) usage; exit 0 ;;
        --gm1|--gm2)
            if [[ -n "$mode" && "$mode" != "$arg" ]]; then
                echo "Choose either --gm1 or --gm2" >&2
                exit 1
            fi
            mode=$arg ;;
        -*) echo "Unknown option: $arg" >&2; usage >&2; exit 1 ;;
        *) sources+=("$arg") ;;
    esac
done
mode=${mode:-"--gm2"}
if (( !${#sources[@]} )); then sources+=("$compiler/examples/factorial.txt"); fi
if [[ "$mode" == --gm1 && ${#sources[@]} -ne 1 ]]; then
    echo "Multiple inputs require --gm2" >&2
    exit 1
fi

assembly=("$build/program.gasm")
for ((i=1; i<${#sources[@]}; i++)); do
    assembly+=("$build/program.$i.gasm")
done
for src in "${sources[@]}"; do
    if [[ ! -f "$src" || ! -r "$src" ]]; then
        echo "Cannot read source file: $src" >&2
        exit 1
    fi
    for output in "${assembly[@]}" "$build"/{program.gm,compiler.log,vm.log}; do
        if [[ "$src" -ef "$output" ]]; then
            echo "Source file conflicts with build output: $output" >&2
            exit 1
        fi
    done
done

mkdir -p "$build"
build_tools() {
    local source_dir=$1 target_dir=$2
    shift 2
    if ! cmake -S "$source_dir" -B "$target_dir" -DBUILD_TESTING=OFF >"$target_dir.log" 2>&1 ||
       ! cmake --build "$target_dir" --parallel 4 --target "$@" >>"$target_dir.log" 2>&1; then
        cat "$target_dir.log" >&2
        exit 1
    fi
}

build_tools "$compiler" "$build/compiler" GenericCompiler
build_tools "$root" "$build/vm" gasm gme

trap 'echo "Failed at: $BASH_COMMAND" >&2' ERR
for i in "${!sources[@]}"; do
    "$build/compiler/GenericCompiler" "${sources[i]}" -o "${assembly[i]}"
done
"$bin/gasm" "$mode" "${assembly[@]}" -o "$build/program.gm"
"$bin/gme" "$build/program.gm"
