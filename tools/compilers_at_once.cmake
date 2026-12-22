# How many compilers run at once on this computer: the number in compilers-at-once.txt at the repo's root, git-ignored,
# as each computer has its own (the user's choice, Dec 22 2026; docs/architecture/build.md). Without the file, as many
# as Ninja likes. Tested by tools/test_compilers_at_once.py.
#
# A Ninja pool, so the limit holds however a build is started. CMake puts compiling and linking in it; a custom command
# that compiles takes ${IN_COMPILERS_POOL}.
set(COMPILERS_AT_ONCE_FILE ${CMAKE_SOURCE_DIR}/compilers-at-once.txt)
if(EXISTS ${COMPILERS_AT_ONCE_FILE})
    # A changed number counts at the next build.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${COMPILERS_AT_ONCE_FILE})
    file(READ ${COMPILERS_AT_ONCE_FILE} COMPILERS_AT_ONCE)
    string(STRIP "${COMPILERS_AT_ONCE}" COMPILERS_AT_ONCE)
    if(NOT COMPILERS_AT_ONCE MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "compilers-at-once.txt holds \"${COMPILERS_AT_ONCE}\", not a whole number from 1.")
    endif()
    message(STATUS "At most ${COMPILERS_AT_ONCE} compilers at once (compilers-at-once.txt)")
    set_property(GLOBAL PROPERTY JOB_POOLS compilers=${COMPILERS_AT_ONCE})
    set(CMAKE_JOB_POOL_COMPILE compilers)
    set(CMAKE_JOB_POOL_LINK compilers)
    set(IN_COMPILERS_POOL JOB_POOL compilers)
endif()
