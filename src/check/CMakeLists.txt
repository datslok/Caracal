add_library(check STATIC
    arguments.cpp
    body.cpp
    check.cpp
    constants.cpp
    defaults.cpp
    empty_intervals.cpp
    context.cpp
    options.cpp
    own_operators.cpp
    expressions.cpp
    clamp.cpp
    maths.cpp
    methods.cpp
    powers.cpp
    print.cpp
    recursion.cpp
    returns.cpp
    scopes.cpp
    suggest.cpp
    tree_shape.cpp
    structs.cpp
    tuples.cpp
    several_changed.cpp
    unpacking.cpp
    unseen_names.cpp
)
target_link_libraries(check PUBLIC parse program PRIVATE unicode runtime)
