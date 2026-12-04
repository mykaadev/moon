# Writes a SPIR-V file as a C++ header with its words in an array, so a program carries its
# shaders inside it
#   cmake -DInput=<file.spv> -DOutput=<file.h> -DName=<array name> -P EmbedSpirv.cmake
file(READ "${Input}" Bytes HEX)
string(LENGTH "${Bytes}" Length)
set(Words "")
set(Index 0)
while(Index LESS Length)
    # SPIR-V words are little-endian: the four bytes of each word in reverse order
    string(SUBSTRING "${Bytes}" ${Index} 2 Byte0)
    math(EXPR Next "${Index} + 2")
    string(SUBSTRING "${Bytes}" ${Next} 2 Byte1)
    math(EXPR Next "${Index} + 4")
    string(SUBSTRING "${Bytes}" ${Next} 2 Byte2)
    math(EXPR Next "${Index} + 6")
    string(SUBSTRING "${Bytes}" ${Next} 2 Byte3)
    string(APPEND Words "0x${Byte3}${Byte2}${Byte1}${Byte0}u,")
    math(EXPR Index "${Index} + 8")
endwhile()
file(WRITE "${Output}" "#pragma once\n// Made from ${Input} while building\n#include <cstdint>\ninline constexpr uint32_t ${Name}[] = {${Words}};\n")
