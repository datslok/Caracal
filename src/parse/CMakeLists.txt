add_library(parse STATIC
    parse.cpp
    tree.cpp
    statements.cpp
    expression.cpp
    precedence.cpp
)
target_link_libraries(parse PUBLIC lex)
