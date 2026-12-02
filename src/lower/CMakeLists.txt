add_library(lower STATIC
    lower.cpp
    windows_calls.cpp
)
target_link_libraries(lower PUBLIC program LLVM)
target_include_directories(lower SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
