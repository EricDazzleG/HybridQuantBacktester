cmake_minimum_required(VERSION 3.18 FATAL_ERROR)
project(EngineTests LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
# For Windows, prevent overriding compiler settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Gather source files (excluding main.cpp of the backtester)
file(GLOB_RECURSE ENGINE_SRC_FILES 
    ../src/core/*.cpp 
    ../src/io/*.cpp 
    ../src/ml/*.cpp
)

add_executable(run_tests
    test_orderbook.cpp
    test_mmap.cpp
    test_inference.cpp
    ${ENGINE_SRC_FILES}
)

target_include_directories(run_tests PRIVATE ../include)
target_link_libraries(run_tests PRIVATE gtest_main gtest ${TORCH_LIBRARIES})

# Copy LibTorch DLLs to test directory as well
if(WIN32)
    file(GLOB TORCH_DLLS "${TORCH_INSTALL_PREFIX}/lib/*.dll")
    foreach(DLL_PATH ${TORCH_DLLS})
        add_custom_command(TARGET run_tests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DLL_PATH}"
            "$<TARGET_FILE_DIR:run_tests>"
        )
    endforeach()
endif()

# Register tests
enable_testing()
add_test(NAME EngineUnitTests COMMAND run_tests)
