add_library(src_lib)

file(GLOB header_list "../include/*.h")
file(GLOB src_list "*.c")
list(REMOVE_ITEM src_list "main.c")

target_sources(src_lib
    PRIVATE
        ${src_list}
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS
            ../include
        TYPE HEADERS
        FILES
            ${header_list}
)

target_include_directories(src_lib PRIVATE ${FREETYPE_INCLUDE_DIRS})
target_link_libraries(src_lib
    PRIVATE
    Freetype::Freetype
    glad_gl_core_33
    glfw
)
