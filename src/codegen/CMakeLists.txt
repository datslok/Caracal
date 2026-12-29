# lld, part of LLVM (rule 12), linked into caracal as a library (docs/design/building.md).
add_library(codegen STATIC
    checks_ahead.cpp
    codegen.cpp
    link.cpp
    options.cpp
    stack_table.cpp
)
target_link_libraries(codegen PUBLIC lower diagnostics PRIVATE runtime lldCOFF lldCommon)
