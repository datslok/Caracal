add_library(parse STATIC
    parse.cpp
    tree.cpp
    statements.cpp
    choice.cpp
    unnamed.cpp
    expression.cpp
    precedence.cpp
)
target_link_libraries(parse PUBLIC lex)
