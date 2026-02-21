cmake_minimum_required(VERSION 4.0)
project(concord)

# Load external deps
find_package(Freetype 2.14.1 REQUIRED)
find_package(glfw3 3.4 REQUIRED)

# Build OpenGL api with glad
set(GLAD_SOURCES_DIR "${PROJECT_SOURCE_DIR}/tools/glad/")
add_subdirectory("${GLAD_SOURCES_DIR}/cmake" glad_cmake)
glad_add_library(glad_gl_core_33 REPRODUCIBLE API gl:core=3.3)

# Configure main executable
add_executable(concord)
target_sources(concord PRIVATE "src/main.c")

add_subdirectory(src)

target_include_directories(concord PRIVATE ${FREETYPE_INCLUDE_DIRS})
target_link_libraries(concord
    PRIVATE
        src_lib
        Freetype::Freetype
        glad_gl_core_33
        glfw
)
