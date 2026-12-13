if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(NOT DEFINED APP_EXE OR NOT EXISTS "${APP_EXE}")
    message(FATAL_ERROR "CopyRuntimeDlls.cmake: APP_EXE not found: '${APP_EXE}'")
endif()

if(NOT DEFINED APP_DIR)
    get_filename_component(APP_DIR "${APP_EXE}" DIRECTORY)
endif()

set(_SEARCH_DIRS "${APP_DIR}")
if(DEFINED EXTRA_DIRS AND NOT "${EXTRA_DIRS}" STREQUAL "")
    list(APPEND _SEARCH_DIRS ${EXTRA_DIRS})
endif()

set(_LIBS "")
if(DEFINED EXTRA_LIBS AND NOT "${EXTRA_LIBS}" STREQUAL "")
    foreach(_lib IN LISTS EXTRA_LIBS)
        if(EXISTS "${_lib}")
            list(APPEND _LIBS "${_lib}")
        endif()
    endforeach()
endif()

file(GET_RUNTIME_DEPENDENCIES
    EXECUTABLES "${APP_EXE}"
    LIBRARIES ${_LIBS}
    RESOLVED_DEPENDENCIES_VAR _RESOLVED_DEPS
    UNRESOLVED_DEPENDENCIES_VAR _UNRESOLVED_DEPS
    DIRECTORIES ${_SEARCH_DIRS}
    PRE_EXCLUDE_REGEXES
        "^api-ms-"
        "^ext-ms-"
        "^[Vv][Uu][Ll][Kk][Aa][Nn]-1\\.[Dd][Ll][Ll]$"
    POST_EXCLUDE_REGEXES
        "^[A-Za-z]:[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\]"
        ".*[/\\\\][Vv][Uu][Ll][Kk][Aa][Nn]-1\\.[Dd][Ll][Ll]$"
)

foreach(_dep IN LISTS _RESOLVED_DEPS)
    get_filename_component(_dep_name "${_dep}" NAME)
    set(_dst "${APP_DIR}/${_dep_name}")
    if(NOT EXISTS "${_dst}")
        message(STATUS "Copying runtime DLL: ${_dep_name}")
    endif()
    file(COPY_FILE "${_dep}" "${_dst}" ONLY_IF_DIFFERENT)
endforeach()

if(_UNRESOLVED_DEPS)
    message(WARNING "Unresolved runtime DLL dependencies: ${_UNRESOLVED_DEPS}")
endif()
