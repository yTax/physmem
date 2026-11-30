cmake_minimum_required(VERSION 3.25)
project(winphys LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(tb STATIC
    src/driver.cpp
    src/directio.cpp
    src/paging.cpp
    src/engine.cpp
)
target_include_directories(tb PUBLIC include)
target_link_libraries(tb PUBLIC ntdll advapi32 psapi)

if(MSVC)
    target_compile_options(tb PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(tb PRIVATE -Wall -Wextra)
endif()

add_executable(mock_game tests/mock_game.cpp)

add_executable(tbcli tools/tbcli.cpp)
target_link_libraries(tbcli PRIVATE tb)

add_executable(tbmap tools/tbmap.cpp)
target_link_libraries(tbmap PRIVATE tb)

add_executable(tbengine tools/tbengine.cpp)
target_link_libraries(tbengine PRIVATE tb psapi)
target_include_directories(tbengine PRIVATE tests)
