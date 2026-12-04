add_executable(VizKitOrbitTraceDemo WIN32 main.cpp)
target_link_libraries(VizKitOrbitTraceDemo PRIVATE vizkit::orbittrace)
target_include_directories(VizKitOrbitTraceDemo PRIVATE "${VizKit_SOURCE_DIR}/tools")
if(MSVC)
    target_compile_options(VizKitOrbitTraceDemo PRIVATE /utf-8 /W4)
endif()

if(WIN32)
    set(VIZKIT_ORBITTRACE_DEPLOY_DIR "${CMAKE_BINARY_DIR}/embedded" CACHE PATH
        "Destination for the deployed OrbitTrace demo")
    get_target_property(_qt_core Qt5::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(_qt_bin "${_qt_core}" DIRECTORY)
    get_filename_component(_qt_root "${_qt_bin}" DIRECTORY)
    add_custom_target(deploy-orbittrace
        COMMAND "${CMAKE_COMMAND}" "-DCONFIG=$<CONFIG>"
                "-DAPP=$<TARGET_FILE:VizKitOrbitTraceDemo>" "-DQT_ROOT=${_qt_root}"
                "-DDEST=${VIZKIT_ORBITTRACE_DEPLOY_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/deploy.cmake"
        DEPENDS VizKitOrbitTraceDemo
        VERBATIM)
endif()
