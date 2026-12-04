add_library(vizkit_orbittrace STATIC
    src/Motion.cpp
    src/TrajectoryCanvas.cpp
)
add_library(vizkit::orbittrace ALIAS vizkit_orbittrace)
target_include_directories(vizkit_orbittrace PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(vizkit_orbittrace PUBLIC cxx_std_14)
target_link_libraries(vizkit_orbittrace PUBLIC Qt5::Widgets)
set_target_properties(vizkit_orbittrace PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(vizkit_orbittrace PRIVATE /utf-8 /W4)
endif()
