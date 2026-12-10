#pragma once

#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "source/source_files.h"

#include <string>

/*
 * The tree as nested brackets, built back from the flat list by each kind's shape, so a test reads
 * `(definition x (+ 1 (* 2 3)))`. Leaves are their text, operators their symbol, other nodes their kind's name; a
 * node holding an error's receipt gets a `!`. Statements are separated by spaces. A list whose shapes don't fit
 * together throws: the parser built a broken tree.
 */
std::string treeText(const parse::Tree& tree, const lex::TokenizedFile& tokens, const source::SourceFiles& files);
