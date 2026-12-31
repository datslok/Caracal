add_library(pipeline STATIC
    build.cpp
    joined_files.cpp
    settings.cpp
)
target_link_libraries(pipeline PUBLIC codegen check PRIVATE runtime_car_files)
