add_library(source STATIC
    source_files.cpp
)
target_link_libraries(source PUBLIC diagnostics)
