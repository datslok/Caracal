#pragma once

#include <string_view>

namespace driver {

// Writes UTF-8 text to a Windows handle: to a console as characters, since it would read bytes by its old code page
// and show other letters for Greek ones; to a file or a pipe as the bytes they are, lines ending in \n.
void writeText(void* handle, std::string_view text);

void writeOutput(std::string_view text);
void writeErrors(std::string_view text);

} // namespace driver
