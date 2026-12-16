include(FetchContent)

# GoogleTest >= 1.15.2 is required: CMake 4.x rejects cmake_minimum_required < 3.5
# used by older releases.
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
    URL_HASH SHA256=f179ec217f9b3b3f3c6e8b02d3e7eda997b49e4ce26d6b235c9053bec9c0bf9f
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)  # match MSVC /MD runtime
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(sortlab_tests
    test_array_generator.cpp
    test_memory_tracker.cpp
    test_event_log.cpp
    test_algorithms.cpp
    test_benchmark.cpp
)
target_link_libraries(sortlab_tests PRIVATE SortLab::benchmark SortLab::warnings GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(sortlab_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DISCOVERY_TIMEOUT 60
)
