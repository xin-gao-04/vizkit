add_library(vizkit_topology STATIC
    src/DisplayGraph.cpp
    src/EffectLayer.cpp
    src/Effects.cpp
    src/Layout.cpp
    src/NetworkSnapshot.cpp
    src/NetworkSource.cpp
    src/NetworkTopology.cpp
    src/TopologyWidget.cpp
)
add_library(vizkit::topology ALIAS vizkit_topology)
target_include_directories(vizkit_topology PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(vizkit_topology PUBLIC cxx_std_14)
target_link_libraries(vizkit_topology PUBLIC Qt5::Widgets PRIVATE Threads::Threads)
set_target_properties(vizkit_topology PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(vizkit_topology PRIVATE /utf-8)
endif()
