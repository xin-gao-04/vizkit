# Adding a widget

A component lives in `widgets/<name>/`. Its directory, CMake alias and public
include prefix share a lowercase name. A widget named `timeline` would use
the following layout.

```text
widgets/timeline/
  CMakeLists.txt
  include/vizkit/timeline/TimelineWidget.h
  src/TimelineWidget.cpp
  examples/      # optional, with its own CMakeLists.txt
  tests/         # optional, with its own CMakeLists.txt
  benchmarks/    # optional, with its own CMakeLists.txt
```

1. Define the component in its own `CMakeLists.txt`.

   ```cmake
   vizkit_add_widget(timeline src/TimelineWidget.cpp)
   ```

   This creates the static library `vizkit_timeline` and the public alias
   `vizkit::timeline`, exposes `include/`, and links Qt Widgets with C++14.
   Declare any extra dependencies in this file. For a class that uses
   `Q_OBJECT`, list its header in the target sources and enable `AUTOMOC`
   on the library.

2. Append `timeline` to the `components` list in
   [widgets/CMakeLists.txt](../widgets/CMakeLists.txt). This registers the
   component and provides the `VIZKIT_COMPONENT_TIMELINE` build option.

3. Place a demo, regression test or benchmark in its matching directory.
   The build includes each directory when its corresponding project option
   is enabled. Link the executable to `vizkit::timeline`. Give test and
   executable names a component prefix so multiple widgets can be built together.

   A small test can register directly with CTest.

   ```cmake
   add_executable(vizkit_timeline_tests timeline_tests.cpp)
   target_link_libraries(vizkit_timeline_tests PRIVATE vizkit::timeline)
   add_test(NAME timeline_widget COMMAND vizkit_timeline_tests)
   set_tests_properties(timeline_widget PROPERTIES ENVIRONMENT "${VIZKIT_TEST_ENV}")
   ```

   Benchmarks use `VIZKIT_BUILD_BENCHMARK`. Register them with the CTest label
   `benchmark` when `VIZKIT_BUILD_TESTS` is enabled. The Windows build script
   runs them with `Build-and-Test.cmd --bench`.

4. Add a row to the [README catalog](../README.md) with the target, demo and
   purpose. Keep public headers under `include/vizkit/<name>/` and private
   helpers under `src/`. A host can then link just the new target.
