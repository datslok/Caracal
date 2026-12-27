#include "test.h"

#include "build_helpers.h"

#include <string>

// Lists named in every branch of an `if` share one waiting type (the user's choice, docs/design/lists.md): any branch,
// or a line after the `if`, settles it, in every branch's list alike. Every program runs on a checked heap. Messages:
// tests/messages/check/fail_branch_lists.car.

// `[]` in one branch takes the type another gives it, whichever comes first.
TEST(anEmptyListTakesAnotherBranchsType) {
    CHECK_EQUAL(outputAtEveryLimit("branchListEmpty", R"(for n in 0 ..< 3 do
    if n == 0 then
        w := []
    elif n == 1 then
        w := [1.5]
    else
        w := []
        w.append(2)
    print(w, w.len())
    w.append(n)
    print(w)
for n in 0 ..< 2 do
    if n == 0 then
        rows := [[1, n]]
    else
        rows := []
    rows.append([7])
    print(rows)
)"),
                R"([] 0
[0.0]
[1.5] 1
[1.5, 1.0]
[2.0] 1
[2.0, 2.0]
[[1, 0], [7]]
[[7]]
)");
}

// With too little said in every branch, a line after the `if` settles all of them.
TEST(aLineAfterTheIfSettlesEveryBranchsList) {
    CHECK_EQUAL(outputAtEveryLimit("branchListAfter", R"(b: u8 = 200
for n in 0 ..< 3 do
    if n == 0 then
        w := []
    elif n == 1 then
        w := [0]
    else
        w := [1, 2]
        w.append(3)
        w[0] = 4
    w.append(2.5)
    print(w)
    if n == 0 then
        bytes := [1, 2]
    elif n == 1 then
        bytes := [3]
    else
        bytes := []
    bytes.append(b)
    print(bytes, bytes[last] + 1)
    if n == 0 then
        both := []
    else
        both := []
    both.append(n == 1)
    print(both)
    if n == 0 then
        whole := [1]
    else
        whole := [2, 3]
    print(whole)
)"),
                R"([2.5]
[1, 2, 200] 201
[false]
[1]
[0.0, 2.5]
[3, 200] 201
[true]
[2, 3]
[4.0, 2.0, 3.0, 2.5]
[200] 201
[false]
[2, 3]
)");
}

TEST(rowsAndTuplesInBranchesAreSettledTogether) {
    CHECK_EQUAL(outputAtEveryLimit("branchListRows", R"(for n in 0 ..< 3 do
    if n == 0 then
        grid := [[0, 1]]
    elif n == 1 then
        grid := [[]]
    else
        grid := []
        grid.append([2])
        grid[0].append(3)
    grid.append([2.5])
    print(grid)
    if n == 0 then
        path := [(0, 1.5)]
    elif n == 1 then
        path := [(1, 2)]
    else
        path := []
    path.append((0.5, 3))
    print(path)
    if n == 0 then
        pairs := [(0, n)]
    else
        pairs := [(n, 0)]
    print(pairs)
)"),
                R"([[0.0, 1.0], [2.5]]
[(0.0, 1.5), (0.5, 3.0)]
[(0, 0)]
[[], [2.5]]
[(1.0, 2.0), (0.5, 3.0)]
[(1, 0)]
[[2.0, 3.0], [2.5]]
[(0.5, 3.0)]
[(2, 0)]
)");
}

// Any branch of any depth settles the rest, also where the inner `if`'s lists waited on each other first.
TEST(listsInNestedIfsAreSettledTogether) {
    CHECK_EQUAL(outputAtEveryLimit("branchListNested", R"(for n in 0 ..< 4 do
    if n < 2 then
        if n == 0 then
            w := []
        else
            w := [1]
    else
        if n == 2 then
            w := [2, 3]
        else
            w := []
    w.append(0.5)
    print(w)
    if n < 2 then
        if n == 0 then
            v := [1]
        else
            v := [0.5]
    elif n == 2 then
        v := [2]
    else
        v := []
    print(v)
    if n < 2 then
        if n == 0 then
            u := [1]
        else
            u := []
        u.append(2)
    else
        u := [0.25]
    print(u)
)"),
                R"([0.5]
[1.0]
[1.0, 2.0]
[1.0, 0.5]
[0.5]
[2.0]
[2.0, 3.0, 0.5]
[2.0]
[0.25]
[0.5]
[]
[0.25]
)");
}

// A list of its own beside a look takes the type of the list looked at; every place stays protected from the `if` on.
TEST(aWaitingListBesideALookTakesItsType) {
    CHECK_EQUAL(outputAtEveryLimit("branchListLook", R"(grid := [[1.5], [2.5]]
for n in 0 ..< 4 do
    if n == 0 then
        row := grid[0]
    elif n == 1 then
        row := []
    elif n == 2 then
        row := [3, 4]
    else
        row := mut grid[1]
        row.append(5)
    print(row, row.len())
)"),
                R"([1.5] 1
[] 0
[3.0, 4.0] 2
[2.5, 5.0] 2
)");
}

// After the `if` the list moves, is looped over, replaced and looked into as any other, and is freed once.
TEST(aListFromBranchesIsUsedAsAnyOther) {
    CHECK_EQUAL(outputAtEveryLimit("branchListUsed", R"(total(n: i64) -> f64 :=
    if n == 0 then
        w := [1, 2]
    else
        w := [0.5]
    sum := 0.0
    for x in w do
        sum += x
    if n == 1 then return sum
    if n == 2 then
        w = [8]
    else
        w = []
        w.append(n)
    first := mut w[0]
    first += 0.25
    moved := w
    w = [sum]
    return moved[0] + w[0]
print(total(0), total(1), total(2))
)"),
                R"(3.25 0.5 8.75
)");
}

// Named alike but not used after the `if`, two lists have nothing to do with each other: each keeps the type it has
// by itself, and the name may be given anew.
TEST(listsNotUsedAfterTheIfStayApart) {
    CHECK_EQUAL(outputAtEveryLimit("branchListApart", R"(b: u8 = 7
for n in 0 ..< 2 do
    if n == 0 then
        w := [1, 300]
        print(w)
    else
        w := [0.5]
        print(w)
    if n == 0 then
        v := [1, 300]
        print(v)
    else
        v := [b]
        print(v)
    w := n
    print(w)
)"),
                R"([1, 300]
[1, 300]
0
[0.5]
[7]
1
)");
}

// A `u8` is narrower than the i64 a written number is until then, so a list, row or look left behind in any branch
// would be read or written in steps of the wrong size.
TEST(aNarrowTypeReachesEveryBranch) {
    CHECK_EQUAL(outputAtEveryLimit("branchListNarrow", R"(b: u8 = 9
for n in 0 ..< 3 do
    if n == 0 then
        w := [1]
        w.append(2)
    else
        if n == 1 then
            w := [3]
            w.append(4)
        else
            w := []
            w.append(5)
            w.append(6)
    w.append(b)
    print(w)
    if n == 0 then
        rows := [[1]]
        rows[0].append(2)
    else
        if n == 1 then
            rows := [[3]]
            rows[0].append(4)
        else
            rows := [[], [5]]
            rows[0].append(6)
            rows[1].append(7)
    rows.append([b])
    print(rows)
)"),
                R"([1, 2, 9]
[[1, 2], [9]]
[3, 4, 9]
[[3, 4], [9]]
[5, 6, 9]
[[6], [5, 7], [9]]
)");
}
