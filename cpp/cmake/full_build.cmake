# Full build (FL_FULL_BUILD=ON): when the embedded SoundFont subset is missing, download GeneralUser GS
# 2.0.3 from its official repository and make the subset with tools/build_soundfont.py from the
# committed note list (dist/soundfont/used-notes.json): no game files needed. Needs Python 3 and
# ffmpeg on the build host. See docs/build/soundfont.md.
set(FL_GUGS_URL
    "https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/97049183643d5fc5a9322a69c5b09efb667c6c3a/GeneralUser-GS.sf2")
set(FL_GUGS_SHA256 "9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe")

# fl_full_build_soundfont(<output .sf2.zlib> [<note list>]): the list defaults to the shared
# dist/soundfont/used-notes.json; a game with its own (used-notes-<id>.json) gets its own subset.
function(fl_full_build_soundfont output)
    set(notes "${CMAKE_CURRENT_SOURCE_DIR}/dist/soundfont/used-notes.json")
    if(ARGC GREATER 1)
        set(notes "${ARGV1}")
    endif()
    if(EXISTS "${output}")
        return()
    endif()
    # Host tools: cross toolchains restrict program lookup to their sysroot.
    if(CMAKE_HOST_WIN32)  # python3.exe there is often the Microsoft Store stub
        find_program(FL_HOST_PYTHON NAMES py python python3 NO_CMAKE_FIND_ROOT_PATH)
    else()
        find_program(FL_HOST_PYTHON NAMES python3 python NO_CMAKE_FIND_ROOT_PATH)
    endif()
    find_program(FL_FFMPEG ffmpeg NO_CMAKE_FIND_ROOT_PATH)
    if(NOT FL_HOST_PYTHON OR NOT FL_FFMPEG)
        message(FATAL_ERROR "FL_FULL_BUILD needs Python 3 and ffmpeg on PATH (docs/build/soundfont.md)")
    endif()
    get_filename_component(dir "${output}" DIRECTORY)
    set(source "${dir}/GeneralUser-GS.sf2")
    if(NOT EXISTS "${source}")
        message(STATUS "Full build: downloading GeneralUser GS 2.0.3 (32 MB)")
        file(DOWNLOAD "${FL_GUGS_URL}" "${source}.part" EXPECTED_HASH SHA256=${FL_GUGS_SHA256} STATUS status)
        list(GET status 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE "${source}.part")
            message(FATAL_ERROR "GeneralUser GS download failed: ${status}")
        endif()
        file(RENAME "${source}.part" "${source}")
    endif()
    message(STATUS "Full build: making the embedded SoundFont subset")
    get_filename_component(stem "${output}" NAME_WE)
    execute_process(
        COMMAND "${FL_HOST_PYTHON}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/build_soundfont.py"
            --used "${notes}" --source "${source}"
            --ffmpeg "${FL_FFMPEG}" --output "${dir}/${stem}.sf2"
        RESULT_VARIABLE result)
    if(NOT result EQUAL 0 OR NOT EXISTS "${output}")
        message(FATAL_ERROR "SoundFont subset generation failed")
    endif()
endfunction()

# Run as a script, once, on any host: cmake -P cpp/cmake/full_build.cmake
# (PortMaster's container has no ffmpeg; every later configure finds the file).
if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    get_filename_component(CMAKE_CURRENT_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
    fl_full_build_soundfont("${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfont/fishlabs.sf2.zlib")
    message(STATUS "SoundFont subset: ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfont/fishlabs.sf2.zlib")
    # The games with their own note list (used-notes-<id>.json): <id>.sf2.zlib.
    file(GLOB lists "${CMAKE_CURRENT_SOURCE_DIR}/dist/soundfont/used-notes-*.json")
    foreach(list ${lists})
        string(REGEX REPLACE ".*/used-notes-(.*)\\.json$" "\\1" id "${list}")
        fl_full_build_soundfont("${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfont/${id}.sf2.zlib" "${list}")
        message(STATUS "SoundFont subset: ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfont/${id}.sf2.zlib")
    endforeach()
endif()
