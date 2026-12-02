add_library(check STATIC
    check.cpp
)
target_link_libraries(check PUBLIC parse program)
