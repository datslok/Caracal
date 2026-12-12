#include "runtime/allocator.h"

// A heap's pages on Windows, through ntdll's calls passed in (docs/architecture/allocator.md). No standard headers
// here: the target has no C library.

namespace runtime {

namespace {

// Windows' numbers for these calls (winnt.h).
constexpr unsigned int memoryCommit = 0x1000;
constexpr unsigned int memoryReserve = 0x2000;
constexpr unsigned int memoryRelease = 0x8000;
constexpr unsigned int pageReadWrite = 0x04;

// The process itself, as GetCurrentProcess gives it.
void* currentProcess() {
    return reinterpret_cast<void*>(~0ull);
}

using Address = unsigned long long;

// Pages at the address asked, or anywhere when it is null; null when Windows has none there. Reserved only, they
// take addresses without counting against the system's memory.
void* allocatePages(const WindowsMemoryCalls& calls, void* where, Size bytes, unsigned int allocationType) {
    void* base = where;
    Size size = bytes;
    const long status = calls.allocateVirtualMemory(currentProcess(), &base, 0, &size, allocationType, pageReadWrite);
    return status >= 0 ? base : nullptr;
}

void* reserveAndCommit(const WindowsMemoryCalls& calls, void* where, Size bytes) {
    return allocatePages(calls, where, bytes, memoryReserve | memoryCommit);
}

void release(const WindowsMemoryCalls& calls, void* start) {
    void* base = start;
    Size size = 0;
    calls.freeVirtualMemory(currentProcess(), &base, &size, memoryRelease);
}

} // namespace

extern "C" {

// Windows starts every reservation on 64 KB. A larger alignment: reserve enough to hold an aligned start, give it
// back, and take the aligned part, trying again if another thread took the address between.
void* caracalWindowsTakePages(void* context, Size bytes, Size alignment) {
    const WindowsMemoryCalls& calls = *static_cast<const WindowsMemoryCalls*>(context);
    void* plain = reserveAndCommit(calls, nullptr, bytes);
    if (plain == nullptr || (reinterpret_cast<Address>(plain) & (alignment - 1)) == 0) {
        return plain;
    }
    release(calls, plain);
    for (unsigned int attempt = 0; attempt < alignedReserveTries; ++attempt) {
        void* roomy = allocatePages(calls, nullptr, bytes + alignment, memoryReserve);
        if (roomy == nullptr) {
            return nullptr;
        }
        release(calls, roomy);
        const Address aligned = (reinterpret_cast<Address>(roomy) + alignment - 1) & ~(Address{alignment} - 1);
        if (void* start = reserveAndCommit(calls, reinterpret_cast<void*>(aligned), bytes)) {
            return start;
        }
    }
    return nullptr;
}

void caracalWindowsGivePages(void* context, void* start, Size) {
    release(*static_cast<const WindowsMemoryCalls*>(context), start);
}
}

} // namespace runtime
