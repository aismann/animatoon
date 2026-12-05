# Tests for the engine-free part of the game (Source/game, Source/pb). Axmol itself is not built, only its
# bundled pugixml (3rdparty/pugixml) is compiled in. AX_ROOT comes from -DAX_ROOT=... or the environment
# variable that Axmol's setup sets:
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
# Not part of the game build (the game's CMakeLists only globs Source/).
cmake_minimum_required(VERSION 3.22)
project(LostLabyrinthTests CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Source)
file(GLOB GAME_SOURCES ${SRC_DIR}/game/*.cpp ${SRC_DIR}/pb/*.cpp)

if(NOT AX_ROOT)
  set(AX_ROOT "$ENV{AX_ROOT}")
endif()
if(NOT EXISTS "${AX_ROOT}/3rdparty/pugixml/pugixml.cpp")
  message(FATAL_ERROR "pugixml not found: set AX_ROOT (-DAX_ROOT=<axmol folder> or environment variable)")
endif()
add_library(ll_pugixml STATIC ${AX_ROOT}/3rdparty/pugixml/pugixml.cpp)
target_include_directories(ll_pugixml PUBLIC ${AX_ROOT}/3rdparty)

add_executable(ll_tests tests.cpp ${GAME_SOURCES})
target_include_directories(ll_tests PRIVATE ${SRC_DIR})
target_link_libraries(ll_tests PRIVATE ll_pugixml)
target_compile_definitions(ll_tests PRIVATE LL_CONTENT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Content/")
find_package(Threads REQUIRED)
target_link_libraries(ll_tests PRIVATE Threads::Threads)
option(LL_WERROR "treat warnings as errors (CI)" OFF)
if(MSVC)
  target_compile_options(ll_tests PRIVATE /W4 /utf-8 $<$<BOOL:${LL_WERROR}>:/WX>)
else()
  target_compile_options(ll_tests PRIVATE -Wall -Wextra $<$<BOOL:${LL_WERROR}>:-Werror>)
endif()

enable_testing()
add_test(NAME ll_tests COMMAND ll_tests)
