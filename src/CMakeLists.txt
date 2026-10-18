cmake_minimum_required(VERSION 3.7.1)

project(prj)

if (CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(STATUS "This is a 32-bit system.")
else ()
    message(STATUS "This is a 64-bit system.")
endif ()

add_subdirectory(./apps)
add_subdirectory(./tests)
