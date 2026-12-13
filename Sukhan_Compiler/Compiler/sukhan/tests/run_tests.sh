#!/usr/bin/env bash
# ============================================================================
#  run_tests.sh - regression tests for sukhanc
#
#  1. Every program in examples/ is compiled twice (optimized and -O0), run,
#     and its output compared with tests/expected/<name>.out. Both builds must
#     print exactly the expected text, which also shows that the optimizer
#     does not change what a program does.
#  2. Every program in tests/errors/ must FAIL to compile, and the error
#     messages must match tests/expected/errors/<name>.err.
#
#  Usage: bash tests/run_tests.sh      (or: make test)
# ============================================================================
cd "$(dirname "$0")/.."
COMPILER=./sukhanc
OUT=tests/out
mkdir -p "$OUT"
pass=0
fail=0

check() {  # check <description> <expected file> <actual file>
    if diff -q "$2" "$3" > /dev/null; then
        pass=$((pass + 1)); printf "  PASS  %s\n" "$1"
    else
        fail=$((fail + 1)); printf "  FAIL  %s\n" "$1"; diff "$2" "$3" | head -10
    fi
}

echo "== Example programs =="
for src in examples/*.skn; do
    name=$(basename "$src" .skn)
    input=/dev/null
    [ -f "tests/input/$name.txt" ] && input="tests/input/$name.txt"
    for mode in opt O0; do
        flag=""; [ "$mode" = O0 ] && flag="-O0"
        if $COMPILER "$src" $flag -o "$OUT/$name.$mode" 2> "$OUT/$name.$mode.log"; then
            "$OUT/$name.$mode" < "$input" > "$OUT/$name.$mode.out"
            check "$name ($mode)" "tests/expected/$name.out" "$OUT/$name.$mode.out"
        else
            fail=$((fail + 1)); printf "  FAIL  %s (%s): did not compile\n" "$name" "$mode"
            cat "$OUT/$name.$mode.log"
        fi
    done
done

echo "== Programs that must be rejected =="
for src in tests/errors/*.skn; do
    name=$(basename "$src" .skn)
    if $COMPILER "$src" -S -o "$OUT/$name" 2> "$OUT/$name.err"; then
        fail=$((fail + 1)); printf "  FAIL  %s: compiled but should not\n" "$name"
    else
        check "$name" "tests/expected/errors/$name.err" "$OUT/$name.err"
    fi
done

echo
echo "passed: $pass   failed: $fail"
[ "$fail" -eq 0 ]
