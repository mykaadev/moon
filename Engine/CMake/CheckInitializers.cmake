# Fails when a source file or a guide makes a value with braces. Braces are for lists only.
# Use the type's constructor, or a variable that is written to:
#
#   FColor Tint;
#   FVector2 Size = FVector2(1.0f, 1.0f);
#   FCommandDesc Save = FCommandDesc("file.save", "Save");
#   Save.Category = "File";
#
#   cmake -DEngine=<engine folder> -P CheckInitializers.cmake

# A field named with a dot inside braces; a variable with braces after its name; a type with
# braces after it
set(Named "[{,][ \t]*\\.[A-Za-z_][A-Za-z0-9_.]*[ \t]*(=[^=]|=$|{)|^[ \t]*\\.[A-Za-z_][A-Za-z0-9_.]*[ \t]*(=[^=].*[^;]$|=$|{)")
set(Variable "^[ \t/]*[A-Za-z_][A-Za-z0-9_:<>,* ]* [A-Za-z_][A-Za-z0-9_]*{")
set(Temporary "(^|[^A-Za-z0-9_:<])F[A-Z][A-Za-z0-9_]*{")

# A C struct of a library as a local variable is zero, because the build sets locals to zero
# (-ftrivial-auto-var-init). GCC leaves out a variable that the function returns by name, so that one
# is set where it is declared: VkImageMemoryBarrier2 Barrier = VkImageMemoryBarrier2();
set(Struct "^[ \t]+(Vk|Vma|b2|b3|SDL_|cgltf_)[A-Za-z0-9_]* ([A-Za-z_][A-Za-z0-9_]*);$")
set(Return "^[ \t]+return ([A-Za-z_][A-Za-z0-9_]*);$")

set(Failures "")
set(Checked 0)
foreach(Folder Source Templates Docs/Technical ../Projects)
    file(GLOB_RECURSE Files "${Engine}/${Folder}/*.h" "${Engine}/${Folder}/*.cpp" "${Engine}/${Folder}/*.md")
    list(FILTER Files EXCLUDE REGEX "/(Intermediate|Binaries|Saved|Generated|ThirdParty)/")
    foreach(File IN LISTS Files)
        math(EXPR Checked "${Checked} + 1")
        file(STRINGS "${File}" Lines REGEX "${Named}|${Variable}|${Temporary}")
        foreach(Line IN LISTS Lines)
            # Text in quotes may hold braces, and the templates write {{ProjectName}} in names
            string(REPLACE "{{ProjectName}}" "Name" Line "${Line}")
            string(REGEX REPLACE "\"[^\"]*\"" "" Code "${Line}")
            if(Code MATCHES "${Named}|${Variable}|${Temporary}")
                string(STRIP "${Line}" Line)
                string(APPEND Failures "\n  ${File}: ${Line}")
            endif()
        endforeach()

        # From each "}" at the start of a line on, another function starts
        file(STRINGS "${File}" Lines REGEX "${Struct}|${Return}|^}")
        set(Structs "")
        foreach(Line IN LISTS Lines)
            if(Line MATCHES "${Struct}")
                list(APPEND Structs "${CMAKE_MATCH_2}")
            elseif(Line MATCHES "${Return}")
                if("${CMAKE_MATCH_1}" IN_LIST Structs)
                    string(APPEND Failures "\n  ${File}: ${CMAKE_MATCH_1} is returned and not set to zero")
                endif()
            else()
                set(Structs "")
            endif()
        endforeach()
    endforeach()
endforeach()
if(Checked EQUAL 0)
    message(FATAL_ERROR "CheckInitializers: no file to check in ${Engine}")
endif()
if(Failures)
    message(NOTICE "${Failures}")
    message(FATAL_ERROR "CheckInitializers: fix the lines above. Make a value with a constructor, or with a variable that is written to")
endif()
message(STATUS "CheckInitializers: ${Checked} files are clean")
