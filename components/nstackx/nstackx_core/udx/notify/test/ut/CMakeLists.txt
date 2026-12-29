cmake_minimum_required(VERSION 3.19)

file(GLOB SRC_FILES *.cpp)

foreach(src ${SRC_FILES})
    get_filename_component(exec_name ${src} NAME_WE)

    add_executable(${exec_name} ${src})
    target_link_libraries(${exec_name} GTest::GTest GTest::Main pthread udx_notify mockcpp)

    add_test(NAME ${exec_name} COMMAND ${exec_name})
endforeach()