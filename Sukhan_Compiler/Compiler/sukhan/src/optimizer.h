// ============================================================================
//  optimizer.h  -  Machine-independent optimizations on three-address code.
//
//  Passes (repeated until nothing changes):
//
//   1. Constant folding        t1 = 2 * 3         ->  t1 = 6
//   2. Constant propagation    x = 6 ; t2 = x + 1 ->  t2 = 6 + 1 -> t2 = 7
//   3. Algebraic simplification  x + 0, x * 1, x - 0, x / 1 -> x ;  x * 0 -> 0
//   4. Copy propagation        t3 = y ; t4 = t3 + 1  ->  t4 = y + 1
//   5. Constant conditions     ifFalse 1 goto L  -> removed ;
//                              ifFalse 0 goto L  -> goto L
//   6. Dead code elimination   assignments whose result is never read
//   7. Temporary coalescing    t5 = a + b ; x = t5  ->  x = a + b
//   8. Unreachable code        instructions after goto/return up to the next label
//   9. Jump cleanup            jump threading (a jump to "L: goto M" goes
//                              straight to M), "goto L" right before "L:",
//                              and labels nobody jumps to
//
//  Passes 1-5 are LOCAL: they work inside one basic block (a straight run of
//  instructions with no labels inside and no jumps except at the end). At a
//  label, control may arrive from somewhere else, so all knowledge about
//  variable values is forgotten there. This keeps the passes simple and safe
//  without a full data-flow analysis.
// ============================================================================
#ifndef SUKHAN_OPTIMIZER_H
#define SUKHAN_OPTIMIZER_H

#include <ostream>
#include "tac.h"

struct OptStats {
    int constantsFolded = 0;
    int constantsPropagated = 0;
    int algebraicSimplified = 0;
    int copiesPropagated = 0;
    int branchesResolved = 0;
    int deadRemoved = 0;
    int tempsCoalesced = 0;
    int unreachableRemoved = 0;
    int jumpsRemoved = 0;
    int instrBefore = 0;
    int instrAfter = 0;

    void print(std::ostream& out) const;
};

OptStats optimize(TacProgram& prog);

#endif
