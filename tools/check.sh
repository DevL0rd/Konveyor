#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
BUILD_DIR="${KONVEYOR_BUILD_DIR:-build}"
NESTED=false
COVERAGE=false
TESTS=""
STAGE=all
while (($#)); do
    case "$1" in
        --nested) NESTED=true ;;
        --coverage) COVERAGE=true ;;
        --lint-only) STAGE=lint ;;
        --tidy-only) STAGE=tidy ;;
        --xunused-only) STAGE=xunused ;;
        --tests)
            TESTS="${2:?--tests needs a ctest -R regex}"
            shift
            ;;
        *)
            echo "usage: tools/check.sh [--nested] [--coverage] [--tests <ctest -R regex> | --lint-only | --tidy-only | --xunused-only]" >&2
            exit 2
            ;;
    esac
    shift
done

step() {
    printf '\n==> %s\n' "$1"
}

if [[ -n $TESTS ]]; then
    step "configure"
    cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=ON >/dev/null
    step "build"
    cmake --build "$BUILD_DIR"
    step "tests matching $TESTS"
    ctest --test-dir "$BUILD_DIR" --output-on-failure -R "$TESTS" -j 2
    exit
fi

mapfile -t cpp_files < <(git ls-files --cached --others --exclude-standard -- 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h')

lint() {
    step "file length (at most 400 lines per file)"
    mapfile -t length_checked < <(git ls-files --cached --others --exclude-standard -- '*.cpp' '*.h' '*.py' '*.qml' '*.sh' '*.kdl' 'src/cheatsheet/konveyor-cheatsheet.in' | xargs -d '\n' ls -d 2>/dev/null)
    too_long=$(wc -l "${length_checked[@]}" | awk '$2 != "total" && $2 != "data/default-config.kdl" && $1 > 400 { print $1, $2 }')
    if [[ -n $too_long ]]; then
        echo "$too_long"
        exit 1
    fi

    scripts() {
        local file first
        while IFS= read -r file; do
            [[ -f $file && ! -L $file ]] || continue
            case $file in
            *.sh) [[ $1 == shell ]] && printf '%s\n' "$file" ;;
            *.py) [[ $1 == python ]] && printf '%s\n' "$file" ;;
            *)
                IFS= read -r first <"$file" || true
                case $first in
                '#!'*python*) [[ $1 == python ]] && printf '%s\n' "$file" ;;
                '#!'*sh*) [[ $1 == shell ]] && printf '%s\n' "$file" ;;
                esac
                ;;
            esac
        done < <(git ls-files --cached --others --exclude-standard)
        return 0
    }

    step "shellcheck"
    SHARED_STATE=(install.sh uninstall.sh extras/packaging/common.sh extras/packaging/updates.sh extras/packaging/konveyor-rebuild
        extras/packaging/dependencies.sh widgets/lib.sh widgets/install.sh widgets/uninstall.sh)
    EVAL_CHECKS=(tests/install/verify.sh)
    mapfile -t shell_files < <(scripts shell | grep -vxF -f <(printf '%s\n' "${SHARED_STATE[@]}" "${EVAL_CHECKS[@]}"))
    shellcheck "${shell_files[@]}"
    shellcheck --exclude=SC2034 "${SHARED_STATE[@]}"
    shellcheck --exclude=SC2329 "${EVAL_CHECKS[@]}"

    step "ruff"
    mapfile -t python_files < <(scripts python | grep -E '^(widgets|tools|tests)/')
    ruff check --no-cache "${python_files[@]}"

    step "clang-format"
    clang-format --dry-run --Werror "${cpp_files[@]}"

    step "typos"
    typos

    step "duplicate code (jscpd)"
    npx --yes jscpd@5 src tests tools extras widgets install.sh uninstall.sh
}

if [[ $STAGE == all || $STAGE == lint ]]; then
    lint
fi
[[ $STAGE == lint ]] && exit 0

if [[ $STAGE == tidy || $STAGE == xunused ]]; then
    CLANG_BUILD_DIR="${KONVEYOR_COVERAGE_BUILD_DIR:-build-coverage}"
    tools/coverage.sh --build-only
elif $COVERAGE; then
    CLANG_BUILD_DIR="${KONVEYOR_COVERAGE_BUILD_DIR:-build-coverage}"
    step "build and test with coverage"
    if $NESTED; then
        tools/coverage.sh --nested
    else
        tools/coverage.sh
    fi
else
    step "configure"
    cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=ON >/dev/null

    step "build"
    cmake --build "$BUILD_DIR"

    step "unit tests"
    ctest --test-dir "$BUILD_DIR" --output-on-failure -L unit -j "$(nproc)"

    if $NESTED; then
        step "nested KWin tests"
        ctest --test-dir "$BUILD_DIR" --output-on-failure -L nested -j 2
    fi

    step "clang build (compile database for clang-tidy)"
    CLANG_BUILD_DIR="${BUILD_DIR}-clang"
    cmake -S . -B "$CLANG_BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=ON >/dev/null
    cmake --build "$CLANG_BUILD_DIR"
fi

if [[ $STAGE == all || $STAGE == tidy ]]; then
    step "clang-tidy (complexity, bugprone, performance)"
    mapfile -t tidy_files < <(printf '%s\n' "${cpp_files[@]}" | grep -E '^src/.*\.cpp$')
    run-clang-tidy -quiet -p "$CLANG_BUILD_DIR" "${tidy_files[@]}"
fi

if [[ $STAGE == all || $STAGE == xunused ]]; then
    step "unused functions (xunused)"
    command -v xunused >/dev/null || { echo "xunused is not installed: https://github.com/mgehre/xunused"; exit 1; }
    mapfile -t all_sources < <(git ls-files --cached --others --exclude-standard -- 'src/*.cpp' 'tests/*.cpp')
    mapfile -t src_sources < <(git ls-files --cached --others --exclude-standard -- 'src/*.cpp')
    production_db="$CLANG_BUILD_DIR/xunused-production"
    mkdir -p "$production_db"
    python3 tools/xunused_production_db.py "$CLANG_BUILD_DIR/compile_commands.json" "$production_db/compile_commands.json" "$PWD" "$(realpath "$CLANG_BUILD_DIR")"
    resource_dir=$(clang -print-resource-dir)
    xunused_status=0
    production_output=$(xunused -p "$production_db" --extra-arg=-resource-dir="$resource_dir" "${src_sources[@]}" 2>&1) || xunused_status=$?
    test_output=$(xunused -p "$CLANG_BUILD_DIR" --extra-arg=-resource-dir="$resource_dir" "${all_sources[@]}" 2>&1) || xunused_status=$?
    unused=$({
        grep -E "warning: Function|Failed to run" <<<"$production_output"
        grep -E "warning: Function|Failed to run" <<<"$test_output" | grep -F "$PWD/tests/"
    } || true)
    if [[ -n $unused || $xunused_status -ne 0 ]]; then
        echo "${unused:-$production_output$test_output}"
        exit 1
    fi
fi

printf '\nAll checks passed.\n'
