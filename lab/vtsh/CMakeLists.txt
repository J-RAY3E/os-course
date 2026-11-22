cmake_minimum_required(VERSION 3.12)

project(
    vtsh
    VERSION 0.1
    DESCRIPTION "VT Shell"
    LANGUAGES C
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

enable_testing()

add_test(
    NAME vtsh_python_tests
    COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${CMAKE_SOURCE_DIR}/test -p "test_*.py" -v
)

add_subdirectory(bin)
add_subdirectory(lib)
