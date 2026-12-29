#include "lower/field_order.h"

#include <llvm/IR/DerivedTypes.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <numeric>

namespace lower {

namespace {

std::uint64_t bytesInOrder(const std::vector<llvm::Type*>& parts, const std::vector<unsigned>& order,
                           const llvm::DataLayout& layout) {
    std::vector<llvm::Type*> ordered;
    for (const unsigned part : order) {
        ordered.push_back(parts[part]);
    }
    return layout.getTypeAllocSize(llvm::StructType::get(parts.front()->getContext(), ordered)).getFixedValue();
}

} // namespace

// The parts asking for the widest boundary first leave gaps only at the end. Parts asking for the same one stay as
// written, so the order is the same every time.
std::vector<unsigned> orderInMemory(const std::vector<llvm::Type*>& parts, const llvm::DataLayout& layout) {
    std::vector<unsigned> written(parts.size());
    std::iota(written.begin(), written.end(), 0U);
    if (parts.empty()) {
        return written;
    }
    std::vector<unsigned> sorted = written;
    std::ranges::stable_sort(sorted, std::ranges::greater{},
                             [&](unsigned part) { return layout.getABITypeAlign(parts[part]).value(); });
    return bytesInOrder(parts, sorted, layout) < bytesInOrder(parts, written, layout) ? sorted : written;
}

} // namespace lower
