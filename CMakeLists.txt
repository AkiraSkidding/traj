cmake_minimum_required(VERSION 3.16)
project(RacingAI VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Source files
file(GLOB_RECURSE SOURCES "src/*.cpp")
file(GLOB_RECURSE HEADERS "include/*.h")

# Build as standalone executable (no injection needed)
add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# Link Windows libraries for overlay rendering and input
target_link_libraries(${PROJECT_NAME} PRIVATE
    user32
    gdi32
)

# Output naming
set_target_properties(${PROJECT_NAME} PROPERTIES
    OUTPUT_NAME "racing_ai"
)
