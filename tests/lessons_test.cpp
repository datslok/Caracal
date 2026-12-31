#include "test.h"

#include "lesson_examples.h"
#include "process_helpers.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

// The lessons in docs/learn/ (docs/design/lessons.md): every example is run by the real caracal.exe, and what it
// prints must match its lesson exactly. The reading of a lesson's blocks is tested here too, on small samples.

TEST(aLessonsProgramAndItsOutputAreRead) {
    const LessonExamples read = lessonExamples(R"(Some text.

```car
print(1)
```

```output
1
```
)");
    CHECK_EQUAL(read.problems, std::vector<std::string>{});
    REQUIRE_EQUAL(read.examples.size(), 1);
    CHECK_EQUAL(read.examples[0].line, 3);
    CHECK_EQUAL(read.examples[0].fileName, "program.car");
    CHECK_EQUAL(read.examples[0].program, "print(1)\n");
    CHECK_EQUAL(read.examples[0].output, "1\n");
    CHECK_EQUAL(read.examples[0].errors, "");
    CHECK_EQUAL(read.examples[0].exitCode, 0);
}

TEST(anErrorBlockExpectsExitCode1) {
    const LessonExamples read = lessonExamples(R"(```car file=fib.car
print(fibb)
```
```error
error: `fibb` isn't defined
```
)");
    CHECK_EQUAL(read.problems, std::vector<std::string>{});
    REQUIRE_EQUAL(read.examples.size(), 1);
    CHECK_EQUAL(read.examples[0].fileName, "fib.car");
    CHECK_EQUAL(read.examples[0].errors, "error: `fibb` isn't defined\n");
    CHECK_EQUAL(read.examples[0].exitCode, 1);
}

TEST(aRunTimeErrorHasOutputThenErrorAndItsExitCode) {
    const LessonExamples read = lessonExamples(R"(```car exit=101
print(1)
print(1 // 0)
```
```output
1
```
```error
error at run time
```
)");
    CHECK_EQUAL(read.problems, std::vector<std::string>{});
    REQUIRE_EQUAL(read.examples.size(), 1);
    CHECK_EQUAL(read.examples[0].output, "1\n");
    CHECK_EQUAL(read.examples[0].errors, "error at run time\n");
    CHECK_EQUAL(read.examples[0].exitCode, 101);
}

TEST(otherBlocksAreLeftAlone) {
    const LessonExamples read = lessonExamples(R"(```
caracal run fib.car
```
```python
print(1)
```
)");
    CHECK_EQUAL(read.problems, std::vector<std::string>{});
    CHECK_EQUAL(read.examples.size(), 0);
}

// A block the test can't place is a failure, so no example is skipped by a slip of the pen.
TEST(aLessonsMistakesAreProblems) {
    CHECK_EQUAL(lessonExamples(R"(```output
1
```
)")
                    .problems,
                std::vector<std::string>{"line 1: an output block must come right after its car block"});
    CHECK_EQUAL(lessonExamples(R"(```car
print(1)
```
Text between.
```output
1
```
)")
                    .problems,
                std::vector<std::string>{"line 5: an output block must come right after its car block"});
    CHECK_EQUAL(lessonExamples(R"(```car exit=many
print(1)
```
)")
                    .problems,
                std::vector<std::string>{"line 1: `exit=many` isn't a note a car block takes (file=name.car, exit=N)"});
    CHECK_EQUAL(lessonExamples(R"(```car
print(1)
)")
                    .problems,
                std::vector<std::string>{"line 1: the block is never closed"});
}

namespace {

// One example, run as a user would; each difference is a failure at the lesson's own line.
void checkExample(const std::filesystem::path& lesson, const LessonExample& example, int number) {
    const std::filesystem::path folder = freshFolder(std::format("lesson_{}_{}", lesson.stem().string(), number));
    std::ofstream(folder / example.fileName, std::ios::binary) << example.program;
    const std::wstring words =
        L"run " + std::filesystem::path(example.fileName).wstring() + L" --set color=never --set timeout=10";
    const ProgramRun run = runCaracal(folder, words);
    const std::string where = "docs/learn/" + lesson.filename().string();
    if (run.output != example.output) {
        test::recordFailure(where, example.line,
                            std::format("the output differs:\n{}--- the lesson says:\n{}", run.output, example.output));
    }
    if (run.errors != example.errors) {
        test::recordFailure(where, example.line,
                            std::format("the errors differ:\n{}--- the lesson says:\n{}", run.errors, example.errors));
    }
    if (run.exitCode != example.exitCode) {
        test::recordFailure(where, example.line,
                            std::format("the exit code is {}, the lesson says {}", run.exitCode, example.exitCode));
    }
}

} // namespace

TEST(everyLessonExampleRunsAsItsLessonSays) {
    const std::vector<std::filesystem::path> lessons = sortedFiles(repoFolder() / "docs" / "learn", ".md");
    CHECK(!lessons.empty());
    for (const std::filesystem::path& lesson : lessons) {
        const LessonExamples read = lessonExamples(bytesOf(lesson));
        const std::string where = "docs/learn/" + lesson.filename().string();
        for (const std::string& problem : read.problems) {
            test::recordFailure(where, 0, problem);
        }
        int number = 0;
        for (const LessonExample& example : read.examples) {
            checkExample(lesson, example, ++number);
        }
    }
}

// The programs in examples/ build and run without a message, so none can quietly break.
TEST(everyExampleRunsCleanly) {
    const std::vector<std::filesystem::path> examples = sortedFiles(repoFolder() / "examples", ".car");
    CHECK(!examples.empty());
    // A game's window is never shown, and closes by itself: 20 frames, in which snake meets a wall and prints its
    // score.
    const std::wstring unseen = L" --set showWindows=false --set windowFrames=20";
    for (const std::filesystem::path& example : examples) {
        const std::filesystem::path folder = freshFolder("example_" + example.stem().string());
        std::filesystem::copy_file(example, folder / example.filename());
        // Beyond the run's own limit (--timeout), so that one decides: interference.car takes 6.7 s alone on a laptop.
        const ProgramRun run =
            runCaracal(folder, L"run " + example.filename().wstring() + L" --set timeout=30" + unseen);
        const std::string where = "examples/" + example.filename().string();
        if (run.exitCode != 0 || !run.errors.empty() || run.output.empty()) {
            test::recordFailure(where, 1, std::format("exit code {}, standard error:\n{}", run.exitCode, run.errors));
        }
    }
}

// After 12 years the barycenter, the masses' middle, still rests in (0, 0), and every planet's year is Kepler's, both
// masses counted, within two steps: a lap is noted at the end of its step, and at y = 0, not where the Sun is.
TEST(thePlanetsKeepTheirBarycenterStillAndFollowKepler) {
    const std::string checks = R"(
middle := Vec2(0, 0)
for body in system.bodies do middle += body.position * body.mass
offTheLaw := 0
for i in 0 ..< distances.len() do
    year := sqrt(distances[i]^3 / (1 + system.bodies[i + 1].mass))
    if not (year - 0.001 < system.bodies[i + 1].laps[0] < year + 0.001) then offTheLaw += 1
print(distances)
print(middle.length() < 1e-12, offTheLaw)
)";
    const std::filesystem::path folder = freshFolder("planets_checked");
    std::ofstream(folder / "planets.car", std::ios::binary)
        << bytesOf(repoFolder() / "examples" / "planets.car") << checks;
    const ProgramRun run = runCaracal(folder, L"run planets.car --set color=never --set timeout=10");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    // The distances are the Sun's, not the barycenter's.
    if (!run.output.ends_with(textLines({"[0.387, 0.723, 1.0, 1.524, 5.203]", "true 0"}))) {
        test::recordFailure("examples/planets.car", 1, "it printed:" + run.output);
    }
}

// The particle box tests itself on 1,000 particles: none outside, each as fast as it started, exactly, as a wall only
// turns a speed round. Then every gas's pressure is within 1% of the gas law's. A leak would end with exit code 102.
// A window of the test's own counts the circles in each quarter of it, one gas to each, and those reaching outside it.
// Closed after 20 frames or left open to the end, it changes nothing in what is measured.
TEST(theIdealGasStaysInItsBoxAndFollowsTheGasLaw) {
    const std::string checks = R"(
Window := struct
    # closedAfter is set below, a const of its own for each run.
    width: i64
    height: i64
    origin: (x: f64, y: f64) = (0, 0)
    frames: i64 = 0
    lines: i64 = 0
    beyond: i64 = 0
    quarters: List[i64] = [0, 0, 0, 0]

    isOpen(self) := self.frames < closedAfter

    show(mut self, framesPerSecond: f64 = 60) := self.frames += 1

    line(mut self, start: (x: f64, y: f64), end: (x: f64, y: f64), thickness: f64, color: (i64, i64, i64)) :=
        self.lines += 1

    circle(mut self, center: (x: f64, y: f64), radius: f64, color: (i64, i64, i64)) :=
        x := self.origin.x + center.x
        y := self.origin.y + center.y
        if not (radius <= x <= self.width - radius and radius <= y <= self.height - radius) then self.beyond += 1
        right := if x > self.width / 2 then 1 else 0
        below := if y < self.height / 2 then 2 else 0
        self.quarters[right + below] += 1

gas := fill(1000, Vec2(2, 1), 1.0)
start := gas.copy()
while gas.time < 20 do
    gas.step(0.01)
outside := 0
changed := 0
for i in 0 ..< gas.particles.len() do
    p := gas.particles[i]
    v := start.particles[i].velocity
    if not (0 <= p.position.x <= 2 and 0 <= p.position.y <= 1) then outside += 1
    if p.velocity.x^2 != v.x^2 or p.velocity.y^2 != v.y^2 then changed += 1
offTheLaw := 0
for g in gases do
    ratio := g.pressure() * g.area() / (g.particles.len() * g.temperature())
    if not (0.99 < ratio < 1.01) then offTheLaw += 1
print(window.lines, window.beyond, window.quarters)
print(gases.len(), outside, changed, offTheLaw)
)";
    const std::filesystem::path folder = freshFolder("ideal_gas_checked");
    const auto runClosedAfter = [&](int frames) {
        std::ofstream(folder / "gas.car", std::ios::binary)
            << bytesOf(repoFolder() / "examples" / "ideal_gas.car") << checks
            << std::format("const closedAfter := {}\n", frames);
        const ProgramRun run = runCaracal(folder, L"run gas.car --set color=never --set timeout=10");
        CHECK_EQUAL(run.errors, "");
        CHECK_EQUAL(run.exitCode, 0);
        return run;
    };
    const ProgramRun run = runClosedAfter(20);
    // Four walls and every particle of four gases in 20 frames, none beyond the window; then four gases, no particle
    // outside its box, none changed, no gas off the law.
    if (!run.output.ends_with(textLines({"]", "320 0 [20000, 20000, 40000, 20000]", "4 0 0 0"}))) {
        test::recordFailure("examples/ideal_gas.car", 1, "it printed:" + run.output);
    }
    // 3000 frames are more than the 2000 steps measured.
    const auto tableOf = [](const std::string& output) { return output.substr(0, output.find("\n]")); };
    CHECK_EQUAL(tableOf(runClosedAfter(3000).output), tableOf(run.output));
}
