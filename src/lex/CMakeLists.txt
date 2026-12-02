add_library(lex STATIC
    tokenize.cpp
)
target_link_libraries(lex PUBLIC source)
