# Checks a finished build for what keeps rebuilds short, and fails naming what is missing:
#   - each library in Libraries is a thin archive, which lists its object files instead of
#     copying them, so remaking it after a change writes a few kilobytes
#   - the build looks for each module folder's Tests/*.cpp at every build, so a Tests/ folder
#     made later is found without configuring again
#
#   cmake -DLibraries=<a.a|b.a|> -DFolders=<dir|dir|> -DBuildDirectory=<dir> -P CheckBuild.cmake

string(REPLACE "|" ";" LibraryList "${Libraries}")
string(REPLACE "|" ";" FolderList "${Folders}")
list(FILTER LibraryList INCLUDE REGEX ".")
list(FILTER FolderList INCLUDE REGEX ".")
if(NOT LibraryList OR NOT FolderList)
    message(FATAL_ERROR "CheckBuild: no libraries or module folders were given.")
endif()

# A thin archive starts with "!<thin>\n" where a full one starts with "!<arch>\n"
set(Problems "")
foreach(Library IN LISTS LibraryList)
    if(NOT EXISTS "${Library}")
        list(APPEND Problems "${Library} is missing; build it first")
        continue()
    endif()
    file(READ "${Library}" Magic LIMIT 8 HEX)
    if(NOT Magic STREQUAL "213c7468696e3e0a")
        list(APPEND Problems "${Library} is not a thin archive")
    endif()
endforeach()

# The globs a build checks again before it starts
set(VerifyGlobs "${BuildDirectory}/CMakeFiles/VerifyGlobs.cmake")
if(EXISTS "${VerifyGlobs}")
    file(READ "${VerifyGlobs}" Globs)
else()
    set(Globs "")
endif()
foreach(Folder IN LISTS FolderList)
    string(FIND "${Globs}" "\"${Folder}/Tests/*.cpp\"" Found)
    if(Found EQUAL -1)
        list(APPEND Problems "${Folder}/Tests is not looked for at each build")
    endif()
endforeach()

if(Problems)
    list(JOIN Problems "\n  " Text)
    message(FATAL_ERROR "CheckBuild:\n  ${Text}")
endif()
list(LENGTH LibraryList LibraryCount)
message(STATUS "CheckBuild: ${LibraryCount} thin libraries, each module's Tests folder looked for at each build")
