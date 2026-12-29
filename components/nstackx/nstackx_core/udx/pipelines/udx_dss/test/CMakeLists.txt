cmake_minimum_required(VERSION 3.19)
project(udx_dss_test)

find_package(GTest REQUIRED)

file (GLOB UDX_DSS_TEST_SOURCE_FILE 
    ${CMAKE_CURRENT_LIST_DIR}/ut/*.cpp
)

add_executable(udx_dss_test ${UDX_DSS_TEST_SOURCE_FILE})
target_include_directories(udx_dss_test PUBLIC 
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/../service
)
target_link_libraries(udx_dss_test PUBLIC
    udx_dss udx_framework_stub
    GTest::GTest
    GTest::Main
    GTest::gmock
)

add_subdirectory(stub/udx_framework)
add_subdirectory(demo)
