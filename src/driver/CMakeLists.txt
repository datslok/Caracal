# The lessons `caracal learn` shows, in reading order; a test fails when one is missing here.
set(LESSONS
    01-first-program.md
    02-variables.md
    03-functions.md
    04-tuples.md
    05-choices.md
    06-loops.md
    07-errors.md
    08-maths.md
    09-tables.md
    10-lists.md
    11-copies.md
    12-slices.md
    13-functions-as-values.md
    14-structs.md
    15-operators.md
    16-interfaces.md
    17-blanks.md
)
list(TRANSFORM LESSONS PREPEND ${CMAKE_SOURCE_DIR}/docs/learn/)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(LESSONS_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/lessons.cpp)
add_custom_command(
    OUTPUT ${LESSONS_SOURCE}
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/embed_lessons.py ${LESSONS_SOURCE} ${LESSONS}
    DEPENDS ${CMAKE_SOURCE_DIR}/tools/embed_lessons.py ${LESSONS}
)

# Everything but main, so tests link it too.
add_library(driver STATIC
    ${LESSONS_SOURCE}
    color.cpp
    command_line.cpp
    learn.cpp
    libraries.cpp
    program_cache.cpp
    run.cpp
    start_program.cpp
    time_report.cpp
    version.cpp
    write_text.cpp
)
target_link_libraries(driver PUBLIC pipeline PRIVATE LLVM runtime_machine_code)
target_include_directories(driver SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_definitions(driver PRIVATE CARACAL_VERSION="${PROJECT_VERSION}")

add_executable(caracal main.cpp)
target_link_libraries(caracal PRIVATE driver)
