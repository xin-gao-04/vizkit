add_executable(VizKitFluentGallery WIN32 main.cpp GalleryWindow.cpp GalleryPages.cpp CollectionPages.cpp DesktopPages.cpp ChartPages.cpp)
target_link_libraries(VizKitFluentGallery PRIVATE vizkit::fluent)
add_executable(VizKitFluentQuickStart WIN32 QuickStart.cpp)
target_link_libraries(VizKitFluentQuickStart PRIVATE vizkit::fluent)
target_include_directories(VizKitFluentGallery PRIVATE "${VizKit_SOURCE_DIR}/tools")
if(MSVC)
    target_compile_options(VizKitFluentGallery PRIVATE /utf-8 /W4)
    target_compile_options(VizKitFluentQuickStart PRIVATE /utf-8 /W4)
endif()

target_sources(VizKitFluentGallery PRIVATE FluentTimelinePage.cpp)

target_sources(VizKitFluentGallery PRIVATE FluentPropertyGridPage.cpp)

target_sources(VizKitFluentGallery PRIVATE FluentDockManagerPage.cpp)
target_sources(VizKitFluentGallery PRIVATE FluentUnitInputsPage.cpp)

target_sources(VizKitFluentGallery PRIVATE FluentLogConsolePage.cpp)

target_sources(VizKitFluentGallery PRIVATE FluentWindowChromePage.cpp)

if(WIN32)
    set(VIZKIT_FLUENT_DEPLOY_DIR "${CMAKE_BINARY_DIR}/fluent-gallery" CACHE PATH
        "Destination for the deployed Fluent Gallery")
    get_target_property(_qt_core Qt5::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(_qt_bin "${_qt_core}" DIRECTORY)
    get_filename_component(_qt_root "${_qt_bin}" DIRECTORY)
    add_custom_target(deploy-fluent
        COMMAND "${CMAKE_COMMAND}" "-DCONFIG=$<CONFIG>"
                "-DAPP=$<TARGET_FILE:VizKitFluentGallery>" "-DQT_ROOT=${_qt_root}"
                "-DDEST=${VIZKIT_FLUENT_DEPLOY_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/deploy.cmake"
        DEPENDS VizKitFluentGallery
        VERBATIM)
endif()
