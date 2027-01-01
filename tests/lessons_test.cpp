#include "test.h"

#include "lesson_examples.h"
#include "process_helpers.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <utility>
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
        // An animation with an end of its own is closed before it, and then nothing after it may be printed.
        const bool closedEarly =
            run.errors == "the window was closed before the animation's `until` was true, so the program stops\n";
        const bool isClean = run.errors.empty() && !run.output.empty();
        if (run.exitCode != 0 || !(isClean || closedEarly)) {
            test::recordFailure(where, 1, std::format("exit code {}, standard error:\n{}", run.exitCode, run.errors));
        }
    }
}

// After 12 years the barycenter, the masses' middle, still rests in (0, 0), and every planet's year is Kepler's, both
// masses counted, within two steps: a lap is noted at the end of its step, and at y = 0, not where the Sun is.
// Animated to its end unseen, at 1,000 frames and 2 million steps a second.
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
    std::string example = bytesOf(repoFolder() / "examples" / "planets.car");
    const std::string asWatched = "speed = 0.5)";
    REQUIRE(example.find(asWatched) != std::string::npos);
    example.replace(example.find(asWatched), asWatched.size(), "framesPerSecond = 1000, speed = 1000)");
    const std::filesystem::path folder = freshFolder("planets_checked");
    std::ofstream(folder / "planets.car", std::ios::binary) << example << checks;
    const ProgramRun run =
        runCaracal(folder, L"run planets.car --set color=never --set timeout=10 --set showWindows=false");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    // The distances are the Sun's, not the barycenter's.
    if (!run.output.ends_with(textLines({"[0.387, 0.723, 1.0, 1.524, 5.203]", "true 0"}))) {
        test::recordFailure("examples/planets.car", 1, "it printed:" + run.output);
    }
}

// Each grid twice as fine brings the drum some four times closer to the exact answer. The one watched, stopped at t = 1
// here, has then moved exactly as the one solved. Animated unseen, at 1,000 frames and 8,500 steps a second.
TEST(theDrumComesFourTimesCloserAndMovesAsItIsSolved) {
    const std::string checks = R"(
notCloser := 0
for size in [16, 32, 64] do
    if not (3.9 < solve(size) / solve(2 * size) < 4.1) then notCloser += 1
print(notCloser, watched.steps, watched.time(), error(watched.now) == solve(256), solve(256) < 1e-4)
)";
    std::string example = bytesOf(repoFolder() / "examples" / "membrane.car");
    for (const auto& [asWatched, asTested] : std::vector<std::pair<std::string, std::string>>{
             {"speed = 1 / 3)", "framesPerSecond = 1000, speed = 1000 / 60)"},
             {"time = d => d.time())", "time = d => d.time(), until = d => d.time() >= 1)"}}) {
        REQUIRE(example.find(asWatched) != std::string::npos);
        example.replace(example.find(asWatched), asWatched.size(), asTested);
    }
    const std::filesystem::path folder = freshFolder("drum_checked");
    std::ofstream(folder / "drum.car", std::ios::binary) << example << checks;
    const ProgramRun run =
        runCaracal(folder, L"run drum.car --set color=never --set timeout=10 --set showWindows=false");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    if (!run.output.ends_with(textLines({"0 512 1.0 true true"}))) {
        test::recordFailure("examples/membrane.car", 1, "it printed:" + run.output);
    }
}

// The three experiments with slits, animated unseen, 20 steps a picture, 320 in all, as all 460 take long: no
// probability is lost, time run backwards gives the first wave back, one slit mirrors the other, and only both open
// give stripes, strong in the middle and nearly dark beside it, where the single ones together are not.
TEST(theTwoSlitsGiveStripesAndLoseNothing) {
    const std::string checks = R"(
one, other, both := experiments[0].seen, experiments[1].seen, experiments[2].seen
darkest := 1.0
for y in 120 .. 150 do
    share := both[y] / (one[y] + other[y])
    if share < darkest then darkest = share
middle := both[120] / (one[120] + other[120])
print(experiments.len(), experiments[2].steps, 1.9 < middle < 2.1, darkest < 0.1)
)";
    std::string example = bytesOf(repoFolder() / "examples" / "interference.car");
    const std::string made = "AnimationSettings(";
    REQUIRE(example.find(made) != std::string::npos);
    example.insert(example.find(made) + made.size(), "framesPerSecond = 1000, speed = 1000 / 3, ");
    const std::string asWatched = "steps := 460 ";
    REQUIRE(example.find(asWatched) != std::string::npos);
    example.replace(example.find(asWatched), asWatched.size(), "steps := 320 ");
    const std::filesystem::path folder = freshFolder("slits_checked");
    std::ofstream(folder / "slits.car", std::ios::binary) << example << checks;
    const ProgramRun run =
        runCaracal(folder, L"run slits.car --set color=never --set timeout=30 --set showWindows=false");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    // All of the wave after 320 steps, and how much is past the wall: both slits let through twice what one does, but
    // for what meets in the middle. Then the error after running backwards, and the two single slits' mirror error.
    for (const std::string line :
         {"1 1 320 1.000000000000 0.090893359015", "1 2 320 1.000000000000 0.090893359015",
          "1 3 320 1.000000000000 0.181750157124", "2 0.000000000000", "4 0.000000000000", "3 320 true true"}) {
        if (run.output.find("\n" + line) == std::string::npos) {
            test::recordFailure("examples/interference.car", 1, "no line starts with " + line + ":" + run.output);
        }
    }
}

// The particle box tests itself on 1,000 particles: none outside, each as fast as it started, exactly, as a wall only
// turns a speed round. Then every gas's pressure is within 1% of the gas law's. A leak would end with exit code 102.
// Animated to its end unseen, at 1,000 frames and 60,000 steps a second.
TEST(theIdealGasStaysInItsBoxAndFollowsTheGasLaw) {
    const std::string checks = R"(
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
unlikeAlone := 0
for g in gases do
    ratio := g.pressure() * g.area() / (g.particles.len() * g.temperature())
    if not (0.99 < ratio < 1.01) then offTheLaw += 1
    if g.time != gas.time then unlikeAlone += 1
if gases[0].pressure() != gas.pressure() then unlikeAlone += 1
print(gases.len(), outside, changed, offTheLaw, unlikeAlone)
)";
    std::string example = bytesOf(repoFolder() / "examples" / "ideal_gas.car");
    const std::string made = "AnimationSettings(";
    REQUIRE(example.find(made) != std::string::npos);
    example.insert(example.find(made) + made.size(), "framesPerSecond = 1000, speed = 1000, ");
    const std::filesystem::path folder = freshFolder("ideal_gas_checked");
    std::ofstream(folder / "gas.car", std::ios::binary) << example << checks;
    const ProgramRun run =
        runCaracal(folder, L"run gas.car --set color=never --set timeout=10 --set showWindows=false");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    // Four gases, no particle outside its box, none changed, no gas off the law, and none moved otherwise than alone.
    if (!run.output.ends_with(textLines({"]", "4 0 0 0 0"}))) {
        test::recordFailure("examples/ideal_gas.car", 1, "it printed:" + run.output);
    }
}
