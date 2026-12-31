#pragma once

#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "process_helpers.h"
#include "runtime/car_files.h"
#include "told_window.h"

#include <span>
#include <string>

// Animations never shown, for animate_test.cpp and live_plot_test.cpp. Frames are due 1,000 times a second, and `speed`
// is turned up to match, so no test waits.

// Closed after so many pictures; 0 leaves it open.
inline pipeline::Settings unseen(int pictures = 0) {
    pipeline::Settings settings;
    settings.lower.showWindows = false;
    settings.lower.windowFrames = pictures;
    return settings;
}

// Something to animate that only counts, and says which of its states are drawn. 6 steps a picture without a clock.
inline const std::string counting = R"(Counter := struct
    steps: i64 = 0
stepCounter(mut c: Counter) := c.steps += 1
drawCounter(c: Counter) :=
    print(c.steps)
    return circle((0, 0), 0.5, (255, 0, 0))
settings := AnimationSettings(x = -1 .. 1, y = -1 .. 1, width = 100, height = 80, framesPerSecond = 1000, speed = 100)
counter := Counter()
)";

inline ProgramRun animated(const std::string& testName, const std::string& program, int pictures = 0) {
    return buildAndRun(testName, program, {}, unseen(pictures));
}

// Over the told window every default is the program's own, so none counts as left out: the text says whether there is a
// plot, and a clock.
inline std::string toldBy(const std::string& testName, const std::string& program, const std::string& functions,
                          bool hasPlot, bool hasClock = true) {
    const std::span<const unsigned char> window = runtime::windowCar();
    std::string animate = toldText(bytesOf(repoFolder() / "src/runtime/animate.car"));
    const std::string question = "caracalIsLeftOut(plot)";
    animate.replace(animate.find(question), question.size(), hasPlot ? "false" : "true");
    const std::string clockQuestion = "caracalIsLeftOut(time)";
    std::size_t at = hasClock ? std::string::npos : animate.find(clockQuestion);
    for (; at != std::string::npos; at = animate.find(clockQuestion)) {
        animate.replace(at, clockQuestion.size(), "true");
    }
    const std::string files = toldText(std::string(window.begin(), window.end())) + "\n" + animate;
    const ProgramRun run = buildAndRun(testName, functions + files + "\n" + program);
    CHECK_EQUAL(run.errors, "");
    return run.output;
}

// What a program's animations ask the runtime to draw: animate.car itself as the program's own lines, over a window
// that prints.
inline std::string drawnBy(const std::string& testName, const std::string& program) {
    return toldBy(testName, program, toldFunctions, false);
}

inline std::string plottedBy(const std::string& testName, const std::string& program,
                             const std::string& functions = toldFunctions) {
    return toldBy(testName, program, functions, true);
}
