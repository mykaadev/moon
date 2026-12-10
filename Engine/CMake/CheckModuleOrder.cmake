# Fails when a program registers a module before a module it links, directly or through others,
# or when there is no module list to check.
# Order is the file the build writes beside the module lists: ModuleLists holds Target|File pairs
# of the generated lists, and Links_<Module> the engine modules each module links
#
#   cmake -DOrder=<build>/Generated/ModuleOrder.cmake -P CheckModuleOrder.cmake

include("${Order}")

set(Failures "")
set(Checked 0)
foreach(Entry IN LISTS ModuleLists)
    string(REPLACE "|" ";" Parts "${Entry}")
    list(GET Parts 0 Target)
    list(GET Parts 1 File)
    if(NOT EXISTS "${File}")
        string(APPEND Failures "\n  ${Target}: no module list at ${File}")
        continue()
    endif()

    # The modules in the order the program registers them
    file(STRINGS "${File}" NameLines REGEX "->Name = \"[A-Za-z0-9_]+\"")
    set(Registered "")
    foreach(Line IN LISTS NameLines)
        string(REGEX REPLACE "^.*->Name = \"([A-Za-z0-9_]+)\".*$" "\\1" Module "${Line}")
        list(APPEND Registered ${Module})
    endforeach()

    foreach(Module IN LISTS Registered)
        list(FIND Registered ${Module} ModuleIndex)

        # Every module Module links, directly or through others
        set(Linked ${Links_${Module}})
        set(Index 0)
        list(LENGTH Linked Count)
        while(Index LESS Count)
            list(GET Linked ${Index} Dependency)
            foreach(Next IN LISTS Links_${Dependency})
                if(NOT Next IN_LIST Linked)
                    list(APPEND Linked ${Next})
                endif()
            endforeach()
            math(EXPR Index "${Index} + 1")
            list(LENGTH Linked Count)
        endwhile()

        foreach(Dependency IN LISTS Linked)
            list(FIND Registered ${Dependency} DependencyIndex)
            if(DependencyIndex GREATER ModuleIndex)
                string(APPEND Failures "\n  ${Target}: ${Module} registers before ${Dependency}, which it links")
            endif()
        endforeach()
    endforeach()
    math(EXPR Checked "${Checked} + 1")
endforeach()

if(Checked EQUAL 0)
    string(APPEND Failures "\n  no program has a module list to check")
endif()
if(Failures)
    message(FATAL_ERROR "CheckModuleOrder: modules out of order:${Failures}")
endif()
message(STATUS "CheckModuleOrder: ${Checked} programs register their modules after the modules they link")
