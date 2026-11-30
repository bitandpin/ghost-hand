cmake_minimum_required(VERSION 3.20)
project(ghost_hand_host_tests CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(FIRMWARE_DIR ${CMAKE_CURRENT_LIST_DIR}/../../main)

add_executable(host_tests
    test_main.cpp
    ${FIRMWARE_DIR}/debounce.cpp
    ${FIRMWARE_DIR}/gesture.cpp
    ${FIRMWARE_DIR}/home_path.cpp
)
target_include_directories(host_tests PRIVATE stubs ${FIRMWARE_DIR})
target_compile_options(host_tests PRIVATE
    -Wall -Wextra -Wshadow -Werror
    -fsanitize=address,undefined -fno-sanitize-recover=all
)
target_link_options(host_tests PRIVATE -fsanitize=address,undefined)

enable_testing()
add_test(NAME host_tests COMMAND host_tests)
