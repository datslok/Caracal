# The runtime: code Caracal's programs carry (docs/architecture/runtime.md). Pieces worth inlining go into programs
# as bitcode; large ones as machine code made once, which LLVM never optimises again (the user's choice,
# docs/design/building.md). GCC builds all of them into the compiler too.
set(RUNTIME_BITCODE_SOURCES
    compare.cpp
    compare_lists.cpp
    power.cpp
    remainder.cpp
)
set(RUNTIME_MACHINE_CODE_SOURCES
    allocator.cpp
    windows_pages.cpp
    decimal_power.cpp
    desktop_window.cpp
    picture.cpp
    print_aligned.cpp
    print_cell.cpp
    print_decimal.cpp
    print_list.cpp
    print_rows.cpp
    stack_print.cpp
    leak_report.cpp
    leak_stacks.cpp
    lists.cpp
    stack_table.cpp
    trigonometry_unfused.cpp
)
set(RUNTIME_SOURCES ${RUNTIME_BITCODE_SOURCES} ${RUNTIME_MACHINE_CODE_SOURCES})
# Only in programs: the compiler's own C library has the first two, and it folds sines without FMA, to the same bits.
set(RUNTIME_PROGRAM_ONLY_SOURCES
    memory.cpp
    stack_probe.cpp
    processor.cpp
    trigonometry.cpp
    trigonometry_fused.cpp
)
# Built with fused multiply-adds, so run only after asking the processor (processor.h). FMA alone, not all of
# x86-64-v3: as quick (docs/research/MATHS_FUNCTIONS.md), and less to ask for.
set(RUNTIME_FUSED_SOURCES trigonometry_fused.cpp)
set(RUNTIME_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime.h
    ${CMAKE_CURRENT_SOURCE_DIR}/allocator.h
    ${CMAKE_CURRENT_SOURCE_DIR}/desktop_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/leak_report.h
    ${CMAKE_CURRENT_SOURCE_DIR}/leak_stacks.h
    ${CMAKE_CURRENT_SOURCE_DIR}/lists.h
    ${CMAKE_CURRENT_SOURCE_DIR}/picture.h
    ${CMAKE_CURRENT_SOURCE_DIR}/processor.h
    ${CMAKE_CURRENT_SOURCE_DIR}/print_aligned.h
    ${CMAKE_CURRENT_SOURCE_DIR}/print_list.h
    ${CMAKE_CURRENT_SOURCE_DIR}/print_rows.h
    ${CMAKE_CURRENT_SOURCE_DIR}/list_text.h
    ${CMAKE_CURRENT_SOURCE_DIR}/decimal_bits.h
    ${CMAKE_CURRENT_SOURCE_DIR}/write_text.h
    ${CMAKE_CURRENT_SOURCE_DIR}/stack_table.h
    ${CMAKE_CURRENT_SOURCE_DIR}/llvm_libc.h
    ${CMAKE_CURRENT_SOURCE_DIR}/magnitude.h
    ${CMAKE_CURRENT_SOURCE_DIR}/small_power.h
)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# LLVM libc's maths headers, fetched at configure time by git, pinned to one commit, once for every build
# folder (the user's go, docs/design/building.md); included through llvm_libc.h. System headers, so their warnings
# never stop the build. A new pin in the script configures again; its stamp rebuilds what includes them.
set(LLVM_LIBC_PARENT ${CMAKE_SOURCE_DIR}/build/third_party)
set(LLVM_LIBC ${LLVM_LIBC_PARENT}/llvm-libc/libc)
execute_process(
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/fetch_llvm_libc.py ${LLVM_LIBC_PARENT}
    COMMAND_ERROR_IS_FATAL ANY
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tools/fetch_llvm_libc.py)
list(APPEND RUNTIME_HEADERS ${LLVM_LIBC_PARENT}/llvm-libc/caracal-version.txt)

# The table of powers of ten for printing decimals, worked out exactly by a script (docs/architecture/runtime.md).
set(RUNTIME_GENERATED ${CMAKE_BINARY_DIR}/generated/runtime)
add_custom_command(
    OUTPUT ${RUNTIME_GENERATED}/powers_of_ten.h
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/generate_powers_of_ten.py
        ${RUNTIME_GENERATED}/powers_of_ten.h
    DEPENDS ${CMAKE_SOURCE_DIR}/tools/generate_powers_of_ten.py
)
list(APPEND RUNTIME_HEADERS ${RUNTIME_GENERATED}/powers_of_ten.h)

# By GCC, for the compiler's own use (folding written numbers) and the tests.
add_library(runtime STATIC ${RUNTIME_SOURCES} ${RUNTIME_GENERATED}/powers_of_ten.h)
target_include_directories(runtime PUBLIC ${CMAKE_BINARY_DIR}/generated)
target_include_directories(runtime SYSTEM PUBLIC ${LLVM_LIBC})
# Folding must give the program's bits: no fused multiply-adds here either (docs/research/POWERS.md).
target_compile_options(runtime PRIVATE -ffp-contract=off)

# By clang, LLVM's own (the user's go, CLAUDE.md rule 12), to bitcode that lowering merges into programs. It must be
# the clang of the LLVM Caracal links, or the bitcode may not read back.
find_program(RUNTIME_CLANG clang++ HINTS ${LLVM_TOOLS_BINARY_DIR} NO_DEFAULT_PATH REQUIRED)
find_program(RUNTIME_LLVM_LINK llvm-link HINTS ${LLVM_TOOLS_BINARY_DIR} NO_DEFAULT_PATH REQUIRED)
find_program(RUNTIME_LLVM_LIB llvm-lib HINTS ${LLVM_TOOLS_BINARY_DIR} NO_DEFAULT_PATH REQUIRED)
execute_process(COMMAND ${RUNTIME_CLANG} --version OUTPUT_VARIABLE RUNTIME_CLANG_VERSION COMMAND_ERROR_IS_FATAL ANY)
if(NOT RUNTIME_CLANG_VERSION MATCHES "clang version ${LLVM_PACKAGE_VERSION}[ \n]")
    message(FATAL_ERROR "clang must be LLVM ${LLVM_PACKAGE_VERSION}'s, found: ${RUNTIME_CLANG_VERSION}")
endif()

# Freestanding for 64-bit Windows; the processor level is the program's own, set when it is compiled (the bitcode's
# is removed on merging). No -ffast-math: decimals stay exact (CLAUDE.md rule 3). No contracted multiply-adds, which
# a program for an FMA processor would fuse, so the bits can't depend on the processor (docs/research/POWERS.md).
# No errno, which nothing here has: with it, a square root would call the C library's; the result is the same.
# Paths relative to the repo, so no folder of this machine is in the compiler (rule 7) and every build is alike.
set(RUNTIME_CLANG_FLAGS
    --target=x86_64-pc-windows-msvc -std=c++23 -O2 -march=x86-64-v2 -ffp-contract=off -fno-math-errno -ffreestanding
    -fno-exceptions -fno-rtti -fno-ident -ffile-prefix-map=${CMAKE_SOURCE_DIR}/= -fdebug-compilation-dir=. -Wall -Wextra -Werror
    -I${CMAKE_SOURCE_DIR}/src -I${CMAKE_BINARY_DIR}/generated -isystem ${LLVM_LIBC}
)
set(RUNTIME_BITCODE_FILES)
foreach(source ${RUNTIME_BITCODE_SOURCES})
    get_filename_component(name ${source} NAME_WE)
    set(bitcode ${RUNTIME_GENERATED}/${name}.bc)
    add_custom_command(
        OUTPUT ${bitcode}
        COMMAND ${RUNTIME_CLANG} ${RUNTIME_CLANG_FLAGS} -emit-llvm -c ${CMAKE_CURRENT_SOURCE_DIR}/${source} -o ${bitcode}
        DEPENDS ${source} ${RUNTIME_HEADERS}
        COMMENT "Compiling the runtime's ${source} to bitcode"
        ${IN_COMPILERS_POOL}
    )
    list(APPEND RUNTIME_BITCODE_FILES ${bitcode})
endforeach()
add_custom_command(
    OUTPUT ${RUNTIME_GENERATED}/runtime.bc
    COMMAND ${RUNTIME_LLVM_LINK} ${RUNTIME_BITCODE_FILES} -o ${RUNTIME_GENERATED}/runtime.bc
    DEPENDS ${RUNTIME_BITCODE_FILES}
)
add_custom_command(
    OUTPUT ${RUNTIME_GENERATED}/bitcode.cpp
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/embed_bytes.py ${RUNTIME_GENERATED}/runtime.bc
        ${RUNTIME_GENERATED}/bitcode.cpp runtime/bitcode.h bitcode
    DEPENDS ${RUNTIME_GENERATED}/runtime.bc ${CMAKE_SOURCE_DIR}/tools/embed_bytes.py
)
add_library(runtime_bitcode STATIC ${RUNTIME_GENERATED}/bitcode.cpp)

# The machine code: one object a source, so lld takes in only those a program calls, in a static library made by
# llvm-lib, deterministic by itself (docs/research/RUNTIME_OBJECTS.md). Unwind tables, which clang leaves out here
# unless asked, let Windows walk the stack through the printer itself. Objects named without a folder, so none of
# this machine's is in the library.
set(RUNTIME_OBJECT_FILES)
foreach(source ${RUNTIME_MACHINE_CODE_SOURCES} ${RUNTIME_PROGRAM_ONLY_SOURCES})
    get_filename_component(name ${source} NAME_WE)
    set(processor_flags)
    if(source IN_LIST RUNTIME_FUSED_SOURCES)
        set(processor_flags -mfma)
    endif()
    add_custom_command(
        OUTPUT ${RUNTIME_GENERATED}/${name}.obj
        COMMAND ${RUNTIME_CLANG} ${RUNTIME_CLANG_FLAGS} ${processor_flags} -fasynchronous-unwind-tables -ffunction-sections -fdata-sections -c
            ${CMAKE_CURRENT_SOURCE_DIR}/${source} -o ${RUNTIME_GENERATED}/${name}.obj
        DEPENDS ${source} ${RUNTIME_HEADERS}
        COMMENT "Compiling the runtime's ${source} to machine code"
        ${IN_COMPILERS_POOL}
    )
    list(APPEND RUNTIME_OBJECT_FILES ${name}.obj)
endforeach()
list(TRANSFORM RUNTIME_OBJECT_FILES PREPEND ${RUNTIME_GENERATED}/ OUTPUT_VARIABLE RUNTIME_OBJECT_PATHS)
add_custom_command(
    OUTPUT ${RUNTIME_GENERATED}/runtime.lib
    COMMAND ${RUNTIME_LLVM_LIB} /nologo /out:runtime.lib ${RUNTIME_OBJECT_FILES}
    WORKING_DIRECTORY ${RUNTIME_GENERATED}
    DEPENDS ${RUNTIME_OBJECT_PATHS}
)
add_custom_command(
    OUTPUT ${RUNTIME_GENERATED}/machine_code.cpp
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/embed_bytes.py ${RUNTIME_GENERATED}/runtime.lib
        ${RUNTIME_GENERATED}/machine_code.cpp runtime/machine_code.h machineCodeLibrary
    DEPENDS ${RUNTIME_GENERATED}/runtime.lib ${CMAKE_SOURCE_DIR}/tools/embed_bytes.py
)
add_library(runtime_machine_code STATIC ${RUNTIME_GENERATED}/machine_code.cpp)

# The files written in Caracal: Window (docs/architecture/desktop-window.md), animate (docs/architecture/animate.md).
foreach(name window animate)
    add_custom_command(
        OUTPUT ${RUNTIME_GENERATED}/${name}_car.cpp
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/embed_bytes.py ${CMAKE_CURRENT_SOURCE_DIR}/${name}.car
            ${RUNTIME_GENERATED}/${name}_car.cpp runtime/car_files.h ${name}Car
        DEPENDS ${name}.car ${CMAKE_SOURCE_DIR}/tools/embed_bytes.py
    )
endforeach()
add_library(runtime_car_files STATIC ${RUNTIME_GENERATED}/window_car.cpp ${RUNTIME_GENERATED}/animate_car.cpp)
