cmake_minimum_required(VERSION 3.19)
project(udx_framework_test)

find_package(GTest REQUIRED)

add_executable(test_pipeline test_udx_pipeline.cpp)
target_link_libraries(test_pipeline PUBLIC udx_framework GTest::GTest GTest::Main GTest::gmock)

add_executable(test_buffer_queue test_buffer_queue.cpp)
target_link_libraries(test_buffer_queue PUBLIC udx_framework GTest::GTest GTest::Main GTest::gmock)

add_executable(test_udx_filter test_udx_filter.cpp)
target_link_libraries(test_udx_filter PUBLIC udx_framework GTest::GTest GTest::Main GTest::gmock)