#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "lower/lower.h"
#include "lower/types.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>

#include <cstdint>
#include <string>

// How a struct's or tuple's fields lie in memory (docs/design/structs.md): sorted where that makes it smaller, which
// nothing in Caracal shows.

namespace {

struct InMemory {
    std::string fields;
    std::uint64_t bytes = 0;
    bool isLarge = false;
};

// The type of the one parameter of the function `seen`, as LLVM lays it out.
InMemory lookedAt(const std::string& source) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::Options options;
    const lower::LoweredProgram lowered =
        lower::lowerProgram(front->program, front->files, front->names, options, context);
    lower::Types types(front->program.types, context, lowered.module->getDataLayout(), options);
    InMemory result;
    for (const program::Function& function : front->program.functions) {
        if (front->names.text(function.name) != "seen") {
            continue;
        }
        const program::Type type = function.locals[program::LocalId{.value = 0}].type;
        llvm::raw_string_ostream(result.fields) << *types.of(type);
        result.bytes = types.bytes(type);
        result.isLarge = types.isLarge(type);
    }
    return result;
}

} // namespace

TEST(fieldsAreSortedInMemoryWhereThatIsSmaller) {
    // 48 bytes as written, and so passed by address.
    const InMemory enemy = lookedAt(R"(Enemy := struct
    alive: bool
    x: f64
    team: u8
    y: f64
    health: i32
    angry: bool
    target: i64
seen(e: Enemy) := e.x
)");
    CHECK_EQUAL(enemy.fields, "{ double, double, i64, i32, i8, i8, i8 }");
    CHECK_EQUAL(enemy.bytes, 32U);
    CHECK(!enemy.isLarge);

    const InMemory tuple = lookedAt("seen(t: (u8, f64, u8)) := t[1]\n");
    CHECK_EQUAL(tuple.fields, "{ double, i8, i8 }");
    CHECK_EQUAL(tuple.bytes, 16U);
}

// A struct inside another stays whole, sorted by the most its own fields ask for.
TEST(aStructInsideAnotherIsSortedAsOneField) {
    const InMemory outer = lookedAt(R"(Small := struct
    a: u8
    b: u8
Big := struct
    a: u8
    b: f64
    c: u8
Outer := struct
    first: Small
    ready: bool
    scores: List[i64]
    second: Big
    rank: i32
seen(o: Outer) := o.rank
)");
    CHECK_EQUAL(outer.fields, "{ { ptr, i64, i64 }, { double, i8, i8 }, i32, { i8, i8 }, i8 }");
    CHECK_EQUAL(outer.bytes, 48U);
}

// Fields written side by side stay so, for whoever put those used together first.
TEST(fieldsKeepTheirWrittenOrderWhereSortingSavesNothing) {
    const InMemory busy = lookedAt(R"(Busy := struct
    x: f64
    health: i32
    alive: bool
    rest: f64
seen(b: Busy) := b.x
)");
    CHECK_EQUAL(busy.fields, "{ double, i32, i8, double }");
    CHECK_EQUAL(busy.bytes, 24U);
    CHECK_EQUAL(lookedAt("seen(t: (bool, f64)) := t[1]\n").fields, "{ i8, double }");
}

// Every way to reach a field finds that field: each value here is its own, so a mixed-up one shows.
TEST(sortedFieldsAreReadAndChangedByName) {
    const std::string output = outputAtEveryLimit("sortedFields", R"(Enemy := struct
    alive: bool
    x: f64
    team: u8
    y: f64
    health: i32
    angry: bool
    target: i64
    hurt(mut self, amount: i32) := self.health -= amount

Squad := struct
    ready: bool
    leader: Enemy
    size: u8
    scores: List[i64]
    rank: i32

made(k: i64) := Enemy(k == 2, k + 0.5, k -> u8, k + 0.25, (k * 10) -> i32, k == 3, k * 100)
push(mut e: Enemy, amount: f64) := e.x += amount
turned(e: Enemy) := Enemy(e.angry, e.y, e.team, e.x, e.health, e.alive, e.target)

enemies := [made(1), made(2), made(3)]
for e in mut enemies do
    e.hurt(1)
    e.y += 1
push(enemies[2], 0.125)
enemies[0], enemies[1] = enemies[1], enemies[0]
print(enemies[0])
print(enemies)
print(turned(enemies[2]))
print(made(3) == made(3), made(3) == made(2), enemies[1] == made(1))

squad := Squad(true, made(2), 7, [1, 2], 40)
other := squad.copy()
squad.leader.x = 9
squad.leader.hurt(5)
push(squad.leader, 0.5)
squad.scores.append(3)
squad.scores[0] = 8
squad.rank += 1
squad.size = 6
print(squad)
print(other)
squad.leader = made(3)
squad.scores = [5]
print(squad.leader.target, squad.leader.angry, squad.scores, squad.rank, squad.ready)

small: u8 = 4
mixed := (true, 2.5, small, 1.25, small + 1)
print(mixed, mixed[1], mixed[2], mixed[4])
flag, first, low, second, high := mixed
print(flag, first, low, second, high)
pairs := [(small, 0.5, small + 2)]
pairs[0][2] = 9
print(pairs, pairs[0][0])
)");
    CHECK_EQUAL(output, R"(Enemy(alive = true, x = 2.5, team = 2, y = 3.25, health = 19, angry = false, target = 200)
[
    Enemy(alive = true, x = 2.5, team = 2, y = 3.25, health = 19, angry = false, target = 200),
    Enemy(alive = false, x = 1.5, team = 1, y = 2.25, health = 9, angry = false, target = 100),
    Enemy(alive = false, x = 3.625, team = 3, y = 4.25, health = 29, angry = true, target = 300)
]
Enemy(alive = true, x = 4.25, team = 3, y = 3.625, health = 29, angry = false, target = 300)
true false false
Squad(ready = true, leader = Enemy(alive = true, x = 9.5, team = 2, y = 2.25, health = 15, angry = false, target = 200), size = 6, scores = [8, 2, 3], rank = 41)
Squad(ready = true, leader = Enemy(alive = true, x = 2.5, team = 2, y = 2.25, health = 20, angry = false, target = 200), size = 7, scores = [1, 2], rank = 40)
300 true [5] 41 true
(true, 2.5, 4, 1.25, 5) 2.5 4 5
true 2.5 4 1.25 5
[(4, 0.5, 9)] 4
)");
}
