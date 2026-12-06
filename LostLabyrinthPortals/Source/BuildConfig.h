// Lost Labyrinth: Portals - what is built into the program.
//
// Comment out a line to leave that part out (the main menu entry disappears and its code is not compiled):
//   BUILD_GAME           the game itself (main menu "Continue" / "New game", test games of the map editor)
//   BUILD_MAPEDITOR      the map editor (main menu "Map Editor", Source/game/Editor.cpp)
//   BUILD_MONSTEREDITOR  the monster editor (main menu "Monster Editor", Source/game/MonsterEditor.cpp)
//   BUILD_MESHEDITOR     the mesh editor for 3D monsters (main menu "Mesh Editor", Source/game/MeshEditor.cpp)
// At least one of them must stay on. Data loading, drawing and the settings are shared and always built.
//
// The switches can also come from the compiler (e.g. CMake target_compile_definitions): then define
// LL_BUILD_CONFIG_EXTERNAL together with the switches you want, and this file leaves them alone.
#pragma once

#ifndef LL_BUILD_CONFIG_EXTERNAL
#    define BUILD_GAME
#    define BUILD_MAPEDITOR
#    define BUILD_MONSTEREDITOR
#    define BUILD_MESHEDITOR
#endif

#if !defined(BUILD_GAME) && !defined(BUILD_MAPEDITOR) && !defined(BUILD_MONSTEREDITOR) && !defined(BUILD_MESHEDITOR)
#    error "BuildConfig.h: at least one of BUILD_GAME, BUILD_MAPEDITOR, BUILD_MONSTEREDITOR, BUILD_MESHEDITOR must be defined"
#endif

// the dialogs (text input, questions, lists, property screens) live in Editor.cpp and are used by all editors
#if defined(BUILD_MAPEDITOR) || defined(BUILD_MONSTEREDITOR) || defined(BUILD_MESHEDITOR)
#    define BUILD_EDITOR_DIALOGS
#endif
