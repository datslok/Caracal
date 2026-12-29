#include "lower/types.h"

#include "lower/field_order.h"

#include <algorithm>

#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/MDBuilder.h>

#include <stdexcept>

namespace lower {

using program::Type;

namespace {

// A kind of memory of its own under Caracal's root. The runtime's C++ has another root, so LLVM still takes it that
// either may change what the other wrote.
llvm::MDNode* kindOfMemory(llvm::LLVMContext& context, llvm::StringRef name) {
    llvm::MDBuilder marks(context);
    return marks.createTBAAScalarTypeNode(name, marks.createTBAARoot("Caracal"));
}

llvm::MDNode* markOf(llvm::LLVMContext& context, llvm::MDNode* kind) {
    return llvm::MDBuilder(context).createTBAAStructTagNode(kind, kind, 0);
}

} // namespace

Types::Types(const program::TypeTable& table, llvm::LLVMContext& context, const llvm::DataLayout& layout,
             const Options& options)
    : table(table), context(context), layout(layout), options(options), numbers(kindOfMemory(context, "numbers")),
      onlyList(kindOfMemory(context, "a list's address and length")),
      all(static_cast<std::size_t>(Type::firstBuilt) + table.size()) {}

llvm::Type* Types::of(Type type) {
    return known(type).type;
}

llvm::Type* Types::inMemory(Type type) {
    return type == Type::boolean ? llvm::Type::getInt8Ty(context) : of(type);
}

unsigned Types::field(Type whole, std::uint32_t part) {
    return known(whole).fields[part];
}

llvm::Value* Types::partAt(llvm::IRBuilder<>& builder, Type whole, llvm::Value* place, std::uint32_t part) {
    return builder.CreateStructGEP(of(whole), place, field(whole, part));
}

bool Types::isLarge(Type type) {
    return known(type).isLarge;
}

bool Types::isByAddress(const program::Program& program, const program::Function& function, std::uint32_t parameter) {
    const program::Local& given = function.locals[program::LocalId{.value = parameter}];
    return given.byAddress || isLarge(given.type) ||
           (program::givesPlace(program, function) && std::ranges::contains(function.looksInto, parameter));
}

bool Types::takesResultPlace(const program::Program& program, const program::Function& function) {
    return isLarge(function.returnType) || program::givesPlace(program, function);
}

llvm::StructType* Types::told(const program::Function& function) {
    std::vector<llvm::Type*> parts = {llvm::Type::getInt32Ty(context)};
    parts.resize(1 + function.toldHolders->size(), llvm::PointerType::get(context, 0));
    return llvm::StructType::get(context, parts);
}

std::uint64_t Types::bytes(Type type) {
    return layout.getTypeAllocSize(inMemory(type)).getFixedValue();
}

llvm::AAMDNodes Types::promise(Type type) {
    llvm::AAMDNodes promised;
    promised.TBAA = known(type).promise;
    return promised;
}

const Types::Known& Types::known(Type type) {
    Known& entry = all[static_cast<std::size_t>(type)];
    if (entry.type == nullptr) {
        entry.type = table.hasParts(type) ? madeOfParts(type, entry) : made(type);
        entry.numbers = numbersIn(type);
        entry.promise = promiseOf(type);
        entry.isLarge =
            table.hasParts(type) && (bytes(type) > static_cast<std::uint64_t>(options.largestValueBytes) ||
                                     entry.numbers > static_cast<std::uint64_t>(options.largestValueNumbers));
    }
    return entry;
}

// A value of several numbers, such as a tuple, may be written over any of them, so it has the kind above them all.
llvm::MDNode* Types::promiseOf(Type type) {
    if (table.isList(type)) {
        return markOf(context, onlyList);
    }
    if (table.holdsList(type)) {
        return nullptr;
    }
    if (program::isBuilt(type)) {
        return markOf(context, numbers);
    }
    const std::string_view name = program::nameOf(type);
    return markOf(context, llvm::MDBuilder(context).createTBAAScalarTypeNode({name.data(), name.size()}, numbers));
}

std::uint64_t Types::numbersIn(Type type) {
    if (table.hasParts(type)) {
        std::uint64_t numbers = 0;
        for (const Type part : table.shape(type).parts) {
            numbers += known(part).numbers;
        }
        return numbers;
    }
    // An interval's and a range's are LLVM's fields (made).
    return program::isBuilt(type) ? of(type)->getStructNumElements() : 1;
}

// A tuple or a struct: its parts as they lie in memory, as LLVM's literal struct, one per shape.
llvm::Type* Types::madeOfParts(Type type, Known& entry) {
    std::vector<llvm::Type*> parts;
    for (const Type part : table.shape(type).parts) {
        parts.push_back(inMemory(part));
    }
    entry.fields.resize(parts.size());
    std::vector<llvm::Type*> fields;
    for (const unsigned part : orderInMemory(parts, layout)) {
        entry.fields[part] = static_cast<unsigned>(fields.size());
        fields.push_back(parts[part]);
    }
    return llvm::StructType::get(context, fields);
}

llvm::Type* Types::made(Type type) {
    if (table.isList(type)) {
        // Where its elements are, how many, room for how many (the user's choice, docs/design/lists.md).
        llvm::Type* i64 = llvm::Type::getInt64Ty(context);
        return llvm::StructType::get(context, {llvm::PointerType::getUnqual(context), i64, i64});
    }
    if (program::isBuilt(type)) {
        llvm::Type* element = of(table.shape(type).element);
        llvm::Type* flag = inMemory(Type::boolean);
        if (table.shape(type).kind == program::BuiltKind::range) {
            // A range: its first and last points, its step's size, whether it counts down, and whether it has no
            // points (docs/design/intervals.md). The size fits the element's type whenever there are two points.
            return llvm::StructType::get(context, {element, element, element, flag, flag});
        }
        // An interval: its two ends, then whether each is left out.
        return llvm::StructType::get(context, {element, element, flag, flag});
    }
    switch (type) {
    case Type::nothing:
        return llvm::Type::getVoidTy(context);
    case Type::error:
    case Type::unknown:
        // A message stops the build before lowering, and an unknown type lives only in bodies joining no program.
        throw std::logic_error("a broken type reached lowering");
    case Type::f32:
        return llvm::Type::getFloatTy(context);
    case Type::f64:
        return llvm::Type::getDoubleTy(context);
    default:
        return llvm::Type::getIntNTy(context, program::bitsOf(type));
    }
}

} // namespace lower
