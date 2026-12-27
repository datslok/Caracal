#include "test.h"

#include "build_helpers.h"
#include "list_comparing_helpers.h"

#include <string>

// `<`, `<=`, `>` and `>=` on long lists of one number type, asked of many pairs at a time
// (docs/architecture/list-equality.md).

// Every length and every place a pair can fail is tried past two of the longest block, 64 elements, in slices starting
// off a block's edge, with what lies before and after the slices failing. Each type's three numbers, smallest first,
// would stand in another order read with the other sign or fewer bits.
TEST(aPairOutOfOrderIsFoundAtEveryPlaceInABlock) {
    const ProgramRun run = buildAndRun("listOrderBlocks", R"(wrongAnswers(values) :=
    low, mid, high := values[0], values[1], values[2]
    xs := [mid]
    ys := [low]
    for i in 1 .. 135 do
        xs.append(mid)
        ys.append(high)
    wrong := 0
    for n in 1 .. 130 do
        ys[n + 1] = low
        if not (xs[1 ..< n + 1] < ys[1 ..< n + 1] and xs[1 ..< n + 1] <= ys[1 ..< n + 1]) then
            wrong += 1
        if not (ys[1 ..< n + 1] > xs[1 ..< n + 1] and ys[1 ..< n + 1] >= xs[1 ..< n + 1]) then
            wrong += 1
        for i in 1 .. n do
            ys[i] = mid
            if xs[1 ..< n + 1] < ys[1 ..< n + 1] or ys[1 ..< n + 1] > xs[1 ..< n + 1] then
                wrong += 1
            if not (xs[1 ..< n + 1] <= ys[1 ..< n + 1] and ys[1 ..< n + 1] >= xs[1 ..< n + 1]) then
                wrong += 1
            ys[i] = low
            if xs[1 ..< n + 1] < ys[1 ..< n + 1] or ys[1 ..< n + 1] > xs[1 ..< n + 1] then
                wrong += 1
            if xs[1 ..< n + 1] <= ys[1 ..< n + 1] or ys[1 ..< n + 1] >= xs[1 ..< n + 1] then
                wrong += 1
            ys[i] = high
        ys[n + 1] = high
    return wrong
i8s: List[i8] = [-128, -1, 127]
u8s: List[u8] = [1, 100, 200]
i16s: List[i16] = [-32768, -1, 256]
u16s: List[u16] = [255, 256, 32768]
i32s: List[i32] = [-65536, -1, 65536]
u32s: List[u32] = [65535, 65536, 2147483648]
i64s := [-4294967296, -1, 4294967296]
u64s: List[u64] = [4294967295, 4294967296, 9223372036854775808]
f32s: List[f32] = [-1e-40, 0, 1e-40]
f64s := [-5e-324, 0.0, 5e-324]
print(wrongAnswers(i8s), wrongAnswers(u8s), wrongAnswers(i16s), wrongAnswers(u16s), wrongAnswers(i32s))
print(wrongAnswers(u32s), wrongAnswers(i64s), wrongAnswers(u64s), wrongAnswers(f32s), wrongAnswers(f64s))
)");
    CHECK_EQUAL(run.output, "0 0 0 0 0\n0 0 0 0 0\n");
    CHECK_EQUAL(run.errors, "");
}

// In a block too, nothing is smaller than, or as small as, nan, and 0.0 is -0.0.
TEST(decimalsInABlockAreOrderedByValue) {
    const ProgramRun run = buildAndRun("listOrderBlockDecimals", R"(filled[T](value: T) -> List[T] :=
    made: List[T] = []
    for i in 0 ..< 40 do
        made.append(value)
    return made
zeros := filled(0.0)
print(zeros < filled(-0.0), zeros <= filled(-0.0), zeros > filled(-0.0), zeros >= filled(-0.0))
ones := filled(1.0)
ones[35] = nan
print(zeros < ones, zeros <= ones, ones > zeros, ones >= zeros, ones <= ones, ones >= ones)
single: f32 = 0
one: f32 = 1
singles := filled(one)
print(filled(single) < singles, filled(single) <= filled(-single))
singles[3] = nan
print(filled(single) < singles, filled(single) <= singles, singles > filled(single), singles >= filled(single))
)");
    CHECK_EQUAL(run.output,
                R"(false true false true
false false false false false false
true true
false false false false
)");
    CHECK_EQUAL(run.errors, "");
}

// Only pairs of two number types, and tuples and lists, are asked one element at a time.
TEST(listsOfOneNumberTypeAreOrderedWithoutALoopOfTheirOwn) {
    for (const std::string sign : {"<", "<=", ">", ">="}) {
        const std::string comparison = "xs " + sign + " ys";
        CHECK(!comparesOneByOne("xs := [1, 2]\nys := [1, 3]\n", comparison, sign));
        CHECK(!comparesOneByOne("xs := [1.5]\nys := [2.5]\n", comparison, sign));
        CHECK(comparesOneByOne("xs := [1, 2]\nys := [1.5, 2]\n", comparison, sign));
        CHECK(comparesOneByOne("xs := [(1, 2)]\nys := [(1, 3)]\n", comparison, sign));
    }
}
