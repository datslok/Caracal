add_library(pipeline STATIC
    build.cpp
    settings.cpp
)
target_link_libraries(pipeline PUBLIC codegen check)
