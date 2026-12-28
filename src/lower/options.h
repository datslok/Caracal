#pragma once

#include "base/settings.h"

namespace lower {

// lower's own settings, joined into pipeline::Settings (rule 5).
struct Options {
    // Stack kept back, at the program's start, for printing a stack overflow's error and call stack (Windows' stack
    // guarantee, docs/design/errors.md). The printer needs about 2 KB; a test checks it fits in half of this.
    int stackOverflowRoomKilobytes = 32;
    // A tuple or struct past either is passed by its address and copied in one go; up to them, as its numbers. Both
    // measured (docs/architecture/large-structs.md).
    int largestValueBytes = 32;
    int largestValueNumbers = 8;
    // The heap's checks: each block recorded, freed blocks poisoned, and the leak report (docs/design/heap.md). On
    // for caracal run and caracal test, off for caracal build (the user's choice), before any --set.
    bool checkedHeap = true;
    // With checkedHeap, each block also keeps the calls that made it, for the leak report: about 300 ns a block, so
    // off unless asked for (the user's choice, docs/design/heap.md).
    bool leakStacks = false;
    // Frees each list after its last use (docs/design/memory.md). Off, every list leaks, which is how the leak
    // report's tests get something to report.
    bool freeLists = true;
    // Off, a program's windows are made and drawn in but never shown, so a test puts nothing on the user's screen.
    bool showWindows = true;
    // Frames after which each window closes by itself, so a test can run a game to its end; 0 for never.
    int windowFrames = 0;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace lower
