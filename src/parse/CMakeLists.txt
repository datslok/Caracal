add_library(parse STATIC
    parse.cpp
)
target_link_libraries(parse PUBLIC lex)
