add_library(lex STATIC
    tokenize.cpp
    names.cpp
    numbers.cpp
    symbols.cpp
    indentation.cpp
    keywords.cpp
)
target_link_libraries(lex PUBLIC source unicode)
