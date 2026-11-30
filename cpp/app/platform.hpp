// One 0/1 macro per build target; data folders per game.
#pragma once

#if defined(__SWITCH__)
#define FL_SWITCH 1
#else
#define FL_SWITCH 0
#endif
#if defined(__vita__)
#define FL_VITA 1
#else
#define FL_VITA 0
#endif
#if defined(FL_PORTMASTER_BUILD)
#define FL_PORTMASTER 1
#else
#define FL_PORTMASTER 0
#endif
#if defined(__psp__)
#define FL_PSP 1
#else
#define FL_PSP 0
#endif
#if defined(__3DS__)
#define FL_3DS 1
#else
#define FL_3DS 0
#endif
#define FL_CONSOLE (FL_SWITCH || FL_VITA || FL_PSP || FL_3DS)

#include <string>
// The game's folder under FL_DATA_ROOT. The Vita has other ports of these games installed under
// their short names (ux0:data/gof2/), so the J2ME ports take their own: Deep_j2me, GoF1_j2me,
// GoF2_j2me (the VPK's title IDs are their own too, CMakeLists.txt fl_add_game).
inline std::string fl_data_folder(const char* id) {
#if FL_VITA
    const std::string s(id);
    if (s == "deep") return "Deep_j2me";
    if (s == "gof1") return "GoF1_j2me";
    if (s == "gof2") return "GoF2_j2me";
    if (s == "rally") return "Rally_j2me";
#endif
    return id;
}
// PSP and 3DS draw with their own GPU APIs (gfx::ConsoleBackend), not OpenGL.
#define FL_OWN_GPU (FL_PSP || FL_3DS)

// Where a console keeps the JAR and saves: <root>/<game id>/ (FL_DATA_SUBDIR), or the root itself.
// PSP: the EBOOT's own folder (the working directory), whatever the player named it.
#define FL_DATA_SUBDIR (!FL_PSP)
#if FL_SWITCH
#define FL_DATA_ROOT "sdmc:/switch/"
#elif FL_VITA
#define FL_DATA_ROOT "ux0:data/"
#elif FL_3DS
#define FL_DATA_ROOT "sdmc:/3ds/"
#elif FL_PSP
#define FL_DATA_ROOT ""
#else
#define FL_DATA_ROOT ""  // desktop / PortMaster: the working folder or the folder given on the command line
#endif
