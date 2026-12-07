find_package(Qt5 5.12 REQUIRED COMPONENTS Test)

function(vizkit_add_fluent_test name target source)
    add_executable(${target} "${source}")
    set_target_properties(${target} PROPERTIES AUTOMOC ON)
    target_link_libraries(${target} PRIVATE vizkit::fluent Qt5::Test)
    target_include_directories(${target} PRIVATE "${VizKit_SOURCE_DIR}/tools")
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8 /W4)
    endif()
    add_test(NAME ${name} COMMAND ${target} -o -,txt)
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${VIZKIT_TEST_ENV}" TIMEOUT 30)
endfunction()

vizkit_add_fluent_test(fluent_widgets vizkit_fluent_tests FluentTests.cpp)
vizkit_add_fluent_test(fluent_timeline vizkit_fluent_timeline_tests FluentTimelineTests.cpp)
vizkit_add_fluent_test(fluent_playback_clock vizkit_fluent_playback_clock_tests FluentPlaybackClockTests.cpp)
vizkit_add_fluent_test(fluent_window_chrome vizkit_fluent_window_chrome_tests FluentWindowChromeTests.cpp)
vizkit_add_fluent_test(fluent_property_grid vizkit_fluent_property_grid_tests FluentPropertyGridTests.cpp)
vizkit_add_fluent_test(fluent_log_console vizkit_fluent_log_console_tests FluentLogConsoleTests.cpp)
vizkit_add_fluent_test(fluent_unitspinbox vizkit_fluent_unitspinbox_tests FluentUnitSpinBoxTests.cpp)
vizkit_add_fluent_test(fluent_rangeslider vizkit_fluent_rangeslider_tests FluentRangeSliderTests.cpp)
vizkit_add_fluent_test(fluent_collections vizkit_fluent_collection_tests CollectionTests.cpp)
vizkit_add_fluent_test(fluent_dock vizkit_fluent_dock_tests FluentDockManagerTests.cpp)
vizkit_add_fluent_test(fluent_dock_desktop vizkit_fluent_dock_desktop_tests DockDesktopTests.cpp)

if(WIN32)
    target_link_libraries(vizkit_fluent_dock_desktop_tests PRIVATE user32)
endif()
string(REGEX REPLACE "(^|;)QT_QPA_PLATFORM=offscreen$" "" dock_desktop_env "${VIZKIT_TEST_ENV}")
set_tests_properties(fluent_dock_desktop PROPERTIES ENVIRONMENT "${dock_desktop_env}"
    LABELS desktop TIMEOUT 45 SKIP_RETURN_CODE 77)

vizkit_add_fluent_test(fluent_desktop vizkit_fluent_desktop_tests DesktopTests.cpp)
vizkit_add_fluent_test(fluent_charts vizkit_fluent_chart_tests ChartTests.cpp)

vizkit_add_demo_smoke(fluent VizKitFluentGallery "Fluent Gallery UI smoke passed.")

add_test(NAME fluent_control_tokens COMMAND "${CMAKE_COMMAND}"
    "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../src"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckControlTokens.cmake")
if(TARGET VizKitFluentQuickStart)
    add_test(NAME fluent_quick_start COMMAND VizKitFluentQuickStart --auto-exit 80)
    set_tests_properties(fluent_quick_start PROPERTIES ENVIRONMENT "${VIZKIT_TEST_ENV}" TIMEOUT 5)
endif()
