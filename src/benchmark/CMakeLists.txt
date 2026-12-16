# sortlab_benchmark: pure C++20 + STL benchmark engine, Big-O fitter, and CSV/HTML exporters.
# Qt headers are forbidden here (see AGENTS.md).
add_library(sortlab_benchmark STATIC
    ComplexityFitter.h
    ComplexityFitter.cpp
    BenchmarkEngine.h
    BenchmarkEngine.cpp
    ReportExporter.h
    ReportExporter.cpp
)
add_library(SortLab::benchmark ALIAS sortlab_benchmark)

target_include_directories(sortlab_benchmark PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_features(sortlab_benchmark PUBLIC cxx_std_20)
target_link_libraries(sortlab_benchmark PUBLIC SortLab::core PRIVATE SortLab::warnings)
