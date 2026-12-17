cmake_minimum_required(VERSION 3.19)
project(udx_framework_stub)

file(GLOB_RECURSE SRC_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)

add_library(udx_framework_stub SHARED ${SRC_FILES})
target_include_directories(
    udx_framework_stub PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${SECUREC_DIR}/include
)

add_dependencies(udx_framework_stub securec)
target_link_libraries(udx_framework_stub PUBLIC ${BINARY_TOP_DIR}/libsecurec.so)