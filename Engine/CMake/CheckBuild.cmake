# Fails when Library, a static library of the build, is not a thin archive. A thin archive lists
# its object files instead of copying them, so remaking it after a change writes a few kilobytes.
# One library is enough: every static library is made with the same archiver command. When
# Library is not built yet the check is skipped.
#
#   cmake -DLibrary=<libCore.a> -P CheckBuild.cmake

if(NOT EXISTS "${Library}")
    message(STATUS "CheckBuild: ${Library} is not built; skipped")
    cmake_language(EXIT 77)
endif()

# A thin archive starts with "!<thin>\n" where a full one starts with "!<arch>\n"
file(READ "${Library}" Magic LIMIT 8 HEX)
if(NOT Magic STREQUAL "213c7468696e3e0a")
    message(FATAL_ERROR "CheckBuild: ${Library} is not a thin archive")
endif()
message(STATUS "CheckBuild: static libraries are thin archives")
