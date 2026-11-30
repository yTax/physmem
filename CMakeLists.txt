cmake_minimum_required(VERSION 3.25)
project(winphys LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(TB_TOOLS "Build tbcli" ON)
option(TB_TESTS "Build local tests" ON)

# The .sys never enters the tree. Point this at a local image and configure;
# embed.py turns it into an obfuscated blob for the linker.
set(TB_DRIVER_IMAGE "" CACHE FILEPATH "Signed driver image to embed")
if(TB_DRIVER_IMAGE)
    set(TB_EMBED_SRC ${CMAKE_CURRENT_BINARY_DIR}/embed_image.cpp)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_custom_command(
        OUTPUT ${TB_EMBED_SRC}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/embed.py
                --image ${TB_DRIVER_IMAGE}
                --out ${TB_EMBED_SRC}
        DEPENDS ${TB_DRIVER_IMAGE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/embed.py
        COMMENT "Embedding driver image")
else()
    set(TB_EMBED_SRC src/embed_stub.cpp)
endif()

add_library(tb STATIC
    src/driver.cpp
    src/phys.cpp
    src/proc.cpp
    src/hygiene.cpp
    src/directio.cpp
    src/paging.cpp
    src/engine.cpp
    ${TB_EMBED_SRC}
)
target_include_directories(tb PUBLIC include)
target_link_libraries(tb PUBLIC ntdll advapi32 psapi)

if(MSVC)
    target_compile_options(tb PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(tb PRIVATE -Wall -Wextra)
endif()

if(TB_TOOLS)
    add_executable(tbcli tools/tbcli.cpp)
    target_link_libraries(tbcli PRIVATE tb)
    add_executable(tbmap tools/tbmap.cpp)
    target_link_libraries(tbmap PRIVATE tb)
    add_executable(tbengine tools/tbengine.cpp)
    target_link_libraries(tbengine PRIVATE tb psapi)
    target_include_directories(tbengine PRIVATE tests)

    add_executable(tbproc tools/tbproc.cpp)
    target_link_libraries(tbproc PRIVATE tb psapi)
    target_include_directories(tbproc PRIVATE tests)
endif()

if(TB_TESTS)
    add_executable(mock_game tests/mock_game.cpp)
    add_executable(tbmock tests/tbmock.cpp)
    target_link_libraries(tbmock PRIVATE tb)
endif()





