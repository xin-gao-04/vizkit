add_executable(vizkit_fluent_bench chart_grid_bench.cpp)
target_link_libraries(vizkit_fluent_bench PRIVATE vizkit::fluent)
if(VIZKIT_BUILD_TESTS)
    add_test(NAME fluent_chart_grid_benchmark COMMAND vizkit_fluent_bench)
    set_tests_properties(fluent_chart_grid_benchmark PROPERTIES
        LABELS benchmark ENVIRONMENT "${VIZKIT_TEST_ENV}" TIMEOUT 120)
endif()
