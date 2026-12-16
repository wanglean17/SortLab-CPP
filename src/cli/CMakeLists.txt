# sortlab_cli: console benchmark runner (no Qt).
add_executable(sortlab_cli main.cpp)
target_link_libraries(sortlab_cli PRIVATE SortLab::benchmark SortLab::warnings)
