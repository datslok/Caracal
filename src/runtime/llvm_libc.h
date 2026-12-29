#pragma once

/*
 * LLVM libc's correctly rounded maths, as headers under a namespace of our own, so LLVM neither rewrites nor folds
 * them as the C library's (docs/design/powers.md, docs/design/building.md). The one place its settings live.
 * Fetched at configure time, pinned to one commit (tools/fetch_llvm_libc.py); everything else in the
 * runtime stays free of outside includes.
 */

// A namespace of its own where FMA is on: two files' inline functions of one name become one in the program, and the
// one with FMA would then run on processors without it.
#ifdef __FMA__
#define LIBC_NAMESPACE caracal_llvm_libc_fused
#else
#define LIBC_NAMESPACE caracal_llvm_libc
#endif

// LLVM libc's own error numbers and macros rather than the system's: there is no system C library freestanding.
#define LIBC_FULL_BUILD

// No errno and no floating-point exception flags: a Caracal program reads neither, and freestanding has no errno.
#define LIBC_ERRNO_MODE LIBC_ERRNO_MODE_UNDEFINED
#define LIBC_MATH (LIBC_MATH_NO_ERRNO | LIBC_MATH_NO_EXCEPT)

// In angle brackets: outside code, found on the system include path (src/runtime/CMakeLists.txt).
#include <src/__support/math/cos.h>
#include <src/__support/math/cosf.h>
#include <src/__support/math/pow.h>
#include <src/__support/math/powf.h>
#include <src/__support/math/sin.h>
#include <src/__support/math/sinf.h>
