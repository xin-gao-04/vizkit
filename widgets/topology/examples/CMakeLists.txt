add_executable(VizKitTopologyDemo WIN32 main.cpp Capture.cpp ../tests/TopologySmoke.cpp)
target_link_libraries(VizKitTopologyDemo PRIVATE vizkit::topology)
target_include_directories(VizKitTopologyDemo PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/../src" "${VizKit_SOURCE_DIR}/tools")
if(MSVC)
    target_compile_options(VizKitTopologyDemo PRIVATE /utf-8)
endif()
