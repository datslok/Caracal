#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

/*
 * The examples in a "Learn Caracal" lesson (docs/design/lessons.md): each ```car block is a program, and the
 * ```output and ```error blocks right after it are what it prints on standard output and standard error. Notes on the
 * car block change the run: `file=fib.car` names the file (program.car by default), `exit=101` the exit code expected
 * (0 by default, 1 when an error block follows).
 */
struct LessonExample {
    // The line of the ```car fence, for failures to point at.
    int line = 0;
    std::string fileName = "program.car";
    std::string program = "";
    std::string output = "";
    std::string errors = "";
    unsigned long exitCode = 0;
};

struct LessonExamples {
    std::vector<LessonExample> examples;
    // Each as "line 12: ...": a block the test can't read, which is a failure, never skipped.
    std::vector<std::string> problems;
};

LessonExamples lessonExamples(std::string_view markdown);
