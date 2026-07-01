cmake_minimum_required(VERSION 3.20)
project(autils VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(autils_core
    src/core/capability_detector.cpp
    src/core/descriptor_tree.cpp
    src/core/device_enumerator.cpp
    src/core/device_monitor.cpp
    src/core/hash.cpp
    src/core/parallel_indexer.cpp
    src/core/search_query.cpp
    src/core/timer.cpp
    src/core/transfer_engine.cpp
)

target_include_directories(autils_core PUBLIC include)

if(MINGW)
    target_compile_options(autils_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(autils src/cli/main.cpp)
target_link_libraries(autils PRIVATE autils_core)

if(MINGW)
    target_link_options(autils PRIVATE -static-libgcc -static-libstdc++)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(autils_tests tests/test_core.cpp)
    target_link_libraries(autils_tests PRIVATE autils_core)
    if(MINGW)
        target_link_options(autils_tests PRIVATE -static-libgcc -static-libstdc++)
    endif()
    add_test(NAME autils_tests COMMAND autils_tests)
endif()
