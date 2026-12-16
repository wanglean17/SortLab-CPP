# sortlab_gui: Qt 6 application. Qt6::Charts is intentionally NOT used (charts via QPainter).
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg Concurrent)
find_package(Qt6 QUIET COMPONENTS Multimedia)

qt_standard_project_setup()

qt_add_executable(sortlab_gui WIN32
    main.cpp
    MainWindow.h
    MainWindow.cpp
)

target_link_libraries(sortlab_gui PRIVATE
    SortLab::core
    SortLab::warnings
    Qt6::Widgets
    Qt6::Svg
    Qt6::Concurrent
)

if(TARGET Qt6::Multimedia)
    target_link_libraries(sortlab_gui PRIVATE Qt6::Multimedia)
    target_compile_definitions(sortlab_gui PRIVATE SORTLAB_HAS_MULTIMEDIA=1)
    message(STATUS "SortLab: Qt6::Multimedia found, audio via QtMultimedia")
else()
    message(WARNING "SortLab: Qt6::Multimedia not found — audio falls back to winmm (Windows) or a silent stub")
    if(WIN32)
        target_link_libraries(sortlab_gui PRIVATE winmm)
    endif()
endif()

set_target_properties(sortlab_gui PROPERTIES OUTPUT_NAME "SortLab")
