add_executable(test_init)
target_sources(test_init PRIVATE "main.c" "test_registry.h")
target_link_libraries(test_init
    PRIVATE
        src_lib
        Freetype::Freetype
        glad_gl_core_33
        glfw
)

function(AddTest op)
    add_test(NAME ${op} COMMAND test_init ${op})
endfunction()

AddTest(test_hash_table)
AddTest(test_data_buffer)

