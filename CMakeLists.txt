cmake_minimum_required(VERSION 3.16)
project(chess_engine LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(chesscore STATIC
    src/board.cpp
    src/fen.cpp
    src/attacks.cpp
    src/movegen.cpp
    src/notation.cpp
    src/perft.cpp
    src/san.cpp
    src/game.cpp
    src/pgn.cpp
    src/clock.cpp
    src/eval.cpp
    src/nn_eval.cpp
    src/search.cpp
    src/opponent.cpp
    src/teach.cpp
    src/uci.cpp
    src/rating.cpp
)

target_include_directories(chesscore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

add_executable(chess_tests
    tests/test_main.cpp
    tests/test_perft.cpp
    tests/test_pgn_san.cpp
    tests/test_eval_search.cpp
    tests/test_clock_uci.cpp
    tests/test_nn_eval.cpp
    tests/test_rating.cpp
)
target_link_libraries(chess_tests PRIVATE chesscore)

add_executable(chess_engine
    src/main.cpp
)
target_link_libraries(chess_engine PRIVATE chesscore)

include(FetchContent)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

find_package(Threads REQUIRED)
add_executable(chess_gui
    gui/main_gui.cpp
    gui/eval_bar.cpp
    gui/setup_menu.cpp
)
target_link_libraries(chess_gui PRIVATE chesscore raylib Threads::Threads)
