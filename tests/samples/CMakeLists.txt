# A comment
cmake_minimum_required(VERSION 3.20)
project(Tystie LANGUAGES CXX)

set(SOURCES main.cpp "with space.cpp")
if(WIN32 AND NOT ${VERSION} GREATER 10)
    add_executable(tystie ${SOURCES})
    target_link_libraries(tystie PRIVATE user32)
endif()
