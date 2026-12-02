# What every test program shares: TEST and the checks, main and the progress bar (docs/architecture/testing.md).
add_library(test_framework STATIC
    test.cpp
    progress.cpp
)
target_include_directories(test_framework PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Every test: one program, tests.exe.
add_executable(tests
    framework_test.cpp
    progress_test.cpp
    settings_test.cpp
    base_test.cpp
    diagnostics_test.cpp
    source_test.cpp
    command_line_test.cpp
    version_test.cpp
)
target_link_libraries(tests PRIVATE test_framework source driver)
