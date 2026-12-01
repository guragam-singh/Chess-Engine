cmake_minimum_required(VERSION 3.16)
project(chess_engine LANGUAGES CXX)

# Default to Release mode when no build type is specified (for single-config generators).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Core chess rules library (everything in src/ except main.cpp).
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
    src/eval.cpp
    src/nn_eval.cpp
    src/search.cpp
    src/clock.cpp
    src/opponent.cpp
    src/teach.cpp
    src/uci.cpp
    src/rating.cpp
)

target_include_directories(chesscore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Enable strict compiler warnings for our own code.
if(MSVC)
    target_compile_options(chesscore PRIVATE /W4)
else()
    target_compile_options(chesscore PRIVATE -Wall -Wextra)
endif()

if(NOT EMSCRIPTEN)
    # Command-line chess engine tool.
    add_executable(chess_engine
        src/main.cpp
    )
    target_link_libraries(chess_engine PRIVATE chesscore)
    if(MSVC)
        target_compile_options(chess_engine PRIVATE /W4)
    else()
        target_compile_options(chess_engine PRIVATE -Wall -Wextra)
    endif()

    # Automated unit and perft test runner.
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
    if(MSVC)
        target_compile_options(chess_tests PRIVATE /W4)
    else()
        target_compile_options(chess_tests PRIVATE -Wall -Wextra)
    endif()
endif()

# Fetch raylib 5.5 from its official GitHub repository.
if(EMSCRIPTEN)
    set(PLATFORM "Web" CACHE STRING "" FORCE)
endif()
include(FetchContent)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

if(EMSCRIPTEN)
    # Browser WebAssembly build via Emscripten.
    add_executable(chess_web
        gui/main_gui.cpp
        gui/app.cpp
        gui/eval_bar.cpp
        gui/eval_worker.cpp
        gui/ai_job.cpp
        gui/setup_menu.cpp
    )
    target_link_libraries(chess_web PRIVATE chesscore raylib)
    target_compile_options(chess_web PRIVATE -Wall -Wextra)
    set_target_properties(chess_web PROPERTIES
        SUFFIX ".html"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/web"
    )
    target_link_options(chess_web PRIVATE
        "-sUSE_GLFW=3"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sSTACK_SIZE=1048576"
        "-sEXPORTED_RUNTIME_METHODS=ccall,stringToNewUTF8,UTF8ToString,HEAPF32"
        "SHELL:--preload-file \"${CMAKE_CURRENT_SOURCE_DIR}/assets@assets\""
    )
else()
    # Graphical desktop chess application.
    find_package(Threads REQUIRED)
    add_executable(chess_gui
        gui/main_gui.cpp
        gui/app.cpp
        gui/eval_bar.cpp
        gui/eval_worker.cpp
        gui/ai_job.cpp
        gui/setup_menu.cpp
    )
    target_link_libraries(chess_gui PRIVATE chesscore raylib Threads::Threads)
    if(MSVC)
        target_compile_options(chess_gui PRIVATE /W4)
    else()
        target_compile_options(chess_gui PRIVATE -Wall -Wextra)
    endif()

    # Copy assets once after chesscore builds (before executables link) so parallel -j builds never race.
    add_custom_command(TARGET chesscore POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:chesscore>/assets
    )
endif()
