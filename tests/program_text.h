#pragma once

#include "base/interner.h"
#include "program/program.h"

#include <string>
#include <string_view>
#include <vector>

/*
 * A checked function's instructions as lines a test reads, numbered within the function: `0: integer i64 42`,
 * `1: print %0`. A value is `%` and its number, a local `L` and its number within the function, a function its name, a
 * copy with its parameters' types (`double(f64)`).
 * The script is named "script".
 */
std::vector<std::string> programText(const program::Program& program, const base::Interner& names,
                                     std::string_view function);
