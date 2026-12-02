# Unicode's tables, generated at build time (docs/architecture/unicode.md) from the Unicode Character Database, which
# tools/fetch_ucd.py downloads at configure time, pinned and checked, once for every build folder (the user's go,
# docs/design/building.md). Each table is a header and a source in build/<preset>/generated/unicode, included as
# "unicode/name_class.h".
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(UCD_PARENT ${CMAKE_SOURCE_DIR}/build/third_party)
set(UCD ${UCD_PARENT}/UCD)
execute_process(
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/fetch_ucd.py ${UCD_PARENT}
    COMMAND_ERROR_IS_FATAL ANY
)

set(GENERATED ${CMAKE_BINARY_DIR}/generated/unicode)
set(GENERATOR
    ${CMAKE_SOURCE_DIR}/tools/generate_unicode.py
    ${CMAKE_SOURCE_DIR}/tools/unicode_data.py
    ${CMAKE_SOURCE_DIR}/tools/code_point_trie.py
)
set(UCD_FILES
    ${UCD}/DerivedCoreProperties.txt
    ${UCD}/UnicodeData.txt
    ${UCD}/DerivedNormalizationProps.txt
    ${UCD}/EastAsianWidth.txt
    ${UCD}/HangulSyllableType.txt
)
add_custom_command(
    OUTPUT ${GENERATED}/name_class.h ${GENERATED}/name_class.cpp
        ${GENERATED}/normalization.h ${GENERATED}/normalization.cpp
        ${GENERATED}/superscript_bases.h ${GENERATED}/superscript_bases.cpp
        ${GENERATED}/screen_width.h ${GENERATED}/screen_width.cpp
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/generate_unicode.py ${UCD} ${GENERATED}
    DEPENDS ${GENERATOR} ${UCD_FILES}
)

add_library(unicode STATIC
    ${GENERATED}/name_class.cpp
    ${GENERATED}/normalization.cpp
    ${GENERATED}/superscript_bases.cpp
    ${GENERATED}/screen_width.cpp
    nfc.cpp
    look_alikes.cpp
    utf8.cpp
    superscripts.cpp
)
target_include_directories(unicode PUBLIC ${CMAKE_BINARY_DIR}/generated)
