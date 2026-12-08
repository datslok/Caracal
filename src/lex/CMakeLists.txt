add_library(lex STATIC
    tokenize.cpp
    options.cpp
    names.cpp
    numbers.cpp
    symbols.cpp
    indentation.cpp
    long_lines.cpp
    keywords.cpp
    spelling.cpp
)
target_link_libraries(lex PUBLIC base source unicode)
