add_library(diagnostics STATIC
    collector.cpp
    json.cpp
    kind.cpp
    options.cpp
    print.cpp
)
target_link_libraries(diagnostics PUBLIC base unicode)
