cmake_minimum_required(VERSION 4.0)
project(concord)

# Load external deps
find_package(Freetype 2.14.1 REQUIRED)
find_package(glfw3 3.4 REQUIRED)

# Build OpenGL api with glad
include(FetchContent)
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad
    GIT_TAG        v2.0.6
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)

FetchContent_GetProperties(glad)
if(NOT glad_POPULATED)
    message("Fetching glad")
    FetchContent_MakeAvailable(glad)
    add_subdirectory("${glad_SOURCE_DIR}/cmake" glad_cmake)
    glad_add_library(glad_gl_core_33 REPRODUCIBLE API gl:core=3.3)
endif()

# Add main source library src_lib
add_subdirectory(src)

# Configure testing
enable_testing()
add_subdirectory(tests)

# Configure main executable
add_executable(concord)
target_sources(concord PRIVATE "src/main.c")

target_include_directories(concord PRIVATE ${FREETYPE_INCLUDE_DIRS})
target_link_libraries(concord
    PRIVATE
        src_lib
        Freetype::Freetype
        glad_gl_core_33
        glfw
)
