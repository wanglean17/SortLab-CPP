# sortlab_core: pure C++20 + STL. Qt headers are forbidden here (see AGENTS.md).
add_library(sortlab_core STATIC
    SortTypes.h
    SortVerifier.h
    SortVerifier.cpp
    MemoryTracker.h
    MemoryTracker.cpp
    EventLog.h
    EventLog.cpp
    ISortAlgorithm.h
    ArrayGenerator.h
    ArrayGenerator.cpp
    algorithms/SortContext.h
    algorithms/AlgorithmRegistry.h
    algorithms/AlgorithmRegistry.cpp
    algorithms/BubbleSort.h
    algorithms/BubbleSort.cpp
    algorithms/SelectionSort.h
    algorithms/SelectionSort.cpp
    algorithms/InsertionSort.h
    algorithms/InsertionSort.cpp
    algorithms/MergeSort.h
    algorithms/MergeSort.cpp
    algorithms/QuickSort.h
    algorithms/QuickSort.cpp
    algorithms/HeapSort.h
    algorithms/HeapSort.cpp
    algorithms/CocktailShakerSort.h
    algorithms/CocktailShakerSort.cpp
    algorithms/CombSort.h
    algorithms/CombSort.cpp
    algorithms/GnomeSort.h
    algorithms/GnomeSort.cpp
    algorithms/CountingSort.h
    algorithms/CountingSort.cpp
    algorithms/RadixSort.h
    algorithms/RadixSort.cpp
    algorithms/ShellSort.h
    algorithms/ShellSort.cpp
    algorithms/IntroSort.h
    algorithms/IntroSort.cpp
    algorithms/TimSort.h
    algorithms/TimSort.cpp
    algorithms/ParallelMergeSort.h
    algorithms/ParallelMergeSort.cpp
    algorithms/StdBaselines.h
    algorithms/StdBaselines.cpp
)
add_library(SortLab::core ALIAS sortlab_core)

target_include_directories(sortlab_core PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_features(sortlab_core PUBLIC cxx_std_20)
target_link_libraries(sortlab_core PRIVATE SortLab::warnings)
