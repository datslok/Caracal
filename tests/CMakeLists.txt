# What every test program shares: TEST and the checks, main and the progress bar (docs/architecture/testing.md).
add_library(test_framework STATIC
    test.cpp
    helpers.cpp
    progress.cpp
    run_plan.cpp
    step_record.cpp
    test_result.cpp
    watchdog.cpp
)
target_include_directories(test_framework PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Powers, sines and cosines with the nearest answers, worked out exactly by a script (docs/architecture/runtime.md).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(NEAREST_MATHS ${CMAKE_BINARY_DIR}/generated/tests/nearest_maths.h)
add_custom_command(
    OUTPUT ${NEAREST_MATHS}
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/generate_nearest_maths.py ${NEAREST_MATHS}
    DEPENDS ${CMAKE_SOURCE_DIR}/tools/generate_nearest_maths.py
    COMMENT "Working out the nearest powers and sines for the tests"
)

# Every test: one program, tests.exe.
add_executable(tests
    framework_test.cpp
    progress_test.cpp
    settings_test.cpp
    base_test.cpp
    blank_default_test.cpp
    blank_inside_test.cpp
    blank_list_test.cpp
    blank_list_field_test.cpp
    blank_implements_test.cpp
    blank_method_test.cpp
    blank_operator_test.cpp
    big_integer_test.cpp
    bool_memory_test.cpp
    number_promise_test.cpp
    no_overlap_test.cpp
    checks_ahead_test.cpp
    optimise_helpers.cpp
    broken_lines_test.cpp
    broken_type_test.cpp
    stage_times_test.cpp
    time_report_test.cpp
    diagnostics_test.cpp
    print_options_test.cpp
    print_test.cpp
    program_cache_test.cpp
    color_test.cpp
    source_test.cpp
    lex_test.cpp
    parse_test.cpp
    tree_text.cpp
    check_test.cpp
    copy_errors_test.cpp
    const_test.cpp
    copy_test.cpp
    types_test.cpp
    interval_test.cpp
    large_struct_test.cpp
    field_order_test.cpp
    range_test.cpp
    list_equality_inside_test.cpp
    list_order_blocks_test.cpp
    list_order_inside_test.cpp
    list_order_test.cpp
    list_equality_test.cpp
    list_in_struct_test.cpp
    list_print_test.cpp
    look_test.cpp
    window_test.cpp
    window_beside_test.cpp
    window_trade_test.cpp
    window_given_back_test.cpp
    slice_input_test.cpp
    argument_test.cpp
    call_apart_test.cpp
    read_then_change_test.cpp
    branch_list_test.cpp
    branch_look_test.cpp
    choice_look_test.cpp
    typed_look_test.cpp
    list_freeing_test.cpp
    list_test.cpp
    list_length_test.cpp
    waiting_rows_test.cpp
    waiting_table_test.cpp
    returned_holder_test.cpp
    returned_list_test.cpp
    returned_holder_look_test.cpp
    returned_look_test.cpp
    returned_part_test.cpp
    written_look_test.cpp
    written_mut_function_type_test.cpp
    written_mut_interface_test.cpp
    written_mut_number_test.cpp
    written_mut_struct_test.cpp
    written_mut_test.cpp
    keep_function_type_test.cpp
    mut_function_type_test.cpp
    nothing_function_type_test.cpp
    keep_interface_test.cpp
    keep_test.cpp
    keep_self_test.cpp
    waiting_struct_test.cpp
    tuple_test.cpp
    tuple_order_test.cpp
    tuple_values_test.cpp
    interface_test.cpp
    method_test.cpp
    own_operator_test.cpp
    choice_test.cpp
    long_chain_test.cpp
    long_line_test.cpp
    own_order_test.cpp
    generic_test.cpp
    function_value_test.cpp
    function_type_blank_test.cpp
    whole_to_decimal_test.cpp
    struct_as_tuple_test.cpp
    written_list_type_test.cpp
    struct_blank_test.cpp
    table_cases.cpp
    struct_list_print_test.cpp
    struct_list_test.cpp
    struct_test.cpp
    embedding_test.cpp
    struct_check_test.cpp
    struct_given_back_test.cpp
    row_given_back_test.cpp
    number_given_back_test.cpp
    program_text.cpp
    suggest_test.cpp
    message_files.cpp
    message_files_test.cpp
    build_test.cpp
    stack_size_test.cpp
    stack_overflow_test.cpp
    build_helpers.cpp
    number_types_test.cpp
    every_type_test.cpp
    every_use_test.cpp
    every_change_test.cpp
    every_call_test.cpp
    plain_name_test.cpp
    wrap_test.cpp
    decimal_powers_test.cpp
    maths_functions_test.cpp
    nearest_maths_test.cpp
    fused_maths_test.cpp
    ${NEAREST_MATHS}
    run_test.cpp
    run_command_test.cpp
    start_program_test.cpp
    process_helpers.cpp
    command_line_test.cpp
    version_test.cpp
    watchdog_test.cpp
    test_helpers_test.cpp
    unicode_test.cpp
    nfc_test.cpp
    utf8_test.cpp
    runtime_library_test.cpp
    aligned_grid_test.cpp
    allocator_test.cpp
    leak_stacks_test.cpp
    list_growth_test.cpp
    list_move_test.cpp
    list_mut_parameter_test.cpp
    list_parameter_test.cpp
    holder_parameter_test.cpp
    list_remove_test.cpp
    list_replace_test.cpp
    change_places_test.cpp
    swap_test.cpp
    list_of_lists_test.cpp
    memory_test.cpp
    ${CMAKE_SOURCE_DIR}/src/runtime/memory.cpp
    unwind_test.cpp
    machine_code.cpp
    debug_locations_test.cpp
    animate_test.cpp
    live_plot_test.cpp
    trails_test.cpp
    surface_test.cpp
    one_or_many_test.cpp
    desktop_window_test.cpp
    stack_table_test.cpp
    stack_print_test.cpp
    runtime_test.cpp
    print_decimal_test.cpp
    lessons_test.cpp
    learn_test.cpp
    lesson_examples.cpp
)
target_link_libraries(tests PRIVATE test_framework driver unicode runtime runtime_machine_code)
# The C library has these names, so the tests' own build of the runtime's helpers takes others (memory_test.cpp).
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/runtime/memory.cpp PROPERTIES COMPILE_OPTIONS
    "-ffreestanding;-Dmemset=testedMemset;-Dmemcpy=testedMemcpy;-Dmemmove=testedMemmove")
# The end-to-end tests run caracal.exe itself (tests/run_command_test.cpp).
add_dependencies(tests caracal)

# The lexer's and parser's speed, run by hand on a release build (docs/architecture/parser.md); not a test.
add_executable(front_speed front_speed.cpp)
target_link_libraries(front_speed PRIVATE check)

# Every f32's shortest digits against std::to_chars, run by hand (docs/architecture/testing.md); a slow suite.
add_executable(every_f32 every_f32.cpp)
target_link_libraries(every_f32 PRIVATE runtime)

# Compile time stage by stage, best of ten builds of each example, run by hand on a release build at each phase's
# end (docs/architecture/compiling.md); not a test.
add_executable(compile_speed compile_speed.cpp process_helpers.cpp step_record.cpp)
target_link_libraries(compile_speed PRIVATE driver)
