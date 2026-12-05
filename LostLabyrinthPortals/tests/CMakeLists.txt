# Tests for the engine-free part of the game (Source/game, Source/pb). No Axmol needed:
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
# Not part of the game build (the game's CMakeLists only globs Source/).
cmake_minimum_required(VERSION 3.22)
project(LostLabyrinthTests CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Source)
file(GLOB GAME_SOURCES ${SRC_DIR}/game/*.cpp ${SRC_DIR}/pb/*.cpp)

add_executable(ll_tests tests.cpp ${GAME_SOURCES})
target_include_directories(ll_tests PRIVATE ${SRC_DIR})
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
