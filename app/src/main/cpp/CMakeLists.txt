cmake_minimum_required(VERSION 3.22.1)
project(RogueliteDungeon LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# SDL2 and SDL2_ttf are downloaded by the GitHub Actions workflow.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../../../native/SDL SDL2-build)

set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../../../native/SDL_ttf SDL2_ttf-build)

add_library(main SHARED main.cpp)
target_include_directories(main PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../../../native/SDL/include
    ${CMAKE_CURRENT_LIST_DIR}/../../../../native/SDL_ttf
)
target_link_libraries(main PRIVATE SDL2 SDL2_ttf)
