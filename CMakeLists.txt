cmake_minimum_required(VERSION 3.20)
project(Informativec)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static -static-libgcc -static-libstdc++")

add_executable(Informativec main.cpp)

target_link_libraries(Informativec gdiplus Shlwapi)

if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/desktop")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/desktop" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/icon")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/icon" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/spletna_stran")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/spletna_stran" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
endif()

