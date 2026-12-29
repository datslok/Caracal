add_library(lower STATIC
    body.cpp
    debug_locations.cpp
    desktop_window.cpp
    element_printers.cpp
    field_order.cpp
    heap.cpp
    large_values.cpp
    list_freeing.cpp
    lower.cpp
    maths.cpp
    options.cpp
    runtime.cpp
    told_holders.cpp
    types.cpp
    windows_calls.cpp
)
target_link_libraries(lower PUBLIC base program source LLVM PRIVATE runtime runtime_bitcode)
target_include_directories(lower SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
