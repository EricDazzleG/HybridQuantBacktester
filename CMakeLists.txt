cmake_minimum_required(VERSION 3.18 FATAL_ERROR)
project(HybridQuantBacktester VERSION 1.0 LANGUAGES CXX)

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Automatically locate LibTorch in third_party directory if not overridden
if(NOT Torch_DIR AND NOT CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libtorch")
endif()

# Find LibTorch
find_package(Torch REQUIRED)
include_directories(include)
include_directories(${TORCH_INCLUDE_DIRS})

# Compile options for performance
if(MSVC)
    # /O2: Maximum Speed, /Oi: Intrinsic Functions, /Ot: Favor Fast Code, /EHsc: C++ EH, /W4: Warning Level 4
    add_compile_options(/O2 /Oi /Ot /EHsc /W4 /DNDEBUG)
    add_link_options(/LTCG)
    # Silence warnings from LibTorch headers in MSVC
    add_compile_definitions(_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS)
else()
    add_compile_options(-O3 -march=native -DNDEBUG -Wall -Wextra)
endif()

# Gather source files
file(GLOB_RECURSE SRC_FILES 
    src/core/*.cpp 
    src/io/*.cpp 
    src/ml/*.cpp
)
list(APPEND SRC_FILES src/main.cpp)

# Create the executable
add_executable(backtester ${SRC_FILES})

# Link LibTorch
target_link_libraries(backtester PRIVATE ${TORCH_LIBRARIES})

# Copy LibTorch DLLs to the output directory on Windows so the program runs out-of-the-box
if(WIN32)
    file(GLOB TORCH_DLLS "${TORCH_INSTALL_PREFIX}/lib/*.dll")
    foreach(DLL_PATH ${TORCH_DLLS})
        add_custom_command(TARGET backtester POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DLL_PATH}"
            "$<TARGET_FILE_DIR:backtester>"
            COMMENT "Copying DLL ${DLL_PATH} to output directory"
        )
    endforeach()
endif()

# Option to build unit tests
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()
