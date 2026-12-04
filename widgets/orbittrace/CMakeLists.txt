vizkit_add_widget(orbittrace
    src/Motion.cpp
    src/SampleHistory.cpp
    src/TrajectoryCanvas.cpp
)
if(MSVC)
    target_compile_options(vizkit_orbittrace PRIVATE /W4)
endif()
