# sortlab_core: pure C++20 + STL. Qt headers are forbidden here (see AGENTS.md).
add_library(sortlab_core STATIC
    SortTypes.h
    MemoryTracker.h
    MemoryTracker.cpp
    EventLog.h
    EventLog.cpp
    ISortAlgorithm.h
    ArrayGenerator.h
    ArrayGenerator.cpp
)
add_library(SortLab::core ALIAS sortlab_core)

target_include_directories(sortlab_core PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_features(sortlab_core PUBLIC cxx_std_20)
target_link_libraries(sortlab_core PRIVATE SortLab::warnings)
