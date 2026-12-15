add_library(parse STATIC
    parse.cpp
    tree.cpp
    statements.cpp
    choice.cpp
    unnamed.cpp
    expression.cpp
    keyword_names.cpp
    parameter_words.cpp
    precedence.cpp
)
target_link_libraries(parse PUBLIC lex)
