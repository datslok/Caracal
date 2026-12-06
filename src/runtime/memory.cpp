// The memory helpers LLVM's code may call even with no C library: zeroing a block becomes a call to `memset`
// (docs/research/BACKEND_WINDOWS.md), as LLVM libc's correctly rounded sine does. In the machine code library only,
// so a program has it only when its code calls it, and never in the compiler, whose C library has its own.

// No standard headers here: the target has no C library.
using Size = decltype(sizeof(0));

// Built freestanding, so clang never turns this loop back into a call to itself.
extern "C" void* memset(void* destination, int value, Size count) {
    auto* bytes = static_cast<unsigned char*>(destination);
    for (Size index = 0; index < count; ++index) {
        bytes[index] = static_cast<unsigned char>(value);
    }
    return destination;
}
