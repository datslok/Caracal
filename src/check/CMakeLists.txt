add_library(check STATIC
    body.cpp
    check.cpp
    constants.cpp
    context.cpp
    expressions.cpp
    powers.cpp
    scopes.cpp
    suggest.cpp
    tree_shape.cpp
)
target_link_libraries(check PUBLIC parse program PRIVATE unicode runtime)
