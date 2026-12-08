add_executable(
    vtsh
    ../src/main.c
    ../src/parser.c
    ../src/execute.c
    ../src/resolver.c
    ../src/builtins.c
    ../src/process_manager.c
)

target_compile_definitions(
    vtsh
    PRIVATE
    _POSIX_C_SOURCE=200809L
    _XOPEN_SOURCE=700
)

target_include_directories(
    vtsh
    PUBLIC
    .
    ../src
)

add_custom_command(TARGET vtsh POST_BUILD 
    COMMAND  ${CMAKE_COMMAND} -E create_symlink
    $<TARGET_FILE:vtsh> ${CMAKE_BINARY_DIR}/shell
    )