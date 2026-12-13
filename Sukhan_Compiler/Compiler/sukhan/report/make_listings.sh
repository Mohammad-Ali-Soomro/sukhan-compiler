#!/usr/bin/env bash
# Regenerates every compiler output shown in the report (report/listings/).
# Run from anywhere after `make`; then rebuild the PDF with:
#   cd report && xelatex report.tex && xelatex report.tex
set -e
cd "$(dirname "$0")"
C=../sukhanc
L=listings
T=$(mktemp -d)
strip() { grep -v '^=* Phase' | cat -s | sed '/./,$!d'; }   # drop phase banners and leading blank lines

# Phase 1
$C samples/square_sum.skn --tokens -S -o $T/a 2>/dev/null | strip > $L/tokens.txt
$C ../tests/errors/lex_bad_char.skn -S -o $T/a 2> $L/lex_error.txt || true
# Phase 2
$C samples/square_sum.skn --ast -S -o $T/a 2>/dev/null | strip > $L/ast.txt
$C ../tests/errors/syntax_missing_semicolon.skn -S -o $T/a 2> $L/syntax_error.txt || true
# Phase 3
$C ../examples/04_classes.skn --sem -S -o $T/a 2>/dev/null | strip > $L/symbols.txt
$C ../tests/errors/sem_classes.skn -S -o $T/a 2> $L/sem_error1.txt || true
$C ../tests/errors/sem_functions.skn -S -o $T/a 2> $L/sem_error2.txt || true
$C ../tests/errors/sem_types.skn -S -o $T/a 2> $L/sem_error3.txt || true
$C ../tests/errors/sem_scope.skn -S -o $T/a 2> $L/sem_error4.txt || true
# Phase 4
$C samples/loop.skn --tac -S -o $T/a 2>/dev/null | strip > $L/tac_loop.txt
$C ../examples/04_classes.skn --tac -S -o $T/a 2>/dev/null | strip | sed -n '/function Point::move/,/end Point::move/p' > $L/tac_method.txt
$C ../examples/04_classes.skn --tac -S -o $T/a 2>/dev/null | strip | sed -n '/^function main/,/end main/p' | head -22 > $L/tac_main_classes.txt
# Phase 5
$C ../examples/06_optimization.skn --tac -S -o $T/a 2>/dev/null | strip > $L/opt_before.txt
$C ../examples/06_optimization.skn --opt -S -o $T/a 2>/dev/null | strip > $L/opt_after.txt
$C samples/loop.skn --opt -S -o $T/a 2>/dev/null | strip | sed -n '/function sumValid/,/end sumValid/p' > $L/opt_loop.txt
# Phase 6
$C samples/square_sum.skn -S -o $T/sq 2>/dev/null
sed -n '/^sk_square:/,/size sk_square/p' $T/sq.s > $L/asm_square.txt
sed -n '/^main:/,/size main/p' $T/sq.s > $L/asm_main.txt
sed -n '1,/\.text/p' $T/sq.s > $L/asm_data.txt
$C samples/square_sum.skn -o $T/sq 2>/dev/null; $T/sq > $L/run_square.txt
# Runs of all examples
: > $L/run_examples.txt
for f in ../examples/0[1-8]*.skn; do
  n=$(basename $f)
  $C $f -o $T/ex 2>/dev/null
  { echo "\$ ./sukhanc examples/$n --run"; $T/ex; echo; } >> $L/run_examples.txt
done
{ echo '$ printf "4\n10 20 30 41\n" | ./sukhanc examples/09_input.skn --run'
  $C ../examples/09_input.skn -o $T/ex 2>/dev/null; printf "4\n10 20 30 41\n" | $T/ex; } >> $L/run_examples.txt
# Tests
(cd .. && make -s test) > $L/tests.txt 2>&1 || true
rm -rf $T
echo "listings regenerated"
