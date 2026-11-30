cmake_minimum_required(VERSION 3.18)
project(fishlabs-recomp VERSION 0.8.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
endif()

option(FL_FETCH_DEPS "Download and statically build zlib (and SDL2 unless FL_FETCH_SDL=OFF)" OFF)
option(FL_FETCH_SDL "With FL_FETCH_DEPS, also build SDL2" ON)
option(FL_BUILD_SDL "Build the SDL2 / OpenGL front end and the games" ON)
option(FL_PORTMASTER "PortMaster aarch64 build (GLES2, fullscreen)" OFF)
# GLSL backend: GLES2 contexts (Switch, PortMaster); ON on desktop tests it against GL 2.0.
if(NINTENDO_SWITCH OR FL_PORTMASTER)
    set(FL_GL_SHADERS_DEFAULT ON)
else()
    set(FL_GL_SHADERS_DEFAULT OFF)
endif()
option(FL_GL_SHADERS "Draw with the GLSL backend instead of fixed-function GL" ${FL_GL_SHADERS_DEFAULT})

# ---------------------------------------------------------------- dependencies
if(NINTENDO_SWITCH)
    set(FL_PORTLIBS "$ENV{DEVKITPRO}/portlibs/switch")
    find_package(ZLIB REQUIRED)
    find_package(SDL2 CONFIG REQUIRED PATHS "${FL_PORTLIBS}/lib/cmake/SDL2" NO_DEFAULT_PATH)
elseif(FL_FETCH_DEPS)
    include(FetchContent)
    FetchContent_Declare(zlib
        URL https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
        URL_HASH SHA256=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23)
    set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(zlib)
    target_include_directories(zlibstatic PUBLIC "${zlib_SOURCE_DIR}" "${zlib_BINARY_DIR}")
    add_library(ZLIB::ZLIB ALIAS zlibstatic)
    if(FL_BUILD_SDL)
        if(FL_FETCH_SDL)
            FetchContent_Declare(SDL2
                URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
            set(SDL_SHARED OFF CACHE BOOL "" FORCE)
            set(SDL_STATIC ON CACHE BOOL "" FORCE)
            set(SDL_TEST OFF CACHE BOOL "" FORCE)
            set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
            FetchContent_MakeAvailable(SDL2)
        else()
            find_package(SDL2 REQUIRED)
        endif()
    endif()
else()
    find_package(ZLIB REQUIRED)
    if(FL_BUILD_SDL)
        find_package(SDL2 REQUIRED)
    endif()
endif()

# ---------------------------------------------------------------- engine
# Shared by DEEP, Galaxy on Fire 1 and 2: JAR access, MIDP shim, Mascot Capsule micro3D.
add_library(fishlabs_engine STATIC
    engine/core/jar.cpp
    engine/core/file_io.cpp
    engine/core/classfile.cpp
    engine/micro3d/model.cpp
    engine/micro3d/texture.cpp
    engine/micro3d/graphics3d.cpp
    engine/midp/image.cpp
    engine/midp/graphics.cpp)
target_include_directories(fishlabs_engine PUBLIC engine third_party)
target_link_libraries(fishlabs_engine PUBLIC ZLIB::ZLIB)

if(NOT VITA AND NOT NINTENDO_SWITCH AND NOT FL_PORTMASTER AND NOT PSP AND NOT NINTENDO_3DS)
    add_executable(fl_inspect tools/inspect.cpp)
    target_link_libraries(fl_inspect PRIVATE fishlabs_engine)
endif()

if(NOT FL_BUILD_SDL)
    return()
endif()

if(TARGET SDL2::SDL2-static)
    set(FL_SDL SDL2::SDL2-static)
else()
    set(FL_SDL SDL2::SDL2)
endif()

# ---------------------------------------------------------------- audio
# AMR-NB decoder (opencore-amr 0.1.6, Apache-2.0): only the decoder sources, compiled as C++.
file(GLOB FL_AMRNB_SOURCES CONFIGURE_DEPENDS third_party/opencore-amrnb/*.cpp)
add_library(opencore_amrnb STATIC ${FL_AMRNB_SOURCES})
target_include_directories(opencore_amrnb PUBLIC third_party/opencore-amrnb)
target_compile_definitions(opencore_amrnb PRIVATE DISABLE_AMRNB_ENCODER)
if(MSVC)
    target_compile_options(opencore_amrnb PRIVATE /w)
else()
    target_compile_options(opencore_amrnb PRIVATE -w)
endif()

# Compressed SoundFont subset (tools/build_soundfont.py from GeneralUser GS) built into every game:
# MIDI music unless a full soundfont.sf2 / GeneralUser-GS.sf2 lies next to the game. Local file, not in git.
set(FL_SOUNDFONT_ZLIB "${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfont/fishlabs.sf2.zlib" CACHE FILEPATH
    "Compressed SoundFont embedded in the games")
option(FL_FULL_BUILD "Download GeneralUser GS and make the embedded SoundFont when it is missing" OFF)
if(FL_FULL_BUILD)
    include(cmake/full_build.cmake)
    fl_full_build_soundfont("${FL_SOUNDFONT_ZLIB}")
endif()
set(FL_SOUNDFONT_SOURCES)
if(EXISTS "${FL_SOUNDFONT_ZLIB}")
    if(MSVC)
        configure_file(cmake/embedded_soundfont.rc.in "${CMAKE_CURRENT_BINARY_DIR}/embedded_soundfont.rc" @ONLY)
        set(FL_SOUNDFONT_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/embedded_soundfont.rc")
    else()
        enable_language(ASM)
        configure_file(cmake/embedded_soundfont.S.in "${CMAKE_CURRENT_BINARY_DIR}/embedded_soundfont.S" @ONLY)
        set(FL_SOUNDFONT_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/embedded_soundfont.S")
    endif()
    set_source_files_properties(${FL_SOUNDFONT_SOURCES} PROPERTIES OBJECT_DEPENDS "${FL_SOUNDFONT_ZLIB}")
    message(STATUS "Embedded SoundFont: ${FL_SOUNDFONT_ZLIB}")
else()
    message(STATUS "Embedded SoundFont: none (-DFL_FULL_BUILD=ON makes it, docs/build/soundfont.md); MIDI needs an external .sf2")
endif()

# A game with its own note list (dist/soundfont/used-notes-<id>.json) embeds its own subset,
# assets/soundfont/<id>.sf2.zlib, in place of the shared one: RallyMaster Pro's tracks use 30
# instruments the other three games do not, which would make the shared subset four times larger
# (16 MB of samples in memory on PSP / 3DS for every game). Only with the shared one present
# (fishlabs_app's FL_EMBEDDED_SOUNDFONT).
function(fl_soundfont_sources id out)
    set(${out} "${FL_SOUNDFONT_SOURCES}" PARENT_SCOPE)
    set(notes "${CMAKE_CURRENT_SOURCE_DIR}/dist/soundfont/used-notes-${id}.json")
    if(NOT FL_SOUNDFONT_SOURCES OR NOT EXISTS "${notes}")
        return()
    endif()
    get_filename_component(dir "${FL_SOUNDFONT_ZLIB}" DIRECTORY)
    set(FL_SOUNDFONT_ZLIB "${dir}/${id}.sf2.zlib")  # shadows the cache entry for configure_file
    if(FL_FULL_BUILD)
        fl_full_build_soundfont("${FL_SOUNDFONT_ZLIB}" "${notes}")
    endif()
    if(NOT EXISTS "${FL_SOUNDFONT_ZLIB}")
        message(STATUS "Embedded SoundFont for ${id}: the shared one (no ${FL_SOUNDFONT_ZLIB}); its MIDI lacks instruments")
        return()
    endif()
    if(MSVC)
        set(src "${CMAKE_CURRENT_BINARY_DIR}/embedded_soundfont_${id}.rc")
        configure_file(cmake/embedded_soundfont.rc.in "${src}" @ONLY)
    else()
        set(src "${CMAKE_CURRENT_BINARY_DIR}/embedded_soundfont_${id}.S")
        configure_file(cmake/embedded_soundfont.S.in "${src}" @ONLY)
    endif()
    set_source_files_properties("${src}" PROPERTIES OBJECT_DEPENDS "${FL_SOUNDFONT_ZLIB}")
    message(STATUS "Embedded SoundFont for ${id}: ${FL_SOUNDFONT_ZLIB}")
    set(${out} "${src}" PARENT_SCOPE)
endfunction()

# ---------------------------------------------------------------- front end
# PSP and 3DS draw through their own GPU APIs (engine/gfx/console_backend.hpp), the rest through GL.
if(PSP OR NINTENDO_3DS)
    set(FL_GFX_SOURCES)
else()
    set(FL_GFX_SOURCES engine/gfx/gl_backend.cpp)
endif()
add_library(fishlabs_app STATIC ${FL_GFX_SOURCES} app/main.cpp app/midlet_game.cpp app/audio_device.cpp app/rumble.cpp
    app/hints.cpp app/text_input.cpp app/settings.cpp app/port_menu.cpp app/menu_input.cpp app/section_page.cpp app/port_options.cpp app/steer.cpp app/language.cpp app/messages.cpp
    engine/audio/mixer.cpp engine/jrt/lang.cpp engine/jrt/midp.cpp)
target_include_directories(fishlabs_app PUBLIC engine . third_party)
target_link_libraries(fishlabs_app PUBLIC fishlabs_engine opencore_amrnb)
if(FL_SOUNDFONT_SOURCES)
    target_compile_definitions(fishlabs_app PRIVATE FL_EMBEDDED_SOUNDFONT=1)
endif()
if(FL_GL_SHADERS)
    target_compile_definitions(fishlabs_app PUBLIC FL_GL_SHADERS=1)
endif()
if(VITA)
    target_sources(fishlabs_app PRIVATE app/touch_vita.cpp)
    target_link_libraries(fishlabs_app PUBLIC ${FL_SDL} vitaGL vitashark SceShaccCgExt mathneon taihen_stub
        SceShaccCg_stub SceKernelDmacMgr_stub SceAppMgr_stub SceCommonDialog_stub SceGxm_stub SceDisplay_stub
        SceCtrl_stub SceTouch_stub SceAudio_stub SceHid_stub SceMotion_stub SceSysmodule_stub SceIme_stub
        ScePower_stub SceAppUtil_stub SceKernelThreadMgr_stub m)
    # libstdc++ reaches pthread through weak references, which never pull archive members.
    target_link_libraries(fishlabs_app PUBLIC -Wl,--whole-archive pthread -Wl,--no-whole-archive)
elseif(PSP)
    # sceGu backend; SDL2 (pspdev) for the clock and the sound. 22 kHz audio, 512 KB thread stacks.
    target_sources(fishlabs_app PRIVATE engine/gfx/gu_backend.cpp app/console_psp.cpp)
    target_compile_definitions(fishlabs_app PUBLIC FL_LOW_POWER=1 FL_THREAD_STACK_DEFAULT_KB=512)
    target_link_libraries(fishlabs_app PUBLIC ${FL_SDL} pspgu pspge pspdisplay pspctrl psppower pspdebug pspaudio pspsdk atomic)
    # pspdev's libpthread is LTO bitcode: members pulled after the LTO pass (libstdc++'s thread.o,
    # our Thread code in the DEEP engine preview) lose pte_thread_reuse_lock and the other pte_*
    # symbols. So the whole archive goes in, and the functions used outside LTO are marked as
    # needed (-u), else LTO drops them.
    foreach(sym pthread_create pthread_detach pthread_join pthread_self pthread_equal pthread_attr_init
            pthread_attr_destroy pthread_attr_setstacksize pthread_cond_destroy pthread_cond_signal
            pthread_num_processors_np)
        target_link_options(fishlabs_app PUBLIC "LINKER:-u,${sym}")
    endforeach()
    target_link_libraries(fishlabs_app PUBLIC -Wl,--whole-archive pthread -Wl,--no-whole-archive)
elseif(NINTENDO_3DS)
    # citro3d backend with one vertex shader (picasso); SDL2 (fetched, N3DS backend) for the clock and the sound.
    ctr_add_shader_library(fl_c3d_shader engine/gfx/c3d.v.pica)
    dkp_add_embedded_binary_library(fl_c3d_shader_bin fl_c3d_shader)
    target_sources(fishlabs_app PRIVATE engine/gfx/c3d_backend.cpp app/console_3ds.cpp)
    target_compile_definitions(fishlabs_app PUBLIC FL_LOW_POWER=1 FL_THREAD_STACK_DEFAULT_KB=512)
    target_link_libraries(fishlabs_app PUBLIC fl_c3d_shader_bin ${FL_SDL} citro3d ctru)
elseif(NINTENDO_SWITCH)
    target_compile_definitions(fishlabs_app PUBLIC FL_GLES2=1)
    target_link_libraries(fishlabs_app PUBLIC ${FL_SDL} GLESv2 EGL glapi drm_nouveau)
elseif(FL_PORTMASTER)
    target_compile_definitions(fishlabs_app PUBLIC FL_GLES2=1 FL_PORTMASTER_BUILD=1)
    target_sources(fishlabs_app PRIVATE app/glibc_compat.c)
    target_link_libraries(fishlabs_app PUBLIC ${FL_SDL} GLESv2)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(fishlabs_app PUBLIC ${FL_SDL} OpenGL::GL)
endif()

# Shortcut art from the player's JAR (tools/make_art.py: logo, icon, a drawn background) into
# <build>/art/<id>/, made at configure time when the game's JAR is given. Local files in
# cpp/assets/<platform>/<id>/ win; without either the SDK's default icon is used.
find_package(Python3 COMPONENTS Interpreter)
function(fl_make_art id jar)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/art/${id}")
    set(script "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_art.py")
    set(stamp "${out}/screenshot.png")
    if(NOT jar OR NOT Python3_Interpreter_FOUND)
        return()
    endif()
    # Keyed by the JAR's path and SHA-256 too, as fl_ru_art (audit F23).
    file(SHA256 "${jar}" jar_hash)
    set(key "${jar}\n${jar_hash}\n")
    set(old_key "")
    if(EXISTS "${out}/.key")
        file(READ "${out}/.key" old_key)
    endif()
    if(NOT EXISTS "${stamp}" OR NOT old_key STREQUAL key OR "${jar}" IS_NEWER_THAN "${stamp}" OR "${script}" IS_NEWER_THAN "${stamp}")
        file(REMOVE "${out}/.key")
        execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${script}" ${id} "${jar}" "${out}" RESULT_VARIABLE rc)
        if(NOT rc EQUAL 0)
            message(WARNING "make_art failed for ${id}: default icons")
            return()
        endif()
        file(WRITE "${out}/.key" "${key}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${script}")
endfunction()

# fl_art(<var> <id> <local file under cpp/assets> <file in the art folder>): the local file, else the
# generated one, else empty.
function(fl_art var id local generated)
    set(${var} "" PARENT_SCOPE)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${local}")
        set(${var} "${CMAKE_CURRENT_SOURCE_DIR}/assets/${local}" PARENT_SCOPE)
    elseif(EXISTS "${CMAKE_CURRENT_BINARY_DIR}/art/${id}/${generated}")
        set(${var} "${CMAKE_CURRENT_BINARY_DIR}/art/${id}/${generated}" PARENT_SCOPE)
    endif()
endfunction()

# 3DS: <id>.3dsx and, when makerom and bannertool are installed, an installable <id>.cia
# (HOME Menu title; reads the JAR from sdmc:/3ds/<id>/ like the .3dsx). Art: the generated icon and
# banner, else cpp/dist/3ds (a plain sea gradient); local files in cpp/assets/3ds/<id>/ win.
# `short`: the exheader title (8 letters); `uid`: the title's unique id (one per game, so all three
# install side by side).
function(fl_add_3ds_packages id title short uid)
    fl_art(icon ${id} "3ds/${id}/icon.png" "3ds_icon.png")
    fl_art(banner ${id} "3ds/${id}/banner.png" "3ds_banner.png")
    if(NOT icon)
        set(icon "${CMAKE_CURRENT_SOURCE_DIR}/dist/3ds/icon.png")
    endif()
    if(NOT banner)
        set(banner "${CMAKE_CURRENT_SOURCE_DIR}/dist/3ds/banner.png")
    endif()
    ctr_generate_smdh(${id}.smdh NAME "${title}" DESCRIPTION "${PROJECT_NAME} ${PROJECT_VERSION}"
        AUTHOR "Fishlabs (port: ${PROJECT_NAME})" ICON "${icon}")
    ctr_create_3dsx(${id} SMDH ${id}.smdh OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${id}.3dsx")
    find_program(FL_MAKEROM makerom HINTS "$ENV{DEVKITPRO}/tools/bin" NO_CMAKE_FIND_ROOT_PATH)
    find_program(FL_BANNERTOOL bannertool HINTS "$ENV{DEVKITPRO}/tools/bin" NO_CMAKE_FIND_ROOT_PATH)
    if(NOT FL_MAKEROM OR NOT FL_BANNERTOOL)
        message(STATUS "3DS .cia skipped: needs makerom and bannertool")
        return()
    endif()
    set(sound "${CMAKE_CURRENT_SOURCE_DIR}/assets/3ds/${id}/banner.wav")
    if(NOT EXISTS "${sound}")
        set(sound "${CMAKE_CURRENT_SOURCE_DIR}/cmake/3ds/banner-silence.wav")
    endif()
    set(romfs "${CMAKE_CURRENT_BINARY_DIR}/${id}_romfs")
    file(MAKE_DIRECTORY "${romfs}")
    file(WRITE "${romfs}/README.txt" "The game JAR is built in; saves go to sdmc:/3ds/${id}/.\n")
    set(bnr "${CMAKE_CURRENT_BINARY_DIR}/${id}.bnr")
    set(cia "${CMAKE_CURRENT_BINARY_DIR}/${id}.cia")
    string(TOUPPER "${id}" code)
    add_custom_command(OUTPUT "${bnr}"
        COMMAND "${FL_BANNERTOOL}" makebanner -i "${banner}" -a "${sound}" -o "${bnr}"
        DEPENDS "${banner}" "${sound}" VERBATIM)
    add_custom_command(OUTPUT "${cia}"
        COMMAND "${FL_MAKEROM}" -f cia -o "${cia}" -target t -exefslogo -elf "$<TARGET_FILE:${id}>"
            -rsf "${CMAKE_CURRENT_SOURCE_DIR}/cmake/3ds/app.rsf" "-DAPP_ROMFS=${romfs}"
            "-DAPP_TITLE=${short}" "-DAPP_PRODUCT_CODE=CTR-H-FL${code}" "-DAPP_UNIQUE_ID=${uid}"
            -icon "${CMAKE_CURRENT_BINARY_DIR}/${id}.smdh" -banner "${bnr}"
            -major ${PROJECT_VERSION_MAJOR} -minor ${PROJECT_VERSION_MINOR} -micro ${PROJECT_VERSION_PATCH}
        DEPENDS ${id} "${bnr}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/3ds/app.rsf" VERBATIM)
    add_custom_target(${id}_cia ALL DEPENDS "${cia}")
endfunction()

# The game's JAR built into the executable: FL_JAR_<ID> compressed into
# <build>/embedded/<id>/<id>.jar.zlib (a 4-byte little-endian size, then one zlib stream) at
# configure time and linked in as SoundFont is (cmake/embedded_jar.{S,rc}.in); the game opens it
# from memory when no JAR lies next to it (app/main.cpp). Always on. A JAR next to the game still
# wins, but only the same build will do (GameInfo::class_signature): the code and the port's own
# texts and art (fl_lang_packs) come from this JAR. Without a JAR (the DEEP preview build)
# app::embedded_jar returns false. Writes the generated sources into `var`.
function(fl_embed_jar var id jar)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/embedded/${id}")
    set(FL_HAS_EMBEDDED_JAR 0)
    set(sources "${out}/embedded_jar.cpp")
    if(jar)
        set(FL_EMBED_JAR_ZLIB "${out}/${id}.jar.zlib")
        file(MAKE_DIRECTORY "${out}")
        # Rewritten only when the bytes change, so a configure does not relink every game.
        set(script "${CMAKE_CURRENT_SOURCE_DIR}/../tools/embed_jar.py")
        execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${script}" "${jar}" "${FL_EMBED_JAR_ZLIB}" RESULT_VARIABLE rc)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${jar}" "${script}")
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR "cannot compress ${jar} for ${id}")
        endif()
        set(FL_HAS_EMBEDDED_JAR 1)
        if(MSVC)
            configure_file(cmake/embedded_jar.rc.in "${out}/embedded_jar.rc" @ONLY)
            list(APPEND sources "${out}/embedded_jar.rc")
        else()
            enable_language(ASM)
            configure_file(cmake/embedded_jar.S.in "${out}/embedded_jar_data.S" @ONLY)
            list(APPEND sources "${out}/embedded_jar_data.S")
        endif()
        set_source_files_properties("${out}/embedded_jar.rc" "${out}/embedded_jar_data.S" PROPERTIES OBJECT_DEPENDS "${FL_EMBED_JAR_ZLIB}")
        file(SIZE "${FL_EMBED_JAR_ZLIB}" size)
        message(STATUS "${id}: JAR built in (${size} bytes compressed)")
    endif()
    configure_file(cmake/embedded_jar.cpp.in "${out}/embedded_jar.cpp" @ONLY)
    set(${var} ${sources} PARENT_SCOPE)
endfunction()

# fl_add_game(<id> <title> <vita title id> <3ds short title> <3ds unique id> <sources...>): one
# executable per game, packaged per platform under the game's original title; art from FL_JAR_<ID>,
# which is also built in (fl_embed_jar).
function(fl_add_game id title titleid short uid)
    string(TOUPPER "${id}" ID)
    fl_embed_jar(jar_sources ${id} "${FL_JAR_${ID}}")
    fl_soundfont_sources(${id} sf2_sources)
    add_executable(${id} ${ARGN} ${sf2_sources} ${jar_sources})
    target_link_libraries(${id} PRIVATE fishlabs_app)
    if(TARGET SDL2::SDL2main AND NOT FL_PORTMASTER)
        target_link_libraries(${id} PRIVATE SDL2::SDL2main)
    endif()
    if(WIN32)
        set_target_properties(${id} PROPERTIES WIN32_EXECUTABLE OFF)
    endif()
    if(VITA OR NINTENDO_SWITCH OR PSP OR NINTENDO_3DS OR FL_PORTMASTER)
        fl_make_art(${id} "${FL_JAR_${ID}}")
    endif()
    if(NINTENDO_SWITCH)
        find_program(FL_ELF2NRO elf2nro PATHS "$ENV{DEVKITPRO}/tools/bin" REQUIRED)
        find_program(FL_NACPTOOL nacptool PATHS "$ENV{DEVKITPRO}/tools/bin" REQUIRED)
        set(nacp "${CMAKE_CURRENT_BINARY_DIR}/${id}.nacp")
        set(nro "${CMAKE_CURRENT_BINARY_DIR}/${id}.nro")
        add_custom_command(OUTPUT "${nacp}"
            COMMAND "${FL_NACPTOOL}" --create "${title}" "Fishlabs (port: ${PROJECT_NAME})" "${PROJECT_VERSION}" "${nacp}" VERBATIM)
        fl_art(icon ${id} "switch/${id}.jpg" "switch_icon.jpg")
        if(NOT icon)
            set(icon "$ENV{DEVKITPRO}/libnx/default_icon.jpg")
        endif()
        add_custom_command(OUTPUT "${nro}"
            COMMAND "${FL_ELF2NRO}" "$<TARGET_FILE:${id}>" "${nro}" "--nacp=${nacp}" "--icon=${icon}"
            DEPENDS ${id} "${nacp}" "${icon}" VERBATIM)
        add_custom_target(${id}_nro ALL DEPENDS "${nro}")
    elseif(VITA)
        include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
        # Room for vita-elf-create's module info between the code and data segments.
        target_link_options(${id} PRIVATE "-Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/cmake/vita_gap.ld")
        set_property(TARGET ${id} APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/vita_gap.ld")
        vita_create_self(${id}.self ${id} UNSAFE)
        # icon0 128x128 and the LiveArea (bg 840x500, startup 280x158): 8-bit indexed PNGs.
        set(art)
        foreach(f icon0.png livearea/contents/bg.png livearea/contents/startup.png)
            get_filename_component(name "${f}" NAME_WE)
            fl_art(src ${id} "vita/${id}/sce_sys/${f}" "vita_${name}.png")
            if(src)
                list(APPEND art FILE "${src}" "sce_sys/${f}")
            endif()
        endforeach()
        if(art MATCHES "bg.png")
            set(template "${CMAKE_CURRENT_SOURCE_DIR}/assets/vita/${id}/sce_sys/livearea/contents/template.xml")
            if(NOT EXISTS "${template}")
                set(template "${CMAKE_CURRENT_SOURCE_DIR}/dist/vita/template.xml")
            endif()
            list(APPEND art FILE "${template}" "sce_sys/livearea/contents/template.xml")
        endif()
        # Other Vita ports of these games are installed under the usual names: the J2ME ports get
        # their own title IDs and names (ux0:data/<name>/, app/platform.hpp fl_data_folder).
        set(vita_ids deep FLJM00001 gof1 FLJM00002 gof2 FLJM00003 rally FLJM00004)
        set(vita_names deep Deep_j2me gof1 GoF1_j2me gof2 GoF2_j2me rally Rally_j2me)
        list(FIND vita_ids ${id} k)
        math(EXPR k "${k} + 1")
        list(GET vita_ids ${k} vita_titleid)
        list(GET vita_names ${k} vita_name)
        vita_create_vpk(${id}.vpk "${vita_titleid}" ${id}.self VERSION "0${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}0" NAME "${vita_name}" ${art})
    elseif(PSP)
        # <build>/eboot/<ID>/EBOOT.PBP (PSP/GAME/<ID>/ on the memory stick; not <build>/<ID>: on a
        # case-insensitive disk that is the executable) with the XMB icon (144x80) and background.
        set(pbp_args)
        fl_art(icon ${id} "psp/${id}/icon0.png" "psp_icon0.png")
        fl_art(pic1 ${id} "psp/${id}/pic1.png" "psp_pic1.png")
        if(icon)
            list(APPEND pbp_args ICON_PATH "${icon}")
        endif()
        if(pic1)
            list(APPEND pbp_args BACKGROUND_PATH "${pic1}")
        endif()
        create_pbp_file(TARGET ${id} TITLE "${title}" VERSION "0${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}0" BUILD_PRX MEMSIZE 1
            OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/eboot/${ID}" ${pbp_args})
    elseif(NINTENDO_3DS)
        # SDL_main sits in fishlabs_app (a static library) and SDL2main comes later on the line:
        # without a translated game nothing pulls main.o in first (the DEEP preview build).
        target_link_options(${id} PRIVATE "-Wl,-u,SDL_main")
        fl_add_3ds_packages(${id} "${title}" "${short}" "${uid}")
    endif()
endfunction()

# A game built from its JAR: tools/j2cpp translates the classes at configure time into the build
# folder (the translation is the game's own code: it never enters the repository).
# The port is built from the same English JAR the game runs from, under the same name:
# deep_submarine_odyssey.jar, galaxy_on_fire_3d.jar, galaxy_on_fire_2.jar (GameInfo::jar_name).
# FL_JARS_DIR: a folder holding them; FL_JAR_<ID> gives one JAR directly.
set(FL_JARS_DIR "" CACHE PATH "Folder with deep_submarine_odyssey.jar, galaxy_on_fire_3d.jar, galaxy_on_fire_2.jar")
set(FL_JAR_DEEP "" CACHE FILEPATH "DEEP JAR to translate (empty: FL_JARS_DIR/deep_submarine_odyssey.jar, else the engine preview build)")
set(FL_JAR_GOF2 "" CACHE FILEPATH "Galaxy on Fire 2 JAR to translate (empty: FL_JARS_DIR/galaxy_on_fire_2.jar, else no gof2 target)")
set(FL_JAR_GOF1 "" CACHE FILEPATH "Galaxy on Fire 1 JAR to translate (empty: FL_JARS_DIR/galaxy_on_fire_3d.jar, else no gof1 target)")
set(FL_JAR_RALLY "" CACHE FILEPATH "RallyMaster Pro 240x320 JAR to translate, the full release (empty: FL_JARS_DIR/rally_master_pro.jar, else no rally target)")
set(FL_JAR_RALLY_EN "" CACHE FILEPATH "RallyMaster Pro Connected JAR: its English text built in (empty: FL_JARS_DIR/rally_master_pro_connected.jar, else Russian only)")
set(FL_JAR_RALLY_HD "" CACHE FILEPATH "RallyMaster Pro DiRT 3 HD mod JAR: its sounds (Russian co-driver) built in (empty: FL_JARS_DIR/rally_dirt3_hd.jar, else none)")
if(FL_JARS_DIR)
    foreach(pair "DEEP;deep_submarine_odyssey.jar" "GOF1;galaxy_on_fire_3d.jar" "GOF2;galaxy_on_fire_2.jar" "RALLY;rally_master_pro.jar"
                 "RALLY_EN;rally_master_pro_connected.jar" "RALLY_HD;rally_dirt3_hd.jar")
        list(GET pair 0 g)
        list(GET pair 1 name)
        if(NOT FL_JAR_${g} AND EXISTS "${FL_JARS_DIR}/${name}")
            set(FL_JAR_${g} "${FL_JARS_DIR}/${name}")
            message(STATUS "FL_JAR_${g}: ${FL_JAR_${g}}")
        endif()
    endforeach()
endif()
# games/<id>/hooks.txt: methods the port replaces (button hints, text input; tools/j2cpp/gen.py).
function(fl_translate id jar)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/gen/${id}")
    set(hooks "${CMAKE_CURRENT_SOURCE_DIR}/games/${id}/hooks.txt")
    set(hook_args)
    if(EXISTS "${hooks}")
        set(hook_args --hooks "${hooks}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${hooks}")
    endif()
    execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/j2cpp/gen.py" "${jar}" "${out}" ${hook_args}
        RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "j2cpp failed for ${jar}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${jar}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/j2cpp/gen.py")
    include("${out}/classes.cmake")
    set(${id}_GEN_SOURCES ${J2CPP_SOURCES} PARENT_SCOPE)
    set(${id}_GEN_DIR "${out}" PARENT_SCOPE)
endfunction()

# Russian HUD art (tools/make_ru_art.py): the images with English words, redrawn from the player's
# JAR into <build>/lang/<id>/data/ at configure time; nothing from the games is in the repository.
function(fl_ru_art id jar)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/lang/${id}")
    set(script "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ru_art.py")
    set(stamp "${out}/.stamp")
    set(deps "${script}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/pngio.py")
    if(id STREQUAL "deep")
        list(APPEND deps "${CMAKE_CURRENT_SOURCE_DIR}/lang/deep/font_deep_white.overlay.png")
    endif()
    # The stamp holds the JAR's path and SHA-256: another JAR (even one with an older date) redraws
    # the art (audit F23).
    file(SHA256 "${jar}" jar_hash)
    set(key "${jar}\n${jar_hash}\n")
    set(stale FALSE)
    if(NOT EXISTS "${stamp}" OR NOT IS_DIRECTORY "${out}/data" OR "${jar}" IS_NEWER_THAN "${stamp}")
        set(stale TRUE)
    else()
        file(READ "${stamp}" old_key)
        if(NOT old_key STREQUAL key)
            set(stale TRUE)
        endif()
    endif()
    foreach(d IN LISTS deps)
        if("${d}" IS_NEWER_THAN "${stamp}")
            set(stale TRUE)
        endif()
    endforeach()
    if(stale)
        file(REMOVE_RECURSE "${out}")
        execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${script}" ${id} "${jar}" "${out}" RESULT_VARIABLE rc)
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR "make_ru_art failed for ${id}")
        endif()
        file(WRITE "${stamp}" "${key}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${deps})
endfunction()

# Language packs (cpp/app/lang_packs.hpp): the Russian texts in cpp/lang/<id>/data/ (the files at
# their paths inside the JAR: DEEP's and GoF2's fan translations, GoF1's pack from
# tools/make_gof1_ru.py) and the art fl_ru_art draws into <build>/lang/<id>/data/, built into the
# executable, so the Language option offers Russian next to the English JAR's own text. Defines
# FL_LANG_PACKS and writes <gen dir>/lang_packs.inc (an empty table when there are no files).
function(fl_lang_packs id gen_dir jar)
    fl_ru_art(${id} "${jar}")
    fl_lang_pack_files(${id} "${gen_dir}")
endfunction()

# The files of cpp/lang/<id>/data and <build>/lang/<id>/data as the game's built-in language pack
# (lang_packs.inc for lang_packs.hpp).
function(fl_lang_pack_files id gen_dir)
    set(content "")
    set(entries "")
    set(n 0)
    foreach(dir "${CMAKE_CURRENT_SOURCE_DIR}/lang/${id}" "${CMAKE_CURRENT_BINARY_DIR}/lang/${id}")
        set(files)
        if(EXISTS "${dir}/data")
            file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/data/*")
            list(SORT files)
        endif()
        foreach(f IN LISTS files)
            file(SIZE "${dir}/${f}" size)
            if(size EQUAL 0)
                continue()
            endif()
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${dir}/${f}")
            file(READ "${dir}/${f}" hex HEX)
            string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
            string(MAKE_C_IDENTIFIER "lp_${f}" var)
            string(APPEND content "static const unsigned char ${var}[] = {${hex}};\n")
            string(APPEND entries "    {0, \"${f}\", ${var}, sizeof ${var}},\n")
            math(EXPR n "${n} + 1")
        endforeach()
    endforeach()
    string(APPEND content "static const app::LangPackFile LANG_PACK_FILES[] = {\n${entries}    {-1, nullptr, nullptr, 0},\n};\n")
    file(CONFIGURE OUTPUT "${gen_dir}/lang_packs.inc" CONTENT "${content}" @ONLY)
    target_compile_definitions(${id} PRIVATE FL_LANG_PACKS=1)
    message(STATUS "${id}: ${n} language pack file(s) built in")
endfunction()

# Generated code: labels and variables the bytecode leaves unused.
function(fl_gen_options)
    if(NOT MSVC)
        set_source_files_properties(${ARGN} PROPERTIES COMPILE_OPTIONS "-w")
    else()
        set_source_files_properties(${ARGN} PROPERTIES COMPILE_OPTIONS "/w;/bigobj")
    endif()
endfunction()

if(FL_JAR_GOF2)
    fl_translate(gof2 "${FL_JAR_GOF2}")
    fl_add_game(gof2 "Galaxy on Fire 2" "FLGOF2001" "GOF2" 0xF4D40 games/gof2/gof2_jrt.cpp games/gof2/gof2_controls.cpp games/gof2/gof2_hints.cpp games/gof2/gof2_logos.cpp
        games/gof2/gof2_options.cpp ${gof2_GEN_SOURCES})
    target_include_directories(gof2 PRIVATE "${gof2_GEN_DIR}")
    fl_gen_options(${gof2_GEN_SOURCES})
    fl_lang_packs(gof2 "${gof2_GEN_DIR}" "${FL_JAR_GOF2}")
endif()

if(FL_JAR_DEEP)
    fl_translate(deep "${FL_JAR_DEEP}")
    fl_add_game(deep "Deep 3D Submarine Odyssey" "FLDEEP001" "DEEP" 0xF4D3E games/deep/deep_jrt.cpp games/deep/deep_controls.cpp
        games/deep/deep_hints.cpp games/deep/deep_language.cpp games/deep/deep_options.cpp games/deep/deep_widescreen.cpp ${deep_GEN_SOURCES})
    target_include_directories(deep PRIVATE "${deep_GEN_DIR}")
    fl_lang_packs(deep "${deep_GEN_DIR}" "${FL_JAR_DEEP}")
    if(NOT MSVC)
        # Generated code: labels and variables the bytecode leaves unused.
        set_source_files_properties(${deep_GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
    else()
        set_source_files_properties(${deep_GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "/w;/bigobj")
    endif()
else()
    fl_add_game(deep "Deep 3D Submarine Odyssey" "FLDEEP001" "DEEP" 0xF4D3E games/deep/deep_main.cpp games/deep/deep_controls.cpp)
endif()

# Galaxy on Fire 1.1.2 (Mascot Capsule, 240x320): only from the player's JAR, there is no preview build.
if(FL_JAR_GOF1)
    fl_translate(gof1 "${FL_JAR_GOF1}")
    fl_add_game(gof1 "Galaxy on Fire" "FLGOF1001" "GOF" 0xF4D3F games/gof1/gof1_jrt.cpp games/gof1/gof1_controls.cpp
                games/gof1/gof1_language.cpp games/gof1/gof1_hints.cpp games/gof1/gof1_debug.cpp games/gof1/gof1_options.cpp ${gof1_GEN_SOURCES})
    target_include_directories(gof1 PRIVATE "${gof1_GEN_DIR}")
    # The Russian language pack (tools/make_gof1_ru.py -> cpp/lang/gof1/data/gb.lang): built in when present.
    fl_lang_packs(gof1 "${gof1_GEN_DIR}" "${FL_JAR_GOF1}")
    if(NOT MSVC)
        set_source_files_properties(${gof1_GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
    else()
        set_source_files_properties(${gof1_GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "/w;/bigobj")
    endif()
endif()

# RallyMaster Pro 1.0.1 (Mascot Capsule, the 240x320 build): only from the player's JAR (docs/rally/).
if(FL_JAR_RALLY)
    fl_translate(rally "${FL_JAR_RALLY}")
    fl_add_game(rally "Rally Master Pro" "FLRALLY01" "RALLY" 0xF4D41 games/rally/rally_jrt.cpp games/rally/rally_controls.cpp games/rally/rally_widescreen.cpp games/rally/rally_hints.cpp games/rally/rally_options.cpp games/rally/rally_minigames.cpp games/rally/rally_sounds.cpp
                ${rally_GEN_SOURCES})
    target_include_directories(rally PRIVATE "${rally_GEN_DIR}")
    fl_gen_options(${rally_GEN_SOURCES})
    # English: the full release holds only Russian (data/ru.lang); the Connected release's
    # data/gb.lang has the same 193 texts in the same order. Taken from the player's JAR into the
    # build folder and built in as a language pack (docs/rally/README.md).
    set(rally_pack "${CMAKE_CURRENT_BINARY_DIR}/lang/rally")
    file(REMOVE_RECURSE "${rally_pack}/data")
    if(FL_JAR_RALLY_EN AND EXISTS "${FL_JAR_RALLY_EN}")
        file(ARCHIVE_EXTRACT INPUT "${FL_JAR_RALLY_EN}" DESTINATION "${rally_pack}" PATTERNS data/gb.lang)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FL_JAR_RALLY_EN}")
    endif()
    fl_lang_pack_files(rally "${rally_GEN_DIR}")
    # The DiRT 3 HD mod (evrih): its 20 sounds (a Russian co-driver; 16-bit PCM, 8 kHz, the game's
    # names), built in as rally_hd.inc (rally_sounds.cpp), and its track and sky textures laid out
    # as the Mascot atlases (tools/make_rally_hd.py, port/textures/<name>.png): a separate pack.
    set(rally_hd "${CMAKE_CURRENT_BINARY_DIR}/rally_hd")
    file(REMOVE_RECURSE "${rally_hd}")
    set(content "")
    set(entries "")
    if(FL_JAR_RALLY_HD AND EXISTS "${FL_JAR_RALLY_HD}")
        file(ARCHIVE_EXTRACT INPUT "${FL_JAR_RALLY_HD}" DESTINATION "${rally_hd}" PATTERNS "data/sound/fx/wav/*.wav")
        execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_rally_hd.py"
                                "${FL_JAR_RALLY}" "${FL_JAR_RALLY_HD}" "${rally_hd}/port" RESULT_VARIABLE rc)
        if(NOT rc EQUAL 0)
            message(WARNING "make_rally_hd failed: no HD textures built in")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FL_JAR_RALLY_HD}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_rally_hd.py")
        # Only the sounds are built in. The textures stay outside, as a texture pack the player
        # unpacks into the data folder (<data>/textures/<name>.png; tools/package_release.py packs
        # them as rally-hd-textures.zip from ${rally_hd}/port/textures).
        file(GLOB_RECURSE rally_files RELATIVE "${rally_hd}" "${rally_hd}/data/sound/fx/wav/*.wav")
        list(SORT rally_files)
        foreach(f IN LISTS rally_files)
            file(READ "${rally_hd}/${f}" hex HEX)
            string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
            string(MAKE_C_IDENTIFIER "hd_${f}" var)
            string(APPEND content "static const unsigned char ${var}[] = {${hex}};\n")
            string(APPEND entries "    {\"${f}\", ${var}, sizeof ${var}},\n")
        endforeach()
        list(LENGTH rally_files n)
        message(STATUS "rally: ${n} DiRT 3 HD file(s) built in")
    endif()
    file(CONFIGURE OUTPUT "${rally_GEN_DIR}/rally_hd.inc"
         CONTENT "${content}static const RallyFile RALLY_HD_FILES[] = {\n${entries}    {nullptr, nullptr, 0},\n};\n" @ONLY)
endif()
