add_library(pipeline STATIC
    build.cpp
    settings.cpp
    window_file.cpp
)
target_link_libraries(pipeline PUBLIC codegen check PRIVATE runtime_window_car)
