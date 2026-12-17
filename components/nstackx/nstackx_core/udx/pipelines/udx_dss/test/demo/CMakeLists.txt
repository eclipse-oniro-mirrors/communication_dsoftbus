cmake_minimum_required(VERSION 3.19)
project(udx_dss_demo)

file (GLOB UDX_DFS_DEMO_SOURCE_FILE 
    ${CMAKE_CURRENT_LIST_DIR}/dss_demo/dss_demo.cpp
)

add_executable(udx_dss_demo ${UDX_DFS_DEMO_SOURCE_FILE})
target_include_directories(udx_dss_demo PUBLIC 
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/../../include/service
    ${CMAKE_CURRENT_LIST_DIR}/../../../interfaces/inner_apis/include
)

target_link_libraries(udx_dss_demo PUBLIC udx_dss udx_framework_stub ${BINARY_TOP_DIR}/libsecurec.so)
