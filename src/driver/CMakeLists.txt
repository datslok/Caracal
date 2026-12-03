# Everything but main, so tests link it too.
add_library(driver STATIC
    color.cpp
    command_line.cpp
    libraries.cpp
    program_cache.cpp
    run.cpp
    start_program.cpp
    time_report.cpp
    version.cpp
)
target_link_libraries(driver PUBLIC pipeline PRIVATE LLVM runtime_machine_code)
target_include_directories(driver SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_definitions(driver PRIVATE CARACAL_VERSION="${PROJECT_VERSION}")

add_executable(caracal main.cpp)
target_link_libraries(caracal PRIVATE driver)
