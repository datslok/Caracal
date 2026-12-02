add_library(diagnostics STATIC
    collector.cpp
    kind.cpp
)
target_link_libraries(diagnostics PUBLIC base)
