file(GLOB_RECURSE APPLICATION_SOURCES
    CONFIGURE_DEPENDS
    src/*.cpp
    src/*.c
)

# Add Windows resource file (.rc) for Taskbar icon
if(WIN32)
    list(APPEND APPLICATION_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/app_icon.rc")
endif()

add_executable(application 
    ${APPLICATION_SOURCES}
)

target_include_directories(application
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(application
    PRIVATE
        olia
        MINIZIP::minizip
        comdlg32
        ole32
)

add_custom_command(TARGET application POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:olia>
        $<TARGET_FILE_DIR:application>
)

if(TARGET minizip)
    get_target_property(_MINIZIP_TYPE minizip TYPE)
    if(_MINIZIP_TYPE STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET application POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:minizip>
                $<TARGET_FILE_DIR:application>
        )
    endif()
endif()

if(WIN32)
    get_filename_component(_COMPILER_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(_RUNTIME_SEARCH_DIRS "${_COMPILER_BIN_DIR};$<TARGET_FILE_DIR:olia>")
    set(_RUNTIME_EXTRA_LIBS "$<TARGET_FILE:olia>")

    if(TARGET minizip)
        get_target_property(_MINIZIP_TYPE minizip TYPE)
        if(_MINIZIP_TYPE STREQUAL "SHARED_LIBRARY")
            string(APPEND _RUNTIME_SEARCH_DIRS ";$<TARGET_FILE_DIR:minizip>")
            string(APPEND _RUNTIME_EXTRA_LIBS ";$<TARGET_FILE:minizip>")
        endif()
    endif()

    add_custom_command(TARGET application POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            -DAPP_EXE=$<TARGET_FILE:application>
            -DAPP_DIR=$<TARGET_FILE_DIR:application>
            "-DEXTRA_DIRS=${_RUNTIME_SEARCH_DIRS}"
            "-DEXTRA_LIBS=${_RUNTIME_EXTRA_LIBS}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyRuntimeDlls.cmake"
        COMMENT "Copying runtime DLL dependencies to $<TARGET_FILE_DIR:application>..."
    )
endif()

# Windows
if(WIN32)
    if(MINGW)
        target_link_options(application PRIVATE
            -static-libgcc
            -static-libstdc++
        )
    endif()

    # Hide console window for GUI application
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_link_options(application PRIVATE
            -mwindows
        )
    endif()
endif()