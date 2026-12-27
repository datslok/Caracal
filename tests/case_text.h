#pragma once

#include <sstream>
#include <string>

// The code of a table's case, made from its place and what is done there.

inline std::string replaced(std::string text, char mark, const std::string& by) {
    for (std::size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + by.size())) {
        text.replace(at, 1, by);
    }
    return text;
}

inline std::string indented(const std::string& text) {
    std::string result;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        result += "    " + line + "\n";
    }
    return result;
}
