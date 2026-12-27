cmake_minimum_required(VERSION 3.22.1)
project(RogueliteDungeon LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# SDL2 and SDL2_ttf are downloaded by the GitHub Actions workflow
# into <project-root>/native/.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2TTF_TESTS OFF CACHE BOOL "" FORCE)

set(NATIVE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../native")

if(NOT EXISTS "${NATIVE_ROOT}/SDL/CMakeLists.txt")
    message(FATAL_ERROR "SDL2 source not found at ${NATIVE_ROOT}/SDL. Check the GitHub Actions SDL download step.")
endif()
if(NOT EXISTS "${NATIVE_ROOT}/SDL_ttf/CMakeLists.txt")
    message(FATAL_ERROR "SDL2_ttf source not found at ${NATIVE_ROOT}/SDL_ttf. Check the GitHub Actions SDL_ttf download step.")
endif()

add_subdirectory("${NATIVE_ROOT}/SDL" "${CMAKE_BINARY_DIR}/SDL2")
add_subdirectory("${NATIVE_ROOT}/SDL_ttf" "${CMAKE_BINARY_DIR}/SDL2_ttf")

add_library(main SHARED main.cpp)

target_include_directories(main PRIVATE
    "${NATIVE_ROOT}/SDL/include"
    "${NATIVE_ROOT}/SDL_ttf"
)

target_link_libraries(main PRIVATE
    SDL2
    SDL2_ttf
    android
    log
)
