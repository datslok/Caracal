// The memory helpers LLVM's code may call even with no C library (docs/research/BACKEND_WINDOWS.md): zeroing a block
// becomes a call to `memset`, as LLVM libc's correctly rounded sine does, and copying a large struct one to `memcpy`
// or `memmove`. In the machine code library only, so a program has them only when its code calls one, and never in
// the compiler, whose C library has its own. Built freestanding, so clang never turns a loop here back into a call to
// the function it is in.

// No standard headers here: the target has no C library.
using Size = decltype(sizeof(0));
using Byte = unsigned char;

namespace {

// Whole numbers and 16 bytes read from any address, whatever the memory holds.
using TwoBytes [[gnu::may_alias, gnu::aligned(1)]] = unsigned short;
using FourBytes [[gnu::may_alias, gnu::aligned(1)]] = unsigned int;
using EightBytes [[gnu::may_alias, gnu::aligned(1)]] = unsigned long long;
using Block [[gnu::vector_size(16), gnu::may_alias, gnu::aligned(1)]] = unsigned char;

template <typename Piece>
Piece load(const Byte* from) {
    return *reinterpret_cast<const Piece*>(from);
}

template <typename Piece>
void store(Byte* to, Piece piece) {
    *reinterpret_cast<Piece*>(to) = piece;
}

// One to two pieces' worth of bytes: the first piece and the last, which may share bytes, both read before either is
// written, so the two places may overlap.
template <typename Piece>
void copyEnds(Byte* to, const Byte* from, Size count) {
    const Piece first = load<Piece>(from);
    const Piece last = load<Piece>(from + count - sizeof(Piece));
    store<Piece>(to, first);
    store<Piece>(to + count - sizeof(Piece), last);
}

void copyShort(Byte* to, const Byte* from, Size count) {
    if (count >= sizeof(EightBytes)) {
        copyEnds<EightBytes>(to, from, count);
    } else if (count >= sizeof(FourBytes)) {
        copyEnds<FourBytes>(to, from, count);
    } else if (count >= sizeof(TwoBytes)) {
        copyEnds<TwoBytes>(to, from, count);
    } else if (count == 1) {
        *to = *from;
    }
}

// Upwards, for a target below its source: a block written never covers one still to be read. The last block is read
// first, as the blocks before it may write over it.
void copyUpwards(Byte* to, const Byte* from, Size count) {
    const Block last = load<Block>(from + count - sizeof(Block));
    for (Size done = 0; done < count - sizeof(Block); done += sizeof(Block)) {
        store<Block>(to + done, load<Block>(from + done));
    }
    store<Block>(to + count - sizeof(Block), last);
}

// Downwards, for a target above its source, the first block read first.
void copyDownwards(Byte* to, const Byte* from, Size count) {
    const Block first = load<Block>(from);
    for (Size left = count; left > sizeof(Block); left -= sizeof(Block)) {
        store<Block>(to + left - sizeof(Block), load<Block>(from + left - sizeof(Block)));
    }
    store<Block>(to, first);
}

// Right however the two places overlap, so `memcpy` is too: LLVM may call it to copy a value onto itself.
[[gnu::always_inline]] inline void* copy(void* destination, const void* source, Size count) {
    auto* to = static_cast<Byte*>(destination);
    const auto* from = static_cast<const Byte*>(source);
    if (count < sizeof(Block)) {
        copyShort(to, from, count);
    } else if (to <= from) {
        copyUpwards(to, from, count);
    } else {
        copyDownwards(to, from, count);
    }
    return destination;
}

} // namespace

extern "C" void* memset(void* destination, int value, Size count) {
    auto* bytes = static_cast<Byte*>(destination);
    for (Size index = 0; index < count; ++index) {
        bytes[index] = static_cast<Byte>(value);
    }
    return destination;
}

extern "C" void* memcpy(void* destination, const void* source, Size count) {
    return copy(destination, source, count);
}

extern "C" void* memmove(void* destination, const void* source, Size count) {
    return copy(destination, source, count);
}
