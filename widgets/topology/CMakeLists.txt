find_package(Threads REQUIRED)
vizkit_add_widget(topology
    src/DisplayGraph.cpp
    src/EffectLayer.cpp
    src/Effects.cpp
    src/HeatField.cpp
    src/Layout.cpp
    src/NetworkSnapshot.cpp
    src/NetworkSource.cpp
    src/NetworkTopology.cpp
    src/TopologyWidget.cpp
)
target_link_libraries(vizkit_topology PRIVATE Threads::Threads)
