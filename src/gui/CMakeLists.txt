# sortlab_gui: Qt 6 application. Qt6::Charts is intentionally NOT used (charts via QPainter).
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg Concurrent)
find_package(Qt6 QUIET COMPONENTS Multimedia)

qt_standard_project_setup()

qt_add_executable(sortlab_gui WIN32
    main.cpp
    AudioEngine.h
    AudioEngine.cpp
    BenchmarkTab.h
    BenchmarkTab.cpp
    LearnTab.h
    LearnTab.cpp
    MainWindow.h
    MainWindow.cpp
    RaceWidget.h
    RaceWidget.cpp
    Theme.h
    Theme.cpp
    VisualCanvas.h
    VisualCanvas.cpp
    VisualizationTab.h
    VisualizationTab.cpp
    charts/ChartWidget.h
    charts/ChartWidget.cpp
    renderers/ISortRenderer.h
    renderers/ISortRenderer.cpp
    renderers/BarRenderer.h
    renderers/BarRenderer.cpp
    renderers/ImageSortRenderer.h
    renderers/ImageSortRenderer.cpp
    renderers/SpriteRenderer.h
    renderers/SpriteRenderer.cpp
    renderers/ScatterSpectrumRenderer.h
    renderers/ScatterSpectrumRenderer.cpp
    ${CMAKE_SOURCE_DIR}/resources/resources.qrc
)

# Headers are included as "renderers/..." and "core/..." (the latter comes from SortLab::core).
target_include_directories(sortlab_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(sortlab_gui PRIVATE
    SortLab::core
    SortLab::benchmark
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

set_target_properties(sortlab_gui PROPERTIES OUTPUT_NAME "SortLab" AUTORCC ON)

# Windows: copy the Qt DLLs and plugins next to SortLab.exe after every build, so the
# executable starts directly without Qt in PATH.
if(WIN32)
    if(TARGET Qt6::windeployqt)
        set(SORTLAB_WINDEPLOYQT_EXE "$<TARGET_FILE:Qt6::windeployqt>")
    else()
        find_program(SORTLAB_WINDEPLOYQT_PROG windeployqt
            HINTS "${Qt6_DIR}/../../../bin" "${CMAKE_PREFIX_PATH}/bin")
        set(SORTLAB_WINDEPLOYQT_EXE "${SORTLAB_WINDEPLOYQT_PROG}")
    endif()
    add_custom_command(TARGET sortlab_gui POST_BUILD
        COMMAND "${SORTLAB_WINDEPLOYQT_EXE}"
                --no-translations --no-opengl-sw
                "$<TARGET_FILE:sortlab_gui>"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
                "${CMAKE_SOURCE_DIR}/resources/data"
                "$<TARGET_FILE_DIR:sortlab_gui>/data"
        COMMENT "windeployqt & data: deploying Qt runtime and JSON guide next to SortLab.exe"
        VERBATIM)
endif()
